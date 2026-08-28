#include <iostream>

int main() {
    // 7x10 cross definition: 0=transparent, 1=black outline, 2=nation color
    const int cross[10][7] = {
        {0, 0, 1, 1, 1, 0, 0},
        {0, 0, 1, 2, 1, 0, 0},
        {0, 0, 1, 2, 1, 0, 0},
        {1, 1, 1, 2, 1, 1, 1},
        {1, 2, 2, 2, 2, 2, 1},
        {1, 1, 1, 2, 1, 1, 1},
        {0, 0, 1, 2, 1, 0, 0},
        {0, 0, 1, 2, 1, 0, 0},
        {0, 0, 1, 2, 1, 0, 0},
        {0, 0, 1, 1, 1, 0, 0},
    };

    std::cout << "=== Cross Pattern (7x10) ===\n";
    for (int y = 0; y < 10; ++y) {
        for (int x = 0; x < 7; ++x) {
            if (cross[y][x] == 0) std::cout << " ";
            else if (cross[y][x] == 1) std::cout << "#";
            else std::cout << "+";
        }
        std::cout << "|\n";
    }
    return 0;
}

