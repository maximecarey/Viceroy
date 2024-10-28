#include "colonize/Palette.h"
#include <stdexcept>

namespace Colonize {

Palette::Palette(const std::vector<uint8_t>& data) {
    loadColors(data);
}

Palette::Palette(std::istream& stream) {
    if (!stream) {
        throw std::runtime_error("Invalid stream for palette file");
    }

    // Read the entire stream into a vector
    std::vector<uint8_t> data(768);  // 256 colors * 3 bytes per color
    stream.read(reinterpret_cast<char*>(data.data()), data.size());
    
    if (stream.gcount() != 768) {
        throw std::runtime_error("Invalid palette data size from stream");
    }

    loadColors(data);
}

void Palette::loadColors(const std::vector<uint8_t>& data) {
    if (data.size() != 768) {
        throw std::runtime_error("Invalid palette data size");
    }

    _colors.resize(256);
    
    // Convert 6-bit to 8-bit colors (multiply by 255/63)
    for (size_t i = 0; i < 256; ++i) {
        _colors[i].r = static_cast<uint8_t>((data[i * 3] * 255) / 63);
        _colors[i].g = static_cast<uint8_t>((data[i * 3 + 1] * 255) / 63);
        _colors[i].b = static_cast<uint8_t>((data[i * 3 + 2] * 255) / 63);
    }
}

} // namespace Colonize