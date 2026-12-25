#include "game/AssetSetup.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <queue>
#include <system_error>
#include <unordered_set>

namespace Viceroy {

namespace {

std::string toUpperAscii(std::string_view input) {
    std::string out(input);
    for (char& ch : out) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return out;
}

std::string toLowerAscii(std::string_view input) {
    std::string out(input);
    for (char& ch : out) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

constexpr std::array<std::string_view, 9> kRequiredCoreFiles = {
    "VICEROY.PAL",
    "FONTINTR.FF",
    "FONTSMAL.FF",
    "NAMES.TXT",
    "GAME.TXT",
    "LABELS.TXT",
    "MENU.TXT",
    "COLDIG.BIN",
    "GSOUND.COL",
};

std::string joinList(const std::vector<std::string>& items) {
    std::string out;
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) {
            out += ", ";
        }
        out += items[i];
    }
    return out;
}

} // namespace

bool isCopyableAssetExtension(std::string_view ext) {
    const std::string upper = toUpperAscii(ext);
    return upper == ".SS" ||
           upper == ".PIK" ||
           upper == ".FF" ||
           upper == ".PAL" ||
           upper == ".MP" ||
           upper == ".MOV" ||
           upper == ".TXT" ||
           upper == ".DAT" ||
           upper == ".BIN" ||
           upper == ".COL" ||
           upper == ".SAV" ||
           upper == ".SF2" ||
           upper == ".EXT";
}

AssetValidationResult validateAssetsDirectory(const std::filesystem::path& dir) {
    namespace fs = std::filesystem;
    AssetValidationResult result;
    result.resolvedDir = dir;

    std::error_code ec;
    if (dir.empty() || !fs::exists(dir, ec) || !fs::is_directory(dir, ec)) {
        result.missingRequiredFiles.assign(kRequiredCoreFiles.begin(), kRequiredCoreFiles.end());
        return result;
    }

    std::unordered_set<std::string> presentUpperFiles;
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (ec) {
            break;
        }
        std::error_code fileEc;
        if (entry.is_regular_file(fileEc)) {
            presentUpperFiles.insert(toUpperAscii(entry.path().filename().string()));
        }
    }

    for (std::string_view req : kRequiredCoreFiles) {
        if (presentUpperFiles.find(std::string(req)) == presentUpperFiles.end()) {
            result.missingRequiredFiles.emplace_back(req);
        }
    }

    result.valid = result.missingRequiredFiles.empty();
    return result;
}

AssetValidationResult resolveSourceAssetsDirectory(const std::filesystem::path& dir) {
    namespace fs = std::filesystem;
    AssetValidationResult direct = validateAssetsDirectory(dir);
    if (direct.valid || dir.empty()) {
        return direct;
    }

    static constexpr std::array<const char*, 8> kSubdirs = {
        "COLONIZE",
        "colonize",
        "MPS/COLONIZE",
        "mps/colonize",
        "game",
        "Sid Meier's Colonization.app/Contents/Resources/Sid_Meier's_Colonization.boxer/C.harddisk/MPS/COLONIZE",
        "Contents/Resources/Sid_Meier's_Colonization.boxer/C.harddisk/MPS/COLONIZE",
        "C.harddisk/MPS/COLONIZE",
    };

    for (const char* sub : kSubdirs) {
        const fs::path candidate = dir / sub;
        AssetValidationResult nested = validateAssetsDirectory(candidate);
        if (nested.valid) {
            return nested;
        }
    }

    // Fallback: bounded breadth-first search (up to depth 6, max 256 dirs)
    // to locate valid Colonization assets regardless of subfolder naming/casing
    // (e.g., GOG/Steam/CD-ROM/Boxer layouts).
    std::error_code ec;
    if (fs::exists(dir, ec) && fs::is_directory(dir, ec)) {
        constexpr int kMaxDepth = 6;
        constexpr size_t kMaxVisitedDirs = 256;
        std::queue<std::pair<fs::path, int>> queue;
        queue.emplace(dir, 0);
        size_t visited = 0;

        while (!queue.empty() && visited < kMaxVisitedDirs) {
            auto [current, depth] = std::move(queue.front());
            queue.pop();
            if (depth >= kMaxDepth) {
                continue;
            }

            std::error_code iterEc;
            fs::directory_iterator it(
                current, fs::directory_options::skip_permission_denied, iterEc);
            const fs::directory_iterator end;
            while (!iterEc && it != end && visited < kMaxVisitedDirs) {
                const auto& entry = *it;
                std::error_code dirEc;
                if (entry.is_directory(dirEc) && !dirEc) {
                    const std::string name = entry.path().filename().string();
                    if (name.empty() || name[0] != '.') {
                        ++visited;
                        AssetValidationResult nested = validateAssetsDirectory(entry.path());
                        if (nested.valid) {
                            return nested;
                        }
                        if (depth + 1 < kMaxDepth && visited < kMaxVisitedDirs) {
                            queue.emplace(entry.path(), depth + 1);
                        }
                    }
                }
                it.increment(iterEc);
            }
        }
    }

    return direct;
}

std::vector<std::filesystem::path> parseSteamLibraryFoldersVdf(
    const std::filesystem::path& vdfPath) {
    namespace fs = std::filesystem;
    std::vector<fs::path> libraries;
    std::ifstream in(vdfPath);
    if (!in.is_open()) {
        return libraries;
    }

    auto extractQuotedTokens = [](const std::string& line) -> std::vector<std::string> {
        std::vector<std::string> tokens;
        size_t i = 0;
        while (i < line.size()) {
            while (i < line.size() && line[i] != '"') {
                if (line[i] == '/' && i + 1 < line.size() && line[i + 1] == '/') {
                    return tokens;
                }
                ++i;
            }
            if (i >= line.size()) {
                break;
            }
            ++i; // opening quote
            std::string val;
            while (i < line.size() && line[i] != '"') {
                if (line[i] == '\\' && i + 1 < line.size()) {
                    const char next = line[i + 1];
                    if (next == '\\' || next == '"') {
                        val.push_back(next);
                        i += 2;
                        continue;
                    }
                }
                val.push_back(line[i]);
                ++i;
            }
            if (i < line.size() && line[i] == '"') {
                ++i; // closing quote
            }
            tokens.push_back(std::move(val));
        }
        return tokens;
    };

    std::unordered_set<std::string> seen;
    std::string line;
    while (std::getline(in, line)) {
        const auto tokens = extractQuotedTokens(line);
        if (tokens.size() >= 2 && toLowerAscii(tokens[0]) == "path" && !tokens[1].empty()) {
            if (seen.insert(tokens[1]).second) {
                libraries.emplace_back(tokens[1]);
            }
        }
    }
    return libraries;
}

std::optional<std::filesystem::path> detectInstalledAssetsDirectory(
    const std::vector<std::filesystem::path>& extraSteamRoots) {
    namespace fs = std::filesystem;
    std::vector<fs::path> steamRoots = extraSteamRoots;

    if (extraSteamRoots.empty()) {
#if defined(__APPLE__)
        if (const char* home = std::getenv("HOME"); home && *home != '\0') {
            steamRoots.push_back(fs::path(home) / "Library" / "Application Support" / "Steam");
        }
#elif defined(_WIN32)
        if (const char* pf86 = std::getenv("ProgramFiles(x86)"); pf86 && *pf86 != '\0') {
            steamRoots.push_back(fs::path(pf86) / "Steam");
        }
        if (const char* pf = std::getenv("ProgramFiles"); pf && *pf != '\0') {
            steamRoots.push_back(fs::path(pf) / "Steam");
        }
        steamRoots.emplace_back("C:\\Program Files (x86)\\Steam");
        steamRoots.emplace_back("C:\\Program Files\\Steam");
#else
        if (const char* home = std::getenv("HOME"); home && *home != '\0') {
            const fs::path homePath(home);
            steamRoots.push_back(homePath / ".local" / "share" / "Steam");
            steamRoots.push_back(homePath / ".steam" / "steam");
            steamRoots.push_back(homePath / ".steam" / "root");
            steamRoots.push_back(homePath / ".var" / "app" / "com.valvesoftware.Steam" / ".local" / "share" / "Steam");
            steamRoots.push_back(homePath / "snap" / "steam" / "common" / ".local" / "share" / "Steam");
        }
#endif
    }

    // Expand Steam roots using libraryfolders.vdf to discover custom Steam libraries
    std::vector<fs::path> libraryRoots;
    std::unordered_set<std::string> seenLibs;
    auto addLibraryRoot = [&](const fs::path& p) {
        if (p.empty()) {
            return;
        }
        const std::string key = p.lexically_normal().string();
        if (seenLibs.insert(key).second) {
            libraryRoots.push_back(p);
        }
    };

    for (const auto& root : steamRoots) {
        addLibraryRoot(root);
        for (const auto& lib : parseSteamLibraryFoldersVdf(root / "steamapps" / "libraryfolders.vdf")) {
            addLibraryRoot(lib);
        }
        for (const auto& lib : parseSteamLibraryFoldersVdf(root / "config" / "libraryfolders.vdf")) {
            addLibraryRoot(lib);
        }
    }

    static constexpr std::array<const char*, 2> kSteamGameFolders = {
        "Sid Meier's Colonization",
        "Colonization",
    };

    for (const auto& lib : libraryRoots) {
        for (const char* gameFolder : kSteamGameFolders) {
            const fs::path candidate = lib / "steamapps" / "common" / gameFolder;
            std::error_code ec;
            if (!fs::exists(candidate, ec) || ec) {
                continue;
            }
            const AssetValidationResult val = resolveSourceAssetsDirectory(candidate);
            if (val.valid) {
                return val.resolvedDir;
            }
        }
    }

    // Check common GOG / standalone installation locations when no custom Steam roots override
    if (extraSteamRoots.empty()) {
        std::vector<fs::path> gogCandidates;
#if defined(__APPLE__)
        gogCandidates.emplace_back("/Applications/Sid Meier's Colonization.app");
        if (const char* home = std::getenv("HOME"); home && *home != '\0') {
            const fs::path homePath(home);
            gogCandidates.push_back(homePath / "Applications" / "Sid Meier's Colonization.app");
            gogCandidates.push_back(homePath / "GOG Games" / "Sid Meier's Colonization");
            gogCandidates.push_back(homePath / "GOG Games" / "Colonization");
        }
#elif defined(_WIN32)
        gogCandidates.emplace_back("C:\\GOG Games\\Colonization");
        gogCandidates.emplace_back("C:\\GOG Games\\Sid Meier's Colonization");
        gogCandidates.emplace_back("C:\\Program Files (x86)\\GOG Galaxy\\Games\\Colonization");
        gogCandidates.emplace_back("C:\\Program Files (x86)\\GOG Galaxy\\Games\\Sid Meier's Colonization");
#else
        if (const char* home = std::getenv("HOME"); home && *home != '\0') {
            const fs::path homePath(home);
            gogCandidates.push_back(homePath / "GOG Games" / "Sid Meier's Colonization");
            gogCandidates.push_back(homePath / "GOG Games" / "Colonization");
            gogCandidates.push_back(homePath / "Games" / "Sid Meier's Colonization");
        }
#endif
        for (const auto& candidate : gogCandidates) {
            std::error_code ec;
            if (!fs::exists(candidate, ec) || ec) {
                continue;
            }
            const AssetValidationResult val = resolveSourceAssetsDirectory(candidate);
            if (val.valid) {
                return val.resolvedDir;
            }
        }
    }

    return std::nullopt;
}

AssetCopyResult copyRequiredAssets(const std::filesystem::path& sourceDir,
                                     const std::filesystem::path& destDir) {
    namespace fs = std::filesystem;
    AssetCopyResult result;
    result.destDir = destDir;

    AssetValidationResult validation = resolveSourceAssetsDirectory(sourceDir);
    result.sourceDir = validation.resolvedDir;
    if (!validation.valid) {
        result.errorMessage = "Missing required Colonization files in source folder (" +
                              joinList(validation.missingRequiredFiles) + ")";
        return result;
    }

    if (destDir.empty()) {
        result.errorMessage = "Destination assets directory path is empty";
        return result;
    }

    std::error_code ec;
    fs::create_directories(destDir, ec);
    if (ec) {
        result.errorMessage = "Could not create destination folder: " + ec.message();
        return result;
    }

    if (fs::equivalent(validation.resolvedDir, destDir, ec) && !ec) {
        result.success = true;
        result.filesCopied = 0;
        return result;
    }
    ec.clear();

    size_t copiedCount = 0;
    for (const auto& entry : fs::directory_iterator(validation.resolvedDir, ec)) {
        if (ec) {
            result.errorMessage = "Failed to scan source folder: " + ec.message();
            return result;
        }
        std::error_code fileEc;
        if (!entry.is_regular_file(fileEc)) {
            continue;
        }
        const fs::path srcFile = entry.path();
        const std::string ext = srcFile.extension().string();
        if (!isCopyableAssetExtension(ext)) {
            continue;
        }

        const std::string rawName = srcFile.filename().string();
        const std::string upperExt = toUpperAscii(ext);
        std::string destFilename;
        if (upperExt == ".SF2") {
            destFilename = (toLowerAscii(rawName) == "soundfont.sf2") ? "soundfont.sf2" : rawName;
        } else {
            destFilename = toUpperAscii(rawName);
        }

        const fs::path dstFile = destDir / destFilename;
        std::error_code permEc;
        if (fs::exists(dstFile, permEc) && !permEc) {
            fs::permissions(dstFile, fs::perms::owner_write,
                            fs::perm_options::add, permEc);
        }
        fs::copy_file(srcFile, dstFile, fs::copy_options::overwrite_existing, fileEc);
        if (fileEc) {
            result.errorMessage = "Failed to copy " + rawName + ": " + fileEc.message();
            return result;
        }
        fs::permissions(dstFile, fs::perms::owner_write,
                        fs::perm_options::add, permEc);
        ++copiedCount;
    }

    const AssetValidationResult postCheck = validateAssetsDirectory(destDir);
    if (!postCheck.valid) {
        result.errorMessage = "Copied folder is missing required Colonization files (" +
                              joinList(postCheck.missingRequiredFiles) + ")";
        return result;
    }

    result.success = true;
    result.filesCopied = copiedCount;
    return result;
}

} // namespace Viceroy
