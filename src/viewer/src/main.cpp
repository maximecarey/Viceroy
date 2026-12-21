#include <filesystem>
#include <iostream>
#include <SDL2/SDL.h>
#include "AssetViewer.h"
#include "game/ClientConfig.h"

using namespace Colonize;

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "Colonization Asset Viewer\n";
        std::cout << "Usage: " << argv[0] << " <filename> [--export <output>] [--assets <dir>] [--config <path>]\n";
        std::cout << "Supported formats:\n";
        std::cout << "  .PIK - Pictures\n";
        std::cout << "  .SS  - Sprite sheets\n";
        std::cout << "  .FF  - Fonts\n";
        std::cout << "  .TXT - Animations (OPENING.TXT, CLOSING.TXT, WOODCUT.TXT)\n";
        std::cout << "  .MP  - Map files\n";
        std::cout << "  .SAV - Save game files\n";
        std::cout << "  .BIN - Digitized sound effects (COLDIG.BIN)\n";
        std::cout << "  .COL - Musical soundtrack (GSOUND.COL)\n";
        std::cout << "\nOptions:\n";
        std::cout << "  --export <output>      Export map/save to PNG file, audio to WAV dir, or music to MIDI dir\n";
        std::cout << "  --assets <dir>         Directory containing game assets (defaults to [paths] assets_path in viceroy.cfg)\n";
        std::cout << "  --config <path>        Override viceroy.cfg path\n";
        return 1;
    }

    try {
        std::string exportPath;
        std::string cliAssetsDir;
        std::string configPath;
        for (int i = 2; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--export" && i + 1 < argc) {
                exportPath = argv[++i];
            } else if (arg == "--assets" && i + 1 < argc) {
                cliAssetsDir = argv[++i];
            } else if (arg.rfind("--assets=", 0) == 0) {
                cliAssetsDir = arg.substr(9);
            } else if (arg == "--config" && i + 1 < argc) {
                configPath = argv[++i];
            } else if (arg.rfind("--config=", 0) == 0) {
                configPath = arg.substr(9);
            }
        }

        Viceroy::ClientConfig cfg;
        cfg.load(configPath.empty() ? Viceroy::ClientConfig::defaultConfigPath() : configPath);
        const std::string resolvedAssetsDir = cfg.resolveAssetsPath(cliAssetsDir);

        std::filesystem::path filepath = argv[1];
        if (!std::filesystem::exists(filepath) && !resolvedAssetsDir.empty()) {
            std::filesystem::path candidate = std::filesystem::path(resolvedAssetsDir) / filepath;
            if (std::filesystem::exists(candidate)) {
                filepath = candidate;
            }
        }
        if (!std::filesystem::exists(filepath)) {
            throw std::runtime_error("File not found: " + filepath.string());
        }

        AssetViewer viewer;
        if (!exportPath.empty()) {
            viewer.exportAsset(filepath, exportPath, resolvedAssetsDir);
        } else {
            viewer.viewAsset(filepath, resolvedAssetsDir);
        }

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}