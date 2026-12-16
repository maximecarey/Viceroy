#pragma once

#include <cstddef>
#include <string>

namespace Viceroy {

struct AssetSetupPromptResult {
    bool accepted = false;
    std::string resolvedAssetsPath;
    bool copiedToDefaultDir = false;
    size_t filesCopied = 0;
};

/**
 * Display a standalone SDL2 first-run setup prompt allowing the user to select
 * their original Sid Meier's Colonization (1994) DOS game directory and
 * optionally copy the required asset files into defaultDestDir.
 *
 * Note: This bootstrap dialog runs before VICEROY.PAL or GAME.TXT exist on disk,
 * so it renders using pure SDL2 primitives and an embedded 8x8 ASCII font.
 */
AssetSetupPromptResult promptForAssetsSetup(
    const std::string& defaultDestDir,
    const std::string& configPath,
    const std::string& initialPath = "",
    const std::string& initialError = "");

} // namespace Viceroy
