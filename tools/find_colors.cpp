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
    
    std::vector<std::string> testFiles = {
        "assets/PHYS0.SS", "assets/DUTCH1.SS", "assets/ICONS.SS", "assets/BUILDING.SS", "assets/TERRAIN.SS"
    };
    for (const auto& f : testFiles) {
        std::ifstream ssFile(f, std::ios::binary);
        if (!ssFile) continue;
        Colonize::MadsPack pack(ssFile);
        Colonize::SpriteSheet ss(pack);
        std::map<uint8_t, int> counts;
        for (size_t s = 0; s < ss.getSpriteCount(); s++) {
            const auto& sp = ss.getSprite(s);
            for (uint8_t px : sp.getPixels()) {
                counts[px]++;
            }
        }
        std::cout << f << " (" << ss.getSpriteCount() << " sprites):\n";
        std::cout << "  Index 0 count: " << counts[0] << "\n";
        std::cout << "  Index 255 count: " << counts[255] << "\n";
    }
    return 0;
}
