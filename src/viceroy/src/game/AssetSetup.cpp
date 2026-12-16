#include "game/AssetSetup.h"

#include <algorithm>
#include <array>
#include <cctype>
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

constexpr std::array<std::string_view, 7> kRequiredCoreFiles = {
    "VICEROY.PAL",
    "FONTINTR.FF",
    "FONTSMAL.FF",
    "NAMES.TXT",
    "GAME.TXT",
    "LABELS.TXT",
    "MENU.TXT",
};

constexpr std::array<std::string_view, 2> kOptionalAudioFiles = {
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
        result.missingOptionalAudioFiles.assign(kOptionalAudioFiles.begin(), kOptionalAudioFiles.end());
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
    for (std::string_view opt : kOptionalAudioFiles) {
        if (presentUpperFiles.find(std::string(opt)) == presentUpperFiles.end()) {
            result.missingOptionalAudioFiles.emplace_back(opt);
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

    static constexpr std::array<const char*, 5> kSubdirs = {
        "COLONIZE",
        "colonize",
        "MPS/COLONIZE",
        "mps/colonize",
        "game",
    };

    for (const char* sub : kSubdirs) {
        const fs::path candidate = dir / sub;
        AssetValidationResult nested = validateAssetsDirectory(candidate);
        if (nested.valid) {
            return nested;
        }
    }

    return direct;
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
        fs::copy_file(srcFile, dstFile, fs::copy_options::overwrite_existing, fileEc);
        if (fileEc) {
            result.errorMessage = "Failed to copy " + rawName + ": " + fileEc.message();
            return result;
        }
        ++copiedCount;
    }

    result.success = true;
    result.filesCopied = copiedCount;
    return result;
}

} // namespace Viceroy
