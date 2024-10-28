#include "colonize/SpriteSheet.h"
#include "colonize/RleDecoder.h"
#include <stdexcept>
#include <cstring>  // Added for memcpy

namespace Colonize {


SpriteSheet::SpriteSheet(const MadsPack& madsPack) {
    if (madsPack.getCount() < 4) {
        throw std::runtime_error("Invalid sprite sheet format: insufficient entries");
    }

    // Check sprite count from animation header
    const auto& animHeader = madsPack.getItem(0)._data;
    if (animHeader.size() < 39) {
        throw std::runtime_error("Invalid animation header size");
    }

    // Convert to int8_t to properly handle negative values
    int16_t spriteCount = static_cast<int8_t>(animHeader[38]);
    if (spriteCount < 0) {
        spriteCount += 256;
    }
    
    // Parse sprite information
    parseHeader(madsPack.getItem(1)._data, static_cast<size_t>(spriteCount));

    if (_spriteInfos.size() != spriteCount) {
        throw std::runtime_error("Sprite count mismatch");
    }

    // Create palette if present and non-empty
    const auto& paletteData = madsPack.getItem(2)._data;
    if (!paletteData.empty()) {
        // Directly construct the Palette in the optional
        _palette = Palette(paletteData);
    }

    // Load all sprites
    const auto& spriteData = madsPack.getItem(3)._data;
    _sprites.reserve(spriteCount);

    for (const auto& info : _spriteInfos) {
        auto pixels = RleDecoder::decode(
            spriteData, 
            info.startOffset, 
            info.length, 
            info.height, 
            info.width
        );
        
        _sprites.emplace_back(std::move(pixels), info.width, info.height);
    }
}

const Palette& SpriteSheet::getPalette() const {
    if (!hasPalette()) {
        throw std::runtime_error("No palette available in sprite sheet");
    }
    return *_palette;
}

void SpriteSheet::parseHeader(const std::vector<uint8_t>& headerData, size_t spriteCount) {
    if (headerData.empty()) {
        throw std::runtime_error("Empty sprite sheet header");
    }

    const uint8_t* data = headerData.data();
    size_t offset = 0;

    _spriteInfos.reserve(spriteCount);

    for (size_t i = 0; i < spriteCount; ++i) {
        SpriteInfo info;
        
        // Read sprite info (using memcpy to handle alignment)
        std::memcpy(&info.startOffset, data + offset, 4);
        offset += 4;
        std::memcpy(&info.length, data + offset, 4);
        offset += 4;
        std::memcpy(&info.widthPadded, data + offset, 2);
        offset += 2;
        std::memcpy(&info.heightPadded, data + offset, 2);
        offset += 2;
        std::memcpy(&info.width, data + offset, 2);
        offset += 2;
        std::memcpy(&info.height, data + offset, 2);
        offset += 2;

        _spriteInfos.push_back(info);
    }
}

const Sprite& SpriteSheet::getSprite(size_t index) const {
    if (index >= _sprites.size()) {
        throw std::out_of_range("Sprite index out of range");
    }
    return _sprites[index];
}

} // namespace Colonize