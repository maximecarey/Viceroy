#pragma once
#include <vector>
#include <cstdint>

namespace Colonize {

class Sprite {
public:
    Sprite(std::vector<uint8_t> pixels, uint16_t width, uint16_t height)
        : _pixels(std::move(pixels)), _width(width), _height(height) {}

    const std::vector<uint8_t>& getPixels() const { return _pixels; }
    uint16_t getWidth() const { return _width; }
    uint16_t getHeight() const { return _height; }

private:
    std::vector<uint8_t> _pixels;
    uint16_t _width;
    uint16_t _height;
};

} // namespace Colonize