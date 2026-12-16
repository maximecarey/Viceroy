#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace Viceroy {

struct AssetValidationResult {
    bool valid = false;
    std::filesystem::path resolvedDir;
    std::vector<std::string> missingRequiredFiles;
    std::vector<std::string> missingOptionalAudioFiles;
};

struct AssetCopyResult {
    bool success = false;
    size_t filesCopied = 0;
    std::filesystem::path sourceDir;
    std::filesystem::path destDir;
    std::string errorMessage;
};

/**
 * Returns true if the file extension (with leading dot, case-insensitive) belongs
 * to original Colonization game assets or optional Viceroy asset extensions/saves:
 * .SS, .PIK, .FF, .PAL, .MP, .MOV, .TXT, .DAT, .BIN, .COL, .SAV, .SF2, .EXT.
 */
bool isCopyableAssetExtension(std::string_view ext);

/**
 * Validate that a directory contains the mandatory base Colonization assets
 * (VICEROY.PAL, FONTINTR.FF, FONTSMAL.FF, NAMES.TXT, GAME.TXT, LABELS.TXT, MENU.TXT)
 * using case-insensitive filename matching.
 */
AssetValidationResult validateAssetsDirectory(const std::filesystem::path& dir);

/**
 * Validate dir directly or search common GOG/Steam/DOS subdirectories
 * (COLONIZE, colonize, MPS/COLONIZE, mps/colonize, game) for valid assets.
 */
AssetValidationResult resolveSourceAssetsDirectory(const std::filesystem::path& dir);

/**
 * Copy all required and optional Colonization asset files from sourceDir (resolved
 * via resolveSourceAssetsDirectory) into destDir, normalizing DOS filenames to
 * uppercase so case-sensitive filesystems work consistently.
 */
AssetCopyResult copyRequiredAssets(const std::filesystem::path& sourceDir,
                                     const std::filesystem::path& destDir);

} // namespace Viceroy
