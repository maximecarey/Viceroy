#pragma once
#include <vector>
#include <cstdint>
#include <array>
#include <optional>
#include <string>
#include "MadsPack.h"

namespace Colonize {

struct RGBA {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 0;
};

struct RenderedTextLine {
    size_t startIndex = 0;
    size_t length = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    int advanceWidth = 0;
};

struct RenderedText {
    std::vector<RGBA> pixels;
    int width = 0;
    int height = 0;
    int advanceWidth = 0;
    int lineHeight = 0;
    std::vector<RenderedTextLine> lines;
};

struct TextRenderOptions {
    RGBA textColor{255, 255, 255, 255};
    RGBA highlightColor{255, 255, 255, 255};
    RGBA shadowColor{0, 0, 0, 255};
    std::optional<int> maxWidth;
    bool wrap = false;
    int spaceWidth = 0;
};

class Font {
public:
    static constexpr size_t MAX_CHARS = 128;
    static constexpr std::array<uint8_t, 4> FONT_COLORS = {0xFF, 0x0F, 0x07, 0x08};

    explicit Font(const MadsPack& madsPack);

    // Accessors
    uint8_t getMaxHeight() const { return _maxHeight; }
    uint8_t getMaxWidth() const { return _maxWidth; }
    uint8_t getCharWidth(char c) const { return _charWidths[c & 0x7F]; }
    
    // Get the pixel width for a character (may be larger than charWidth due to encoding)
    int getCharPixelWidth(char c) const {
        int charWidth = _charWidths[c & 0x7F];
        if (charWidth == 0) return 0;
        return calculateBpp(charWidth) * 4;
    }
    
    // Get the pixel data for a specific character (cached)
    const std::vector<uint8_t>& getCharacterPixels(char c) const;

    // Render a string into an RGBA bitmap with optional wrapping.
    RenderedText renderText(const std::string& text, const TextRenderOptions& options) const;

    // Measure the advance width of a string without rendering.
    int measureTextWidth(const std::string& text, int spaceWidth = 0) const;
    
    // Helper to calculate string width with given spacing
    int calculateStringWidth(const std::string& text, int spaceWidth = 0) const;
    
    // Calculate bytes per pixel row for a given character width
    static int calculateBpp(int charWidth);

private:
    std::vector<uint8_t> decodeCharacter(char c, size_t& dataOffset) const;

    uint8_t _maxHeight;
    uint8_t _maxWidth;
    std::array<uint8_t, MAX_CHARS> _charWidths;
    std::array<uint32_t, MAX_CHARS> _charOffsets;
    std::vector<uint8_t> _charData;
    std::array<std::vector<uint8_t>, MAX_CHARS> _cachedGlyphs;
};

} // namespace Colonize