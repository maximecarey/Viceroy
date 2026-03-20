#include <iostream>
#include <fstream>
#include "colonize/MadsPack.h"
#include "colonize/Font.h"

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <font.FF>\n";
        return 1;
    }
    
    try {
        Colonize::MadsPack pack(argv[1]);
        Colonize::Font font(pack);
        
        std::cout << "Font: " << argv[1] << "\n";
        std::cout << "Max height: " << (int)font.getMaxHeight() << "\n";
        std::cout << "Max width: " << (int)font.getMaxWidth() << "\n";
        std::cout << "\nCharacter widths (non-zero means char exists):\n";
        
        std::cout << "\nUppercase:\n";
        for (char c = 'A'; c <= 'Z'; c++) {
            int w = font.getCharWidth(c);
            std::cout << c << "=" << w << " ";
        }
        
        std::cout << "\n\nLowercase:\n";
        for (char c = 'a'; c <= 'z'; c++) {
            int w = font.getCharWidth(c);
            std::cout << c << "=" << w << " ";
        }
        
        std::cout << "\n\nDigits:\n";
        for (char c = '0'; c <= '9'; c++) {
            int w = font.getCharWidth(c);
            std::cout << c << "=" << w << " ";
        }
        
        std::cout << "\n";
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    
    return 0;
}
