#pragma once
#include <vector>
#include <memory>
#include <optional>
#include "Sprite.h"
#include "MadsPack.h"
#include "Palette.h"

namespace Colonize {

class SpriteSheet {
public:
    explicit SpriteSheet(const MadsPack& madsPack);

    // Get a specific sprite by index
    const Sprite& getSprite(size_t index) const;
    
    // Get total number of sprites
    size_t getSpriteCount() const { return _sprites.size(); }
    
    // Get the embedded palette if any
    bool hasPalette() const { return _palette.has_value(); }
    const Palette& getPalette() const;

    // DOS MadsPack animHeader layout metadata (word 7=overlapY, 8=alignment, 9=overlapX)
    int getOverlapY() const { return _overlapY; }
    int getAlignment() const { return _alignment; }
    int getOverlapX() const { return _overlapX; }

private:
    struct SpriteInfo {
        uint32_t startOffset;
        uint32_t length;
        int16_t anchorX;
        int16_t anchorY;
        uint16_t width;
        uint16_t height;
    };

    static std::vector<SpriteInfo> parseHeader(const std::vector<uint8_t>& headerData, size_t spriteCount);

    std::vector<Sprite> _sprites;
    std::optional<Palette> _palette;
    int _overlapY{0};
    int _alignment{1}; // 0 = Left, 1 = Center, 2 = Right
    int _overlapX{0};
};

} // namespace Colonize