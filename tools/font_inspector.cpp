#include <algorithm>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

#include "colonize/Font.h"
#include "colonize/MadsPack.h"
#include "colonize/Palette.h"

namespace {

std::string hexByte(uint8_t value) {
    std::ostringstream out;
    out << std::uppercase << std::hex << std::setw(2) << std::setfill('0')
        << static_cast<int>(value);
    return out.str();
}

std::string xmlEscape(const std::string& text) {
    std::string escaped;
    escaped.reserve(text.size());
    for (char c : text) {
        switch (c) {
            case '&': escaped += "&amp;"; break;
            case '<': escaped += "&lt;"; break;
            case '>': escaped += "&gt;"; break;
            case '\"': escaped += "&quot;"; break;
            case '\'': escaped += "&apos;"; break;
            default: escaped += c; break;
        }
    }
    return escaped;
}

std::string glyphLabel(int code) {
    std::ostringstream out;
    out << '[' << std::setw(2) << std::setfill('0') << code << "] ";

    if (code == 32) {
        out << "SPACE";
    } else if (std::isprint(code)) {
        out << '\'' << static_cast<char>(code) << '\'';
    } else {
        out << "0x" << std::uppercase << std::hex << std::setw(2)
            << std::setfill('0') << code;
    }
    return out.str();
}

std::string defaultOutputPath(const std::string& fontPath) {
    const size_t slash = fontPath.find_last_of("/\\");
    std::string filename = slash == std::string::npos ? fontPath : fontPath.substr(slash + 1);
    const size_t dot = filename.find_last_of('.');
    if (dot != std::string::npos) {
        filename = filename.substr(0, dot);
    }
    return filename + "-font-grid.svg";
}

std::string defaultPalettePath(const std::string& fontPath) {
    const size_t slash = fontPath.find_last_of("/\\");
    if (slash == std::string::npos) {
        return "VICEROY.PAL";
    }
    return fontPath.substr(0, slash + 1) + "VICEROY.PAL";
}

std::string textColorForBackground(const Colonize::Color& color) {
    const int luminance = (color.r * 299 + color.g * 587 + color.b * 114) / 1000;
    return luminance >= 140 ? "#111111" : "#F5F5F5";
}

void appendCell(std::ostream& out, int x, int y, int cellSize, uint8_t index,
                const Colonize::Palette& palette) {
    const Colonize::Color color = palette.getColor(index);
    const std::string fill = "rgb(" + std::to_string(color.r) + ',' +
                             std::to_string(color.g) + ',' +
                             std::to_string(color.b) + ')';
    const std::string label = hexByte(index);
    const std::string textFill = textColorForBackground(color);

    out << "<rect x=\"" << x << "\" y=\"" << y
        << "\" width=\"" << cellSize << "\" height=\"" << cellSize
        << "\" fill=\"" << fill
        << "\" stroke=\"#202020\" stroke-width=\"1\"/>\n";
    out << "<text x=\"" << (x + cellSize / 2) << "\" y=\"" << (y + cellSize / 2)
        << "\" text-anchor=\"middle\" dominant-baseline=\"middle\""
        << " font-family=\"Menlo, Consolas, monospace\" font-size=\""
        << std::max(9, cellSize / 3)
        << "\" fill=\"" << textFill << "\">"
        << label << "</text>\n";
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc < 2 || argc > 4) {
        std::cerr << "Usage: " << argv[0]
                  << " <font.FF> [palette.PAL] [output.svg]\n";
        return 1;
    }

    const std::string fontPath = argv[1];
    const std::string palettePath = argc >= 3 ? argv[2] : defaultPalettePath(fontPath);
    const std::string outputPath = argc >= 4 ? argv[3] : defaultOutputPath(fontPath);

    try {
        std::ifstream fontStream(fontPath, std::ios::binary);
        if (!fontStream) {
            throw std::runtime_error("Failed to open font file: " + fontPath);
        }

        std::ifstream paletteStream(palettePath, std::ios::binary);
        if (!paletteStream) {
            throw std::runtime_error("Failed to open palette file: " + palettePath);
        }

        Colonize::MadsPack pack(fontStream);
        Colonize::Font font(pack);
        Colonize::Palette palette(paletteStream);

        std::ofstream out(outputPath);
        if (!out) {
            throw std::runtime_error("Failed to open output file: " + outputPath);
        }

        constexpr int columns = 8;
        constexpr int firstChar = 0;
        constexpr int lastChar = 127;
        constexpr int outerPadding = 24;
        constexpr int headerHeight = 26;
        constexpr int footerHeight = 22;
        constexpr int panelGap = 16;
        constexpr int cellSize = 24;
        constexpr int panelInnerPadding = 12;

        const int glyphPixelWidth = Colonize::Font::calculateBpp(font.getMaxWidth()) * 4;
        const int glyphPixelHeight = font.getMaxHeight();
        const int panelWidth = panelInnerPadding * 2 + glyphPixelWidth * cellSize;
        const int panelHeight = panelInnerPadding * 2 + headerHeight + footerHeight + glyphPixelHeight * cellSize;
        const int rows = ((lastChar - firstChar) + columns) / columns;
        const int svgWidth = outerPadding * 2 + columns * panelWidth + (columns - 1) * panelGap;
        const int svgHeight = outerPadding * 2 + rows * panelHeight + (rows - 1) * panelGap;

        out << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << svgWidth
            << "\" height=\"" << svgHeight << "\" viewBox=\"0 0 "
            << svgWidth << ' ' << svgHeight << "\">\n";
        out << "<rect width=\"100%\" height=\"100%\" fill=\"#111111\"/>\n";
        out << "<style>"
               "text{font-family:Menlo,Consolas,monospace;}"
               ".title{fill:#f0f0f0;font-size:15px;font-weight:bold;}"
               ".meta{fill:#d0d0d0;font-size:11px;}"
               ".panel{fill:#1b1b1b;stroke:#666;stroke-width:1;}"
               ".panel-title{fill:#ffffff;font-size:12px;font-weight:bold;}"
               ".panel-meta{fill:#b8b8b8;font-size:10px;}"
            << "</style>\n";

        out << "<text class=\"title\" x=\"" << outerPadding << "\" y=\"18\">"
            << xmlEscape(fontPath) << "</text>\n";
        out << "<text class=\"meta\" x=\"" << outerPadding << "\" y=\"36\">"
            << "Raw font indices per pixel cell. Default mapping table: FF, 0F, 07, 08"
            << "</text>\n";

        for (int code = firstChar; code <= lastChar; ++code) {
            const int index = code - firstChar;
            const int col = index % columns;
            const int row = index / columns;
            const int panelX = outerPadding + col * (panelWidth + panelGap);
            const int panelY = outerPadding + row * (panelHeight + panelGap);
            const int gridX = panelX + panelInnerPadding;
            const int gridY = panelY + panelInnerPadding + headerHeight;

            const int charWidth = font.getCharWidth(static_cast<char>(code));
            const int pixelWidth = font.getCharPixelWidth(static_cast<char>(code));
            const auto pixels = font.getCharacterPixels(static_cast<char>(code));
            const bool hasGlyph = !pixels.empty();

            out << "<g>\n";
            out << "<rect class=\"panel\" x=\"" << panelX << "\" y=\"" << panelY
                << "\" width=\"" << panelWidth << "\" height=\"" << panelHeight << "\"/>\n";
            out << "<text class=\"panel-title\" x=\"" << (panelX + panelInnerPadding)
                << "\" y=\"" << (panelY + 18) << "\">"
                << xmlEscape(glyphLabel(code)) << "</text>\n";
            out << "<text class=\"panel-meta\" x=\"" << (panelX + panelInnerPadding)
                << "\" y=\"" << (panelY + 32) << "\">width=" << charWidth
                << " pixelWidth=" << pixelWidth << "</text>\n";

            out << "<rect x=\"" << gridX << "\" y=\"" << gridY
                << "\" width=\"" << (glyphPixelWidth * cellSize)
                << "\" height=\"" << (glyphPixelHeight * cellSize)
                << "\" fill=\"#2a2a2a\" stroke=\"#444\" stroke-width=\"1\"/>\n";

            if (hasGlyph) {
                for (int py = 0; py < glyphPixelHeight; ++py) {
                    for (int px = 0; px < pixelWidth; ++px) {
                        const size_t pixelIndex = static_cast<size_t>(py) * pixelWidth + px;
                        appendCell(out,
                                   gridX + px * cellSize,
                                   gridY + py * cellSize,
                                   cellSize,
                                   pixels[pixelIndex],
                                   palette);
                    }
                    for (int px = pixelWidth; px < glyphPixelWidth; ++px) {
                        out << "<rect x=\"" << (gridX + px * cellSize) << "\" y=\""
                            << (gridY + py * cellSize) << "\" width=\"" << cellSize
                            << "\" height=\"" << cellSize
                            << "\" fill=\"#1f1f1f\" stroke=\"#2f2f2f\" stroke-width=\"1\"/>\n";
                    }
                }
            }

            out << "</g>\n";
        }

        out << "</svg>\n";

        std::cout << "Wrote " << outputPath << " using palette " << palettePath << "\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
