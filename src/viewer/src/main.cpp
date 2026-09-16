#include <iostream>
#include <SDL2/SDL.h>
#include "AssetViewer.h"

using namespace Colonize;

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "Colonization Asset Viewer\n";
        std::cout << "Usage: " << argv[0] << " <filename> [--export <output.bmp>] [--assets <dir>]\n";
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
        std::cout << "  --export <output>      Export map/save to BMP file, audio to WAV dir, or music to MIDI dir\n";
        std::cout << "  --assets <dir>         Directory containing game assets (VICEROY.PAL, etc.)\n";
        return 1;
    }

    try {
        std::filesystem::path filepath = argv[1];
        if (!std::filesystem::exists(filepath)) {
            throw std::runtime_error("File not found: " + filepath.string());
        }

        std::string exportPath;
        std::string assetsDir;
        for (int i = 2; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--export" && i + 1 < argc) {
                exportPath = argv[++i];
            } else if (arg == "--assets" && i + 1 < argc) {
                assetsDir = argv[++i];
            }
        }

        AssetViewer viewer;
        if (!exportPath.empty()) {
            viewer.exportAsset(filepath, exportPath, assetsDir);
        } else {
            viewer.viewAsset(filepath, assetsDir);
        }

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}