#include "colonize/Font.h"
#include <stdexcept>
#include <cstring>

namespace Colonize {

Font::Font(const MadsPack& madsPack) {
    if (madsPack.getCount() < 1) {
        throw std::runtime_error("Invalid font format: insufficient entries");
    }

    const auto& fontData = madsPack.getItem(0)._data;
    
    // Read max dimensions
    _maxHeight = fontData[0];
    _maxWidth = fontData[1];

    // Read character widths
    // File has 128 bytes of width data at offset 2
    // Character widths are shifted: char N uses width at file position 2+(N-1)
    // So _charWidths[1] = file[2], _charWidths[2] = file[3], etc.
    _charWidths[0] = 0;
    std::memcpy(_charWidths.data() + 1, fontData.data() + 2, 127);

    // Calculate start offset for character data
    uint32_t startOffset = 2 + 128 + 256;
    uint32_t fontDataSize = fontData.size() - startOffset;

    // Read character offsets
    // Offsets are also shifted: char N uses offset at file position 2+128+(N-1)*2
    // So _charOffsets[1] = file[2+128+0], _charOffsets[2] = file[2+128+2], etc.
    _charOffsets[0] = 0;
    for (size_t i = 1; i < 128; ++i) {
        uint16_t val;
        std::memcpy(&val, fontData.data() + (2 + 128 + (i - 1) * 2), 2);
        _charOffsets[i] = val - startOffset;
    }

    // Store character data
    _charData.resize(fontDataSize);
    std::memcpy(_charData.data(), fontData.data() + startOffset, fontDataSize);
}

int Font::calculateBpp(int charWidth) {
    if (charWidth > 12) return 4;
    if (charWidth > 8)  return 3;
    if (charWidth > 4)  return 2;
    return 1;
}

std::vector<uint8_t> Font::getCharacterPixels(char c) const {
    char theChar = c & 0x7F;
    int charWidth = _charWidths[theChar];
    
    if (charWidth == 0) {
        return {};
    }

    size_t dataOffset = _charOffsets[theChar];
    return decodeCharacter(c, dataOffset);
}

std::vector<uint8_t> Font::decodeCharacter(char c, size_t& dataOffset) const {
    char theChar = c & 0x7F;
    int charWidth = _charWidths[theChar];
    int charBpp = calculateBpp(charWidth);
    
    std::vector<uint8_t> pixels;
    pixels.reserve(_maxHeight * charBpp * 4);

    for (int i = 0; i < _maxHeight; ++i) {
        // Each character stores exactly charBpp bytes per row (no padding)
        for (int j = 0; j < charBpp; ++j) {
            uint8_t val = _charData[dataOffset++];
            
            // Decode 4 pixels from each byte (2 bits each, MSB first)
            // Bits 7-6, then 5-4, then 3-2, then 1-0
            pixels.push_back(FONT_COLORS[(val >> 6) & 0x03]);
            pixels.push_back(FONT_COLORS[(val >> 4) & 0x03]);
            pixels.push_back(FONT_COLORS[(val >> 2) & 0x03]);
            pixels.push_back(FONT_COLORS[(val >> 0) & 0x03]);
        }
    }

    return pixels;
}

int Font::calculateStringWidth(const std::string& text, int spaceWidth) const {
    int width = 0;
    
    for (char c : text) {
        width += _charWidths[c & 0x7F] + spaceWidth;
    }
    
    return text.empty() ? 0 : width - spaceWidth;  // Remove last space
}

} // namespace Colonize