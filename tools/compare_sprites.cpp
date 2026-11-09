#include <iostream>
#include <fstream>
#include "colonize/MadsPack.h"
#include "colonize/SpriteSheet.h"

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "Usage: " << argv[0] << " file1.SS file2.SS\n";
        return 1;
    }
    
    std::ifstream f1(argv[1], std::ios::binary);
    std::ifstream f2(argv[2], std::ios::binary);
    
    if (!f1 || !f2) {
        std::cerr << "Failed to open files\n";
        return 1;
    }
    
    Colonize::MadsPack pack1(f1);
    Colonize::MadsPack pack2(f2);
    
    Colonize::SpriteSheet ss1(pack1);
    Colonize::SpriteSheet ss2(pack2);
    
    std::cout << argv[1] << ": " << ss1.getSpriteCount() << " sprites\n";
    std::cout << argv[2] << ": " << ss2.getSpriteCount() << " sprites\n";
    
    if (ss1.getSpriteCount() > 54) {
        auto& s = ss1.getSprite(54);
        std::cout << "Sprite 54: " << s.getWidth() << "x" << s.getHeight() << "\n";
        auto& p = s.getPixels();
        for (int y = 0; y < s.getHeight(); ++y) {
            for (int x = 0; x < s.getWidth(); ++x) {
                int col = p[y * s.getWidth() + x];
                if (col == 0) std::cout << " . ";
                else std::cout << (col < 10 ? " " : "") << col << " ";
            }
            std::cout << "\n";
        }
    }
    return 0;
}
