#include "colonize/SpriteSheet.h"
#include "colonize/RleDecoder.h"
#include "colonize/utils.h"
#include <stdexcept>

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

    if (animHeader.size() >= 20) {
        _overlapY = animHeader[14] | (animHeader[15] << 8);
        _alignment = animHeader[16] | (animHeader[17] << 8);
        _overlapX = animHeader[18] | (animHeader[19] << 8);
    }

    uint8_t spriteCount = animHeader[38];
    
    // Parse sprite information
    auto spriteInfos = parseHeader(madsPack.getItem(1)._data, static_cast<size_t>(spriteCount));

    if (spriteInfos.size() != static_cast<size_t>(spriteCount)) {
        throw std::runtime_error("Sprite count mismatch");
    }

    // Create palette if present and non-empty
    const auto& paletteData = madsPack.getItem(2)._data;
    if (!paletteData.empty()) {
        _palette = Palette(paletteData);
    }

    // Load all sprites
    const auto& spriteData = madsPack.getItem(3)._data;
    _sprites.reserve(spriteCount);

    for (const auto& info : spriteInfos) {
        auto pixels = RleDecoder::decode(
            spriteData, 
            info.startOffset, 
            info.length, 
            info.height, 
            info.width
        );
        
        _sprites.emplace_back(std::move(pixels), info.width, info.height, info.anchorX, info.anchorY);
    }
}

const Palette& SpriteSheet::getPalette() const {
    if (!hasPalette()) {
        throw std::runtime_error("No palette available in sprite sheet");
    }
    return *_palette;
}

std::vector<SpriteSheet::SpriteInfo> SpriteSheet::parseHeader(const std::vector<uint8_t>& headerData, size_t spriteCount) {
    if (headerData.size() < spriteCount * 16) {
        throw std::runtime_error("Sprite sheet header too small for expected sprite count");
    }

    const uint8_t* data = headerData.data();
    size_t offset = 0;

    std::vector<SpriteInfo> spriteInfos;
    spriteInfos.reserve(spriteCount);

    for (size_t i = 0; i < spriteCount; ++i) {
        SpriteInfo info;
        
        info.startOffset = ReadLE<uint32_t>(data + offset);
        offset += 4;
        info.length = ReadLE<uint32_t>(data + offset);
        offset += 4;
        info.anchorX = ReadLE<int16_t>(data + offset);
        offset += 2;
        info.anchorY = ReadLE<int16_t>(data + offset);
        offset += 2;
        info.width = ReadLE<uint16_t>(data + offset);
        offset += 2;
        info.height = ReadLE<uint16_t>(data + offset);
        offset += 2;

        spriteInfos.push_back(info);
    }

    return spriteInfos;
}

const Sprite& SpriteSheet::getSprite(size_t index) const {
    if (index >= _sprites.size()) {
        throw std::out_of_range("Sprite index out of range");
    }
    return _sprites[index];
}

} // namespace Colonize