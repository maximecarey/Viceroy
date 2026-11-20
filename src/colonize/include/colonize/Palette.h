#pragma once
#include <vector>
#include <istream>
#include <cstdint>

namespace Colonize {

struct Color {
    uint8_t r, g, b;
};

class Palette {
public:
    explicit Palette(const std::vector<uint8_t>& data);
    explicit Palette(std::istream& stream);
    
    Color getColor(uint8_t index) const { return _colors[index]; }
    void setColor(uint8_t index, Color color) {
        if (index < _colors.size()) {
            _colors[index] = color;
        }
    }
    const Color* getData() const { return _colors.data(); }
    size_t size() const { return _colors.size(); }

private:
    void loadColors(const std::vector<uint8_t>& data);
    std::vector<Color> _colors;
};

} // namespace Colonize