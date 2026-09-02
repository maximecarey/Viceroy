#pragma once
#include <vector>
#include <cstdint>

namespace Colonize {

class Sprite {
public:
    Sprite(std::vector<uint8_t> pixels, uint16_t width, uint16_t height, int16_t anchorX = 0, int16_t anchorY = 0)
        : _pixels(std::move(pixels)), _width(width), _height(height), _anchorX(anchorX), _anchorY(anchorY) {}

    const std::vector<uint8_t>& getPixels() const { return _pixels; }
    uint16_t getWidth() const { return _width; }
    uint16_t getHeight() const { return _height; }
    int16_t getAnchorX() const { return _anchorX; }
    int16_t getAnchorY() const { return _anchorY; }

private:
    std::vector<uint8_t> _pixels;
    uint16_t _width;
    uint16_t _height;
    int16_t _anchorX{0};
    int16_t _anchorY{0};
};

} // namespace Colonize