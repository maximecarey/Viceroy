#pragma once
#include <vector>
#include <memory>
#include <optional>
#include "Palette.h"
#include "MadsPack.h"

namespace Colonize {

class Picture {
public:
    explicit Picture(const MadsPack& madsPack);

    // Accessors
    uint16_t getWidth() const { return _width; }
    uint16_t getHeight() const { return _height; }
    const std::vector<uint8_t>& getPixels() const { return _pixels; }
    
    // Palette handling
    bool hasPalette() const { return _palette.has_value(); }
    const Palette& getPalette() const;

private:
    uint16_t _width;
    uint16_t _height;
    std::vector<uint8_t> _pixels;
    std::optional<Palette> _palette;
};

} // namespace Colonize