#include "colonize/MadsPack.h"
#include "colonize/SpriteSheet.h"
#include <iostream>
#include <fstream>
#include <set>

int main() {
    std::ifstream file("assets/PHYS0.SS", std::ios::binary);
    if (!file) return 1;
    Colonize::MadsPack pack(file);
    Colonize::SpriteSheet sheet(pack);

    for (int i = 149; i <= 149; ++i) {
        const auto& s = sheet.getSprite(i);
        std::cout << "\n=== Sprite " << i << " non-255 colors ===\n";
        std::set<uint8_t> colors;
        for (uint8_t p : s.getPixels()) {
            if (p != 255) colors.insert(p);
        }
        for (uint8_t c : colors) std::cout << (int)c << " ";
        std::cout << "\n";
    }
    return 0;
}
