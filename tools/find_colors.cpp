#include <iostream>
#include <fstream>
#include <vector>
#include <map>
#include "colonize/MadsPack.h"
#include "colonize/SpriteSheet.h"
#include "colonize/Palette.h"

int main() {
    std::ifstream palFile("assets/VICEROY.PAL", std::ios::binary);
    if (!palFile) {
        std::cerr << "Could not open palette\n";
        return 1;
    }
    Colonize::Palette palette(palFile);
    
    std::cout << "--- VICEROY.PAL (256 Colors) ---\n";
    for (size_t i = 0; i < palette.size(); i++) {
        auto c = palette.getColor(static_cast<uint8_t>(i));
        std::cout << "[" << i << "] RGB=(" << (int)c.r << "," << (int)c.g << "," << (int)c.b << ")\t";
        if ((i + 1) % 4 == 0) std::cout << "\n";
    }
    return 0;
}
