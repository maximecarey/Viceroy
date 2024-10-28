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

private:
    void loadSprites(const MadsPack& madsPack);
    void parseHeader(const std::vector<uint8_t>& headerData, size_t spriteCount);

    struct SpriteInfo {
        uint32_t startOffset;
        uint32_t length;
        uint16_t widthPadded;
        uint16_t heightPadded;
        uint16_t width;
        uint16_t height;
    };

    std::vector<Sprite> _sprites;
    std::optional<Palette> _palette;
    std::vector<SpriteInfo> _spriteInfos;
};

} // namespace Colonize