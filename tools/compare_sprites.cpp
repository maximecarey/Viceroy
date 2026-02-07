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
    
    if (ss1.getSpriteCount() > 0 && ss2.getSpriteCount() > 0) {
        auto& s1 = ss1.getSprite(0);
        auto& s2 = ss2.getSprite(0);
        std::cout << "\nFirst sprite comparison:\n";
        std::cout << argv[1] << "[0]: " << s1.getWidth() << "x" << s1.getHeight() << "\n";
        std::cout << argv[2] << "[0]: " << s2.getWidth() << "x" << s2.getHeight() << "\n";
        
        if (s1.getWidth() == s2.getWidth() && s1.getHeight() == s2.getHeight()) {
            auto& p1 = s1.getPixels();
            auto& p2 = s2.getPixels();
            int diff = 0;
            for (size_t i = 0; i < p1.size() && i < p2.size(); i++) {
                if (p1[i] != p2[i]) diff++;
            }
            std::cout << "Pixel differences: " << diff << " / " << p1.size() << "\n";
        } else {
            std::cout << "Different dimensions - cannot compare pixels\n";
        }
    }
    return 0;
}
