#include <iostream>
#include <fstream>
#include <cmath>
#include <vector>
#include <algorithm>

struct RGB { uint8_t r, g, b; };

double colorDistance(int r1, int g1, int b1, int r2, int g2, int b2) {
    double dr = r1 - r2;
    double dg = g1 - g2;
    double db = b1 - b2;
    return std::sqrt(2*dr*dr + 4*dg*dg + 3*db*db);
}

int main() {
    std::ifstream pal("assets/VICEROY.PAL", std::ios::binary);
    if (!pal) {
        std::cerr << "Could not open palette\n";
        return 1;
    }
    
    std::vector<RGB> palette(256);
    for (int i = 0; i < 256; i++) {
        uint8_t r, g, b;
        pal.read(reinterpret_cast<char*>(&r), 1);
        pal.read(reinterpret_cast<char*>(&g), 1);
        pal.read(reinterpret_cast<char*>(&b), 1);
        palette[i] = {static_cast<uint8_t>(r * 4), static_cast<uint8_t>(g * 4), static_cast<uint8_t>(b * 4)};
    }
    
    int emphasis_r = 193, emphasis_g = 162, emphasis_b = 63;
    int text_r = 101, text_g = 147, text_b = 66;
    
    std::cout << "Finding closest palette colors...\n\n";
    
    std::vector<std::pair<double, int>> dists;
    
    // Emphasis color
    dists.clear();
    for (int i = 0; i < 256; i++) {
        double d = colorDistance(emphasis_r, emphasis_g, emphasis_b,
                                  palette[i].r, palette[i].g, palette[i].b);
        dists.push_back({d, i});
    }
    std::sort(dists.begin(), dists.end());
    
    std::cout << "EMPHASIS (193,162,63) - Golden:\n";
    for (int j = 0; j < 5; j++) {
        int i = dists[j].second;
        std::cout << "  [" << i << "] = (" << (int)palette[i].r << "," 
                  << (int)palette[i].g << "," << (int)palette[i].b 
                  << ") dist=" << dists[j].first << "\n";
    }
    
    // Text color
    dists.clear();
    for (int i = 0; i < 256; i++) {
        double d = colorDistance(text_r, text_g, text_b,
                                  palette[i].r, palette[i].g, palette[i].b);
        dists.push_back({d, i});
    }
    std::sort(dists.begin(), dists.end());
    
    std::cout << "\nTEXT (101,147,66) - Green:\n";
    for (int j = 0; j < 5; j++) {
        int i = dists[j].second;
        std::cout << "  [" << i << "] = (" << (int)palette[i].r << "," 
                  << (int)palette[i].g << "," << (int)palette[i].b 
                  << ") dist=" << dists[j].first << "\n";
    }
    
    return 0;
}
