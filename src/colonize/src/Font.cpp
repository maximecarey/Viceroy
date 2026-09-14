#include "colonize/Font.h"
#include "colonize/utils.h"
#include <stdexcept>
#include <cstring>
#include <algorithm>

namespace Colonize {

namespace {

struct WrappedLine {
    std::string text;
    size_t startIndex = 0;
    size_t length = 0;
    int width = 0;
};

RGBA transparentPixel() {
    return RGBA{0, 0, 0, 0};
}

int spaceWidthFor(const Font& font, const TextRenderOptions& options) {
    if (options.spaceWidth > 0) {
        return options.spaceWidth;
    }
    int fontSpace = font.getCharWidth(' ');
    return fontSpace > 0 ? fontSpace : 4;
}

int measureWidth(const Font& font, const std::string& text, int spaceWidth) {
    if (spaceWidth <= 0) {
        int fontSpace = font.getCharWidth(' ');
        spaceWidth = fontSpace > 0 ? fontSpace : 4;
    }
    int width = 0;
    for (char c : text) {
        if (c == ' ') {
            width += spaceWidth;
            continue;
        }
        width += font.getCharWidth(c);
    }
    return width;
}

int measureRenderedWidth(const Font& font, const std::string& text, int spaceWidth) {
    if (spaceWidth <= 0) {
        int fontSpace = font.getCharWidth(' ');
        spaceWidth = fontSpace > 0 ? fontSpace : 4;
    }
    int currentX = 0;
    int maxExtent = 0;

    for (char c : text) {
        if (c == ' ') {
            currentX += spaceWidth;
            continue;
        }

        int charWidth = font.getCharWidth(c);
        int pixelWidth = font.getCharPixelWidth(c);

        if (pixelWidth > 0) {
            maxExtent = std::max(maxExtent, currentX + pixelWidth);
        }

        currentX += charWidth;
    }

    return maxExtent;
}

std::vector<WrappedLine> wrapParagraph(const Font& font, const std::string& paragraph,
                                       size_t paragraphStart, int maxWidth, int spaceWidth) {
    std::vector<WrappedLine> lines;
    if (paragraph.empty()) {
        lines.push_back(WrappedLine{"", paragraphStart, 0, 0});
        return lines;
    }

    size_t index = 0;
    while (index < paragraph.size()) {
        while (index < paragraph.size() && paragraph[index] == ' ') {
            ++index;
        }
        if (index >= paragraph.size()) {
            break;
        }

        size_t lineStart = index;
        size_t lineEnd = index;
        int lineWidth = 0;
        bool consumedWord = false;

        while (index < paragraph.size()) {
            while (index < paragraph.size() && paragraph[index] == ' ') {
                ++index;
            }
            if (index >= paragraph.size()) {
                break;
            }

            size_t wordStart = index;
            while (index < paragraph.size() && paragraph[index] != ' ') {
                ++index;
            }

            std::string candidate = paragraph.substr(lineStart, lineEnd - lineStart);
            if (!candidate.empty()) {
                candidate += ' ';
            }
            candidate += paragraph.substr(wordStart, index - wordStart);

            int candidateWidth = measureWidth(font, candidate, spaceWidth);
            if (consumedWord && candidateWidth > maxWidth) {
                index = wordStart;
                break;
            }

            lineEnd = index;
            lineWidth = candidateWidth;
            consumedWord = true;

            if (candidateWidth > maxWidth) {
                break;
            }
        }

        if (!consumedWord) {
            break;
        }

        std::string lineText = paragraph.substr(lineStart, lineEnd - lineStart);
        lines.push_back(WrappedLine{lineText, paragraphStart + lineStart, lineText.size(), lineWidth});

        while (index < paragraph.size() && paragraph[index] == ' ') {
            ++index;
        }
    }

    if (lines.empty()) {
        lines.push_back(WrappedLine{"", paragraphStart, 0, 0});
    }

    return lines;
}

std::vector<WrappedLine> layoutLines(const Font& font, const std::string& text,
                                     const TextRenderOptions& options) {
    std::vector<WrappedLine> lines;
    const int spaceWidth = spaceWidthFor(font, options);

    size_t paragraphStart = 0;
    while (paragraphStart <= text.size()) {
        size_t paragraphEnd = text.find('\n', paragraphStart);
        if (paragraphEnd == std::string::npos) {
            paragraphEnd = text.size();
        }

        std::string paragraph = text.substr(paragraphStart, paragraphEnd - paragraphStart);
        if (options.wrap && options.maxWidth.has_value() && options.maxWidth.value() > 0) {
            auto wrapped = wrapParagraph(font, paragraph, paragraphStart, options.maxWidth.value(), spaceWidth);
            lines.insert(lines.end(), wrapped.begin(), wrapped.end());
        } else {
            lines.push_back(WrappedLine{
                paragraph,
                paragraphStart,
                paragraph.size(),
                measureWidth(font, paragraph, spaceWidth)
            });
        }

        if (paragraphEnd == text.size()) {
            break;
        }
        paragraphStart = paragraphEnd + 1;
        if (paragraphStart == text.size()) {
            lines.push_back(WrappedLine{"", paragraphStart, 0, 0});
            break;
        }
    }

    if (lines.empty()) {
        lines.push_back(WrappedLine{"", 0, 0, 0});
    }

    return lines;
}

} // namespace

Font::Font(const MadsPack& madsPack) {
    if (madsPack.getCount() < 1) {
        throw std::runtime_error("Invalid font format: insufficient entries");
    }

    const auto& fontData = madsPack.getItem(0)._data;
    if (fontData.size() < 386) {
        throw std::runtime_error("Invalid font format: header too short");
    }
    
    // Read max dimensions
    _maxHeight = fontData[0];
    _maxWidth = fontData[1];

    // Read character widths
    // File has 128 bytes of width data at offset 2
    // Character widths are shifted: char N uses width at file position 2+(N-1)
    // So _charWidths[1] = file[2], _charWidths[2] = file[3], etc.
    _charWidths[0] = 0;
    std::memcpy(_charWidths.data() + 1, fontData.data() + 2, 127);

    constexpr uint32_t startOffset = 386;
    uint32_t fontDataSize = (fontData.size() >= startOffset) 
        ? static_cast<uint32_t>(fontData.size() - startOffset) : 0;

    // Read character offsets
    // So _charOffsets[1] = file[2+128+0], _charOffsets[2] = file[2+128+2], etc.
    _charOffsets[0] = 0;
    for (size_t i = 1; i < 128; ++i) {
        uint16_t val = ReadLE<uint16_t>(fontData.data() + (2 + 128 + (i - 1) * 2));
        _charOffsets[i] = (val >= startOffset) ? (val - startOffset) : 0;
    }

    // Store character data
    _charData.resize(fontDataSize);
    if (fontDataSize > 0) {
        std::memcpy(_charData.data(), fontData.data() + startOffset, fontDataSize);
    }

    // Pre-decode all glyphs into _cachedGlyphs
    for (size_t i = 0; i < MAX_CHARS; ++i) {
        if (_charWidths[i] > 0) {
            size_t dataOffset = _charOffsets[i];
            _cachedGlyphs[i] = decodeCharacter(static_cast<char>(i), dataOffset);
        }
    }
}

int Font::calculateBpp(int charWidth) {
    if (charWidth > 12) return 4;
    if (charWidth > 8)  return 3;
    if (charWidth > 4)  return 2;
    return 1;
}

const std::vector<uint8_t>& Font::getCharacterPixels(char c) const {
    static const std::vector<uint8_t> empty;
    uint8_t theChar = static_cast<uint8_t>(c) & 0x7F;
    if (theChar >= MAX_CHARS || _charWidths[theChar] == 0) {
        return empty;
    }
    return _cachedGlyphs[theChar];
}

RenderedText Font::renderText(const std::string& text, const TextRenderOptions& options) const {
    RenderedText rendered;
    rendered.lineHeight = _maxHeight;

    auto lines = layoutLines(*this, text, options);
    rendered.lines.reserve(lines.size());
    const int spaceWidth = spaceWidthFor(*this, options);

    int maxWidth = 0;
    int maxAdvanceWidth = 0;
    for (size_t lineIndex = 0; lineIndex < lines.size(); ++lineIndex) {
        const WrappedLine& line = lines[lineIndex];
        int renderedLineWidth = measureRenderedWidth(*this, line.text, spaceWidth);
        maxWidth = std::max(maxWidth, renderedLineWidth);
        maxAdvanceWidth = std::max(maxAdvanceWidth, line.width);
        rendered.lines.push_back(RenderedTextLine{
            line.startIndex,
            line.length,
            static_cast<int>(lineIndex) * _maxHeight,
            renderedLineWidth,
            _maxHeight,
            line.width
        });
    }

    rendered.width = maxWidth;
    rendered.height = static_cast<int>(lines.size()) * _maxHeight;
    rendered.advanceWidth = maxAdvanceWidth;

    if (rendered.width <= 0 || rendered.height <= 0) {
        return rendered;
    }

    rendered.pixels.assign(static_cast<size_t>(rendered.width) * rendered.height, transparentPixel());

    for (size_t lineIndex = 0; lineIndex < lines.size(); ++lineIndex) {
        const WrappedLine& line = lines[lineIndex];
        int currentX = 0;
        int currentY = static_cast<int>(lineIndex) * _maxHeight;

        for (char c : line.text) {
            if (c == ' ') {
                currentX += spaceWidth;
                continue;
            }

            const auto& glyphPixels = getCharacterPixels(c);
            if (glyphPixels.empty()) {
                currentX += getCharWidth(c);
                continue;
            }

            int pixelWidth = getCharPixelWidth(c);
            int charWidth = getCharWidth(c);
            if (pixelWidth == 0 || charWidth == 0) {
                continue;
            }

            for (int row = 0; row < _maxHeight; ++row) {
                for (int col = 0; col < pixelWidth; ++col) {
                    size_t srcIndex = static_cast<size_t>(row) * pixelWidth + col;
                    if (srcIndex >= glyphPixels.size()) {
                        break;
                    }

                    int destX = currentX + col;
                    int destY = currentY + row;
                    if (destX < 0 || destX >= rendered.width || destY < 0 || destY >= rendered.height) {
                        continue;
                    }

                    RGBA pixel;
                    switch (glyphPixels[srcIndex]) {
                        case 0xFF:
                        case 0x00:
                            pixel = transparentPixel();
                            break;
                        case 0x0F:
                            pixel = options.textColor;
                            break;
                        case 0x07:
                            pixel = options.highlightColor;
                            break;
                        case 0x08:
                            pixel = options.shadowColor;
                            break;
                        default:
                            pixel = options.textColor;
                            break;
                    }

                    if (pixel.a == 0) {
                        continue;
                    }

                    rendered.pixels[static_cast<size_t>(destY) * rendered.width + destX] = pixel;
                }
            }

            currentX += charWidth;
        }
    }

    return rendered;
}

int Font::measureTextWidth(const std::string& text, int spaceWidth) const {
    return measureWidth(*this, text, spaceWidth);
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
            uint8_t val = (dataOffset < _charData.size()) ? _charData[dataOffset++] : 0;
            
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
    return measureTextWidth(text, spaceWidth);
}

} // namespace Colonize