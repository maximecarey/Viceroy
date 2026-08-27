#include "colonize/Picture.h"
#include "colonize/utils.h"
#include <stdexcept>

namespace Colonize {

Picture::Picture(const MadsPack& madsPack) {
    if (madsPack.getCount() < 2) {
        throw std::runtime_error("Invalid picture format: insufficient entries");
    }

    // Read header (first chunk)
    const auto& headerData = madsPack.getItem(0)._data;
    if (headerData.size() < 4) {
        throw std::runtime_error("Invalid picture header size");
    }

    // Read dimensions
    _height = ReadLE<uint16_t>(headerData.data());
    _width = ReadLE<uint16_t>(headerData.data() + 2);

    // Get pixel data (second chunk)
    _pixels = madsPack.getItem(1)._data;

    // Check for optional palette (third chunk)
    if (madsPack.getCount() > 2) {
        const auto& paletteData = madsPack.getItem(2)._data;
        if (!paletteData.empty()) {
            _palette.emplace(paletteData);
        }
    }
}

const Palette& Picture::getPalette() const {
    if (!hasPalette()) {
        throw std::runtime_error("No palette available in picture");
    }
    return *_palette;
}

} // namespace Colonize