#pragma once
#include <vector>
#include <cstdint>
#include <array>
#include "MadsPack.h"

namespace Colonize {

class Font {
public:
    static constexpr size_t MAX_CHARS = 128;
    static constexpr std::array<uint8_t, 4> FONT_COLORS = {0xFF, 0x0F, 0x07, 0x08};

    explicit Font(const MadsPack& madsPack);

    // Accessors
    uint8_t getMaxHeight() const { return _maxHeight; }
    uint8_t getMaxWidth() const { return _maxWidth; }
    uint8_t getCharWidth(char c) const { return _charWidths[c & 0x7F]; }
    
    // Get the pixel data for a specific character
    std::vector<uint8_t> getCharacterPixels(char c) const;
    
    // Helper to calculate string width with given spacing
    int calculateStringWidth(const std::string& text, int spaceWidth) const;

private:
    static int calculateBpp(int charWidth);
    std::vector<uint8_t> decodeCharacter(char c, size_t& dataOffset) const;

    uint8_t _maxHeight;
    uint8_t _maxWidth;
    std::array<uint8_t, MAX_CHARS> _charWidths;
    std::array<uint32_t, MAX_CHARS> _charOffsets;
    std::vector<uint8_t> _charData;
};

} // namespace Colonize