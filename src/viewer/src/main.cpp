#include <iostream>
#include <SDL2/SDL.h>
#include "AssetViewer.h"

using namespace Colonize;

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cout << "Colonization Asset Viewer\n";
        std::cout << "Usage: " << argv[0] << " <filename>\n";
        std::cout << "Supported formats:\n";
        std::cout << "  .PIK - Pictures\n";
        std::cout << "  .SS  - Sprite sheets\n";
        std::cout << "  .FF  - Fonts\n";
        std::cout << "  .TXT - Animations (OPENING.TXT, CLOSING.TXT, WOODCUT.TXT)\n";
        std::cout << "  .MP  - Map files\n";
        std::cout << "  .SAV - Save game files\n";
        return 1;
    }

    try {
        std::filesystem::path filepath = argv[1];
        if (!std::filesystem::exists(filepath)) {
            throw std::runtime_error("File not found: " + filepath.string());
        }

        AssetViewer viewer;
        viewer.viewAsset(filepath);

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}