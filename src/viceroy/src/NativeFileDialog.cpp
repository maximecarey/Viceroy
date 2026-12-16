#include "NativeFileDialog.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <filesystem>
#include <mutex>
#include <system_error>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shobjidl.h>
#else
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace Viceroy {

namespace {

std::mutex& pickerOverrideMutex() {
    static std::mutex m;
    return m;
}

DirectoryPickerFn& directoryPickerOverride() {
    static DirectoryPickerFn fn;
    return fn;
}

FilePickerFn& filePickerOverride() {
    static FilePickerFn fn;
    return fn;
}

std::string resolveExistingStartDir(const std::string& rawPath) {
    if (rawPath.empty()) {
        return "";
    }
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path p(rawPath);
    if (fs::is_directory(p, ec)) {
        return p.string();
    }
    ec.clear();
    if (fs::is_regular_file(p, ec)) {
        fs::path parent = p.parent_path();
        if (!parent.empty() && fs::is_directory(parent, ec)) {
            return parent.string();
        }
    }
    fs::path parent = p.parent_path();
    ec.clear();
    if (!parent.empty() && fs::is_directory(parent, ec)) {
        return parent.string();
    }
    return "";
}

#ifndef _WIN32

struct ProcessOutput {
    int exitCode = -1;
    std::string stdoutText;
};

ProcessOutput runProcessArgs(const std::vector<std::string>& args) {
    ProcessOutput result;
    if (args.empty()) {
        return result;
    }

    int pipefd[2]{-1, -1};
    if (pipe(pipefd) != 0) {
        return result;
    }

    const pid_t pid = fork();
    if (pid < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return result;
    }

    if (pid == 0) {
        close(pipefd[0]);
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[1]);

        int devNull = open("/dev/null", O_WRONLY);
        if (devNull >= 0) {
            dup2(devNull, STDERR_FILENO);
            close(devNull);
        }

        std::vector<char*> argvPtrs;
        argvPtrs.reserve(args.size() + 1);
        for (const std::string& arg : args) {
            argvPtrs.push_back(const_cast<char*>(arg.c_str()));
        }
        argvPtrs.push_back(nullptr);

        execvp(argvPtrs[0], argvPtrs.data());
        _exit(127);
    }

    close(pipefd[1]);
    std::array<char, 512> buf{};
    for (;;) {
        const ssize_t n = read(pipefd[0], buf.data(), buf.size());
        if (n > 0) {
            result.stdoutText.append(buf.data(), static_cast<size_t>(n));
        } else if (n == 0) {
            break;
        } else if (errno != EINTR) {
            break;
        }
    }
    close(pipefd[0]);

    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            return result;
        }
    }

    if (WIFEXITED(status)) {
        result.exitCode = WEXITSTATUS(status);
    }

    while (!result.stdoutText.empty() &&
           (result.stdoutText.back() == '\n' || result.stdoutText.back() == '\r')) {
        result.stdoutText.pop_back();
    }
    return result;
}

#endif // !_WIN32

#ifdef _WIN32

std::wstring utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) {
        return L"";
    }
    const int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    if (len <= 1) {
        return L"";
    }
    std::wstring out(static_cast<size_t>(len - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, out.data(), len);
    return out;
}

std::string wideToUtf8(const wchar_t* wide) {
    if (!wide || *wide == L'\0') {
        return "";
    }
    const int len = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 1) {
        return "";
    }
    std::string out(static_cast<size_t>(len - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide, -1, out.data(), len, nullptr, nullptr);
    return out;
}

std::optional<std::string> runWin32OpenDialog(
    bool pickFolder,
    const std::string& prompt,
    const std::string& initialDir,
    const std::vector<NativeFileFilter>& filters) {
    std::optional<std::string> selected;
    const HRESULT hrInit =
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    IFileOpenDialog* dialog = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL,
                                   IID_IFileOpenDialog,
                                   reinterpret_cast<void**>(&dialog)))) {
        DWORD opts = 0;
        if (SUCCEEDED(dialog->GetOptions(&opts))) {
            opts |= FOS_FORCEFILESYSTEM;
            if (pickFolder) {
                opts |= FOS_PICKFOLDERS | FOS_PATHMUSTEXIST;
            } else {
                opts |= FOS_FILEMUSTEXIST;
            }
            dialog->SetOptions(opts);
        }

        const std::wstring widePrompt = utf8ToWide(prompt);
        if (!widePrompt.empty()) {
            dialog->SetTitle(widePrompt.c_str());
        }

        if (!initialDir.empty()) {
            const std::wstring wideDir = utf8ToWide(initialDir);
            IShellItem* startFolder = nullptr;
            if (SUCCEEDED(SHCreateItemFromParsingName(
                    wideDir.c_str(), nullptr, IID_PPV_ARGS(&startFolder))) &&
                startFolder) {
                dialog->SetFolder(startFolder);
                startFolder->Release();
            }
        }

        std::vector<std::wstring> filterNames;
        std::vector<std::wstring> filterSpecs;
        std::vector<COMDLG_FILTERSPEC> comFilters;
        if (!pickFolder && !filters.empty()) {
            filterNames.reserve(filters.size() + 1);
            filterSpecs.reserve(filters.size() + 1);
            for (const auto& f : filters) {
                if (f.extensions.empty()) {
                    continue;
                }
                std::wstring spec;
                for (size_t i = 0; i < f.extensions.size(); ++i) {
                    if (i > 0) spec += L";";
                    spec += L"*." + utf8ToWide(f.extensions[i]);
                }
                filterNames.push_back(utf8ToWide(f.label.empty() ? "Files" : f.label));
                filterSpecs.push_back(std::move(spec));
            }
            if (!filterNames.empty()) {
                filterNames.push_back(L"All Files");
                filterSpecs.push_back(L"*.*");
                comFilters.reserve(filterNames.size());
                for (size_t i = 0; i < filterNames.size(); ++i) {
                    comFilters.push_back(COMDLG_FILTERSPEC{
                        filterNames[i].c_str(), filterSpecs[i].c_str()});
                }
                dialog->SetFileTypes(static_cast<UINT>(comFilters.size()), comFilters.data());
            }
        }

        if (SUCCEEDED(dialog->Show(nullptr))) {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dialog->GetResult(&item)) && item) {
                PWSTR widePath = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &widePath)) && widePath) {
                    std::string utf8 = wideToUtf8(widePath);
                    if (!utf8.empty()) {
                        selected = std::move(utf8);
                    }
                    CoTaskMemFree(widePath);
                }
                item->Release();
            }
        }
        dialog->Release();
    }
    if (SUCCEEDED(hrInit)) {
        CoUninitialize();
    }
    return selected;
}

#endif // _WIN32

} // namespace

void setDirectoryPickerOverrideForTesting(DirectoryPickerFn fn) {
    std::lock_guard<std::mutex> lock(pickerOverrideMutex());
    directoryPickerOverride() = std::move(fn);
}

void setFilePickerOverrideForTesting(FilePickerFn fn) {
    std::lock_guard<std::mutex> lock(pickerOverrideMutex());
    filePickerOverride() = std::move(fn);
}

std::optional<std::string> browseForDirectory(
    const std::string& prompt,
    const std::string& initialDir) {
    {
        std::lock_guard<std::mutex> lock(pickerOverrideMutex());
        if (directoryPickerOverride()) {
            return directoryPickerOverride()(prompt, initialDir);
        }
    }

    const std::string startDir = resolveExistingStartDir(initialDir);

#if defined(__APPLE__)
    static constexpr const char* kScript =
        "on run argv\n"
        "  set promptText to item 1 of argv\n"
        "  set startPath to item 2 of argv\n"
        "  if startPath is not \"\" then\n"
        "    return POSIX path of (choose folder with prompt promptText default location (POSIX file startPath))\n"
        "  else\n"
        "    return POSIX path of (choose folder with prompt promptText)\n"
        "  end if\n"
        "end run";
    const ProcessOutput out = runProcessArgs({"osascript", "-e", kScript, "--", prompt, startDir});
    if (out.exitCode == 0 && !out.stdoutText.empty()) {
        return out.stdoutText;
    }
    return std::nullopt;
#elif defined(_WIN32)
    return runWin32OpenDialog(true, prompt, startDir, {});
#else
    {
        std::vector<std::string> args = {
            "zenity", "--file-selection", "--directory", "--title=" + prompt
        };
        if (!startDir.empty()) {
            args.push_back("--filename=" + startDir + "/");
        }
        const ProcessOutput out = runProcessArgs(args);
        if (out.exitCode == 0 && !out.stdoutText.empty()) {
            return out.stdoutText;
        }
        if (out.exitCode != 127) {
            return std::nullopt;
        }
    }
    {
        const std::string kdialogStart = startDir.empty() ? "." : startDir;
        const ProcessOutput out = runProcessArgs(
            {"kdialog", "--getexistingdirectory", kdialogStart, "--title", prompt});
        if (out.exitCode == 0 && !out.stdoutText.empty()) {
            return out.stdoutText;
        }
    }
    return std::nullopt;
#endif
}

std::optional<std::string> browseForFile(
    const std::string& prompt,
    const std::string& initialPath,
    const std::vector<NativeFileFilter>& filters) {
    {
        std::lock_guard<std::mutex> lock(pickerOverrideMutex());
        if (filePickerOverride()) {
            return filePickerOverride()(prompt, initialPath, filters);
        }
    }

    const std::string startDir = resolveExistingStartDir(initialPath);

#if defined(__APPLE__)
    static constexpr const char* kScript =
        "on run argv\n"
        "  set promptText to item 1 of argv\n"
        "  set startPath to item 2 of argv\n"
        "  set typeList to {}\n"
        "  if (count of argv) > 2 then\n"
        "    set typeList to items 3 thru -1 of argv\n"
        "  end if\n"
        "  if startPath is not \"\" and (count of typeList) > 0 then\n"
        "    return POSIX path of (choose file with prompt promptText default location (POSIX file startPath) of type typeList)\n"
        "  else if startPath is not \"\" then\n"
        "    return POSIX path of (choose file with prompt promptText default location (POSIX file startPath))\n"
        "  else if (count of typeList) > 0 then\n"
        "    return POSIX path of (choose file with prompt promptText of type typeList)\n"
        "  else\n"
        "    return POSIX path of (choose file with prompt promptText)\n"
        "  end if\n"
        "end run";
    std::vector<std::string> args = {"osascript", "-e", kScript, "--", prompt, startDir};
    for (const auto& f : filters) {
        for (const auto& ext : f.extensions) {
            if (!ext.empty()) {
                args.push_back(ext);
            }
        }
    }
    const ProcessOutput out = runProcessArgs(args);
    if (out.exitCode == 0 && !out.stdoutText.empty()) {
        return out.stdoutText;
    }
    return std::nullopt;
#elif defined(_WIN32)
    return runWin32OpenDialog(false, prompt, startDir, filters);
#else
    {
        std::vector<std::string> args = {"zenity", "--file-selection", "--title=" + prompt};
        if (!startDir.empty()) {
            args.push_back("--filename=" + startDir + "/");
        }
        for (const auto& f : filters) {
            if (f.extensions.empty()) {
                continue;
            }
            std::string spec = (f.label.empty() ? std::string("Files") : f.label) + " |";
            for (const auto& ext : f.extensions) {
                if (!ext.empty()) {
                    spec += " *." + ext;
                }
            }
            args.push_back("--file-filter=" + spec);
        }
        const ProcessOutput out = runProcessArgs(args);
        if (out.exitCode == 0 && !out.stdoutText.empty()) {
            return out.stdoutText;
        }
        if (out.exitCode != 127) {
            return std::nullopt;
        }
    }
    {
        std::string filterArg;
        for (const auto& f : filters) {
            if (f.extensions.empty()) {
                continue;
            }
            if (!filterArg.empty()) {
                filterArg += "\n";
            }
            std::string globs;
            for (const auto& ext : f.extensions) {
                if (!ext.empty()) {
                    if (!globs.empty()) globs += " ";
                    globs += "*." + ext;
                }
            }
            filterArg += globs + "|" + (f.label.empty() ? globs : f.label);
        }
        const std::string kdialogStart = startDir.empty() ? "." : startDir;
        std::vector<std::string> args = {"kdialog", "--getopenfilename", kdialogStart};
        if (!filterArg.empty()) {
            args.push_back(filterArg);
        }
        args.push_back("--title");
        args.push_back(prompt);
        const ProcessOutput out = runProcessArgs(args);
        if (out.exitCode == 0 && !out.stdoutText.empty()) {
            return out.stdoutText;
        }
    }
    return std::nullopt;
#endif
}

} // namespace Viceroy
