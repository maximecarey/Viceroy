#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Viceroy {

struct AssetValidationResult {
    bool valid = false;
    std::filesystem::path resolvedDir;
    std::vector<std::string> missingRequiredFiles;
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
 * Validate that a directory contains all mandatory base Colonization assets
 * (VICEROY.PAL, FONTINTR.FF, FONTSMAL.FF, NAMES.TXT, GAME.TXT, LABELS.TXT,
 * MENU.TXT, COLDIG.BIN, GSOUND.COL) using case-insensitive filename matching.
 */
AssetValidationResult validateAssetsDirectory(const std::filesystem::path& dir);

/**
 * Validate dir directly or search common GOG/Steam/DOS subdirectories
 * (COLONIZE, colonize, MPS/COLONIZE, mps/colonize, game) for valid assets.
 */
AssetValidationResult resolveSourceAssetsDirectory(const std::filesystem::path& dir);

/**
 * Parse Steam's libraryfolders.vdf and return all configured Steam library root paths.
 */
std::vector<std::filesystem::path> parseSteamLibraryFoldersVdf(
    const std::filesystem::path& vdfPath);

/**
 * Attempt to auto-detect an existing Sid Meier's Colonization installation from
 * Steam libraries (via default Steam roots + libraryfolders.vdf) and common GOG
 * install directories on Windows, macOS, and Linux.
 * Returns the resolved directory containing the Colonization data files if found.
 */
std::optional<std::filesystem::path> detectInstalledAssetsDirectory(
    const std::vector<std::filesystem::path>& extraSteamRoots = {});

/**
 * Copy all required and optional Colonization asset files from sourceDir (resolved
 * via resolveSourceAssetsDirectory) into destDir, normalizing DOS filenames to
 * uppercase so case-sensitive filesystems work consistently.
 */
AssetCopyResult copyRequiredAssets(const std::filesystem::path& sourceDir,
                                     const std::filesystem::path& destDir);

} // namespace Viceroy
