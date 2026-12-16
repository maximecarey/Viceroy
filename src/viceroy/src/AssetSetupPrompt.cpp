#include "AssetSetupPrompt.h"
#include "NativeFileDialog.h"
#include "game/AssetSetup.h"

#include <SDL2/SDL.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>

namespace Viceroy {

namespace {

// Embedded 8x8 printable-ASCII bitmap font (chars 32..126, 8 rows MSB-left).
// Used solely for pre-boot setup before VICEROY.PAL / FONT*.FF are available.
constexpr std::array<std::array<uint8_t, 8>, 95> kFont8x8 = {{
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, // ' ' (32)
    {0x18, 0x3C, 0x3C, 0x18, 0x18, 0x00, 0x18, 0x00}, // '!' (33)
    {0x6C, 0x6C, 0x48, 0x00, 0x00, 0x00, 0x00, 0x00}, // '"' (34)
    {0x6C, 0x6C, 0xFE, 0x6C, 0xFE, 0x6C, 0x6C, 0x00}, // '#' (35)
    {0x18, 0x7E, 0xC0, 0x7C, 0x06, 0xFC, 0x18, 0x00}, // '$' (36)
    {0x00, 0xC6, 0xCC, 0x18, 0x30, 0x66, 0xC6, 0x00}, // '%' (37)
    {0x38, 0x6C, 0x38, 0x76, 0xDC, 0xCC, 0x76, 0x00}, // '&' (38)
    {0x18, 0x18, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00}, // ''' (39)
    {0x0C, 0x18, 0x30, 0x30, 0x30, 0x18, 0x0C, 0x00}, // '(' (40)
    {0x30, 0x18, 0x0C, 0x0C, 0x0C, 0x18, 0x30, 0x00}, // ')' (41)
    {0x00, 0x66, 0x3C, 0xFF, 0x3C, 0x66, 0x00, 0x00}, // '*' (42)
    {0x00, 0x18, 0x18, 0x7E, 0x18, 0x18, 0x00, 0x00}, // '+' (43)
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x30}, // ',' (44)
    {0x00, 0x00, 0x00, 0x7E, 0x00, 0x00, 0x00, 0x00}, // '-' (45)
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00}, // '.' (46)
    {0x06, 0x0C, 0x18, 0x30, 0x60, 0xC0, 0x80, 0x00}, // '/' (47)
    {0x7C, 0xC6, 0xCE, 0xDE, 0xF6, 0xE6, 0x7C, 0x00}, // '0' (48)
    {0x18, 0x38, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00}, // '1' (49)
    {0x7C, 0xC6, 0x06, 0x1C, 0x30, 0x66, 0xFE, 0x00}, // '2' (50)
    {0x7C, 0xC6, 0x06, 0x3C, 0x06, 0xC6, 0x7C, 0x00}, // '3' (51)
    {0x1C, 0x3C, 0x6C, 0xCC, 0xFE, 0x0C, 0x1E, 0x00}, // '4' (52)
    {0xFE, 0xC0, 0xC0, 0xFC, 0x06, 0xC6, 0x7C, 0x00}, // '5' (53)
    {0x38, 0x60, 0xC0, 0xFC, 0xC6, 0xC6, 0x7C, 0x00}, // '6' (54)
    {0xFE, 0xC6, 0x0C, 0x18, 0x30, 0x30, 0x30, 0x00}, // '7' (55)
    {0x7C, 0xC6, 0xC6, 0x7C, 0xC6, 0xC6, 0x7C, 0x00}, // '8' (56)
    {0x7C, 0xC6, 0xC6, 0x7E, 0x06, 0x0C, 0x78, 0x00}, // '9' (57)
    {0x00, 0x18, 0x18, 0x00, 0x18, 0x18, 0x00, 0x00}, // ':' (58)
    {0x00, 0x18, 0x18, 0x00, 0x18, 0x18, 0x30, 0x00}, // ';' (59)
    {0x0C, 0x18, 0x30, 0x60, 0x30, 0x18, 0x0C, 0x00}, // '<' (60)
    {0x00, 0x00, 0x7E, 0x00, 0x7E, 0x00, 0x00, 0x00}, // '=' (61)
    {0x60, 0x30, 0x18, 0x0C, 0x18, 0x30, 0x60, 0x00}, // '>' (62)
    {0x7C, 0xC6, 0x0C, 0x18, 0x18, 0x00, 0x18, 0x00}, // '?' (63)
    {0x7C, 0xC6, 0xDE, 0xDE, 0xDC, 0xC0, 0x7C, 0x00}, // '@' (64)
    {0x38, 0x6C, 0xC6, 0xFE, 0xC6, 0xC6, 0xC6, 0x00}, // 'A' (65)
    {0xFC, 0x66, 0x66, 0x7C, 0x66, 0x66, 0xFC, 0x00}, // 'B' (66)
    {0x3C, 0x66, 0xC0, 0xC0, 0xC0, 0x66, 0x3C, 0x00}, // 'C' (67)
    {0xF8, 0x6C, 0x66, 0x66, 0x66, 0x6C, 0xF8, 0x00}, // 'D' (68)
    {0xFE, 0x62, 0x68, 0x78, 0x68, 0x62, 0xFE, 0x00}, // 'E' (69)
    {0xFE, 0x62, 0x68, 0x78, 0x68, 0x60, 0xF0, 0x00}, // 'F' (70)
    {0x3C, 0x66, 0xC0, 0xC0, 0xCE, 0x66, 0x3E, 0x00}, // 'G' (71)
    {0xC6, 0xC6, 0xC6, 0xFE, 0xC6, 0xC6, 0xC6, 0x00}, // 'H' (72)
    {0x3C, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00}, // 'I' (73)
    {0x1E, 0x0C, 0x0C, 0x0C, 0xCC, 0xCC, 0x78, 0x00}, // 'J' (74)
    {0xE6, 0x66, 0x6C, 0x78, 0x6C, 0x66, 0xE6, 0x00}, // 'K' (75)
    {0xF0, 0x60, 0x60, 0x60, 0x62, 0x66, 0xFE, 0x00}, // 'L' (76)
    {0xC6, 0xEE, 0xFE, 0xFE, 0xD6, 0xC6, 0xC6, 0x00}, // 'M' (77)
    {0xC6, 0xE6, 0xF6, 0xDE, 0xCE, 0xC6, 0xC6, 0x00}, // 'N' (78)
    {0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C, 0x00}, // 'O' (79)
    {0xFC, 0x66, 0x66, 0x7C, 0x60, 0x60, 0xF0, 0x00}, // 'P' (80)
    {0x7C, 0xC6, 0xC6, 0xC6, 0xD6, 0xDE, 0x7C, 0x06}, // 'Q' (81)
    {0xFC, 0x66, 0x66, 0x7C, 0x6C, 0x66, 0xE6, 0x00}, // 'R' (82)
    {0x7C, 0xC6, 0x60, 0x38, 0x0C, 0xC6, 0x7C, 0x00}, // 'S' (83)
    {0x7E, 0x7E, 0x5A, 0x18, 0x18, 0x18, 0x3C, 0x00}, // 'T' (84)
    {0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C, 0x00}, // 'U' (85)
    {0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x6C, 0x38, 0x00}, // 'V' (86)
    {0xC6, 0xC6, 0xC6, 0xD6, 0xFE, 0xEE, 0xC6, 0x00}, // 'W' (87)
    {0xC6, 0xC6, 0x6C, 0x38, 0x6C, 0xC6, 0xC6, 0x00}, // 'X' (88)
    {0x66, 0x66, 0x66, 0x3C, 0x18, 0x18, 0x3C, 0x00}, // 'Y' (89)
    {0xFE, 0xC6, 0x8C, 0x18, 0x32, 0x66, 0xFE, 0x00}, // 'Z' (90)
    {0x3C, 0x30, 0x30, 0x30, 0x30, 0x30, 0x3C, 0x00}, // '[' (91)
    {0xC0, 0x60, 0x30, 0x18, 0x0C, 0x06, 0x02, 0x00}, // '\' (92)
    {0x3C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x3C, 0x00}, // ']' (93)
    {0x10, 0x38, 0x6C, 0xC6, 0x00, 0x00, 0x00, 0x00}, // '^' (94)
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF}, // '_' (95)
    {0x30, 0x18, 0x0C, 0x00, 0x00, 0x00, 0x00, 0x00}, // '`' (96)
    {0x00, 0x00, 0x78, 0x0C, 0x7C, 0xCC, 0x76, 0x00}, // 'a' (97)
    {0xE0, 0x60, 0x7C, 0x66, 0x66, 0x66, 0xDC, 0x00}, // 'b' (98)
    {0x00, 0x00, 0x7C, 0xC6, 0xC0, 0xC6, 0x7C, 0x00}, // 'c' (99)
    {0x1C, 0x0C, 0x7C, 0xCC, 0xCC, 0xCC, 0x76, 0x00}, // 'd' (100)
    {0x00, 0x00, 0x7C, 0xC6, 0xFE, 0xC0, 0x7C, 0x00}, // 'e' (101)
    {0x38, 0x6C, 0x60, 0xF8, 0x60, 0x60, 0xF0, 0x00}, // 'f' (102)
    {0x00, 0x00, 0x76, 0xCC, 0xCC, 0x7C, 0x0C, 0x78}, // 'g' (103)
    {0xE0, 0x60, 0x6C, 0x76, 0x66, 0x66, 0xE6, 0x00}, // 'h' (104)
    {0x18, 0x00, 0x38, 0x18, 0x18, 0x18, 0x3C, 0x00}, // 'i' (105)
    {0x0C, 0x00, 0x1C, 0x0C, 0x0C, 0xCC, 0xCC, 0x78}, // 'j' (106)
    {0xE0, 0x60, 0x66, 0x6C, 0x78, 0x6C, 0xE6, 0x00}, // 'k' (107)
    {0x38, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00}, // 'l' (108)
    {0x00, 0x00, 0xCC, 0xFE, 0xFE, 0xD6, 0xC6, 0x00}, // 'm' (109)
    {0x00, 0x00, 0xDC, 0x66, 0x66, 0x66, 0x66, 0x00}, // 'n' (110)
    {0x00, 0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0x7C, 0x00}, // 'o' (111)
    {0x00, 0x00, 0xDC, 0x66, 0x66, 0x7C, 0x60, 0xF0}, // 'p' (112)
    {0x00, 0x00, 0x76, 0xCC, 0xCC, 0x7C, 0x0C, 0x1E}, // 'q' (113)
    {0x00, 0x00, 0xDC, 0x76, 0x60, 0x60, 0xF0, 0x00}, // 'r' (114)
    {0x00, 0x00, 0x7E, 0xC0, 0x7C, 0x06, 0xFC, 0x00}, // 's' (115)
    {0x30, 0x30, 0xFC, 0x30, 0x30, 0x36, 0x1C, 0x00}, // 't' (116)
    {0x00, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0x76, 0x00}, // 'u' (117)
    {0x00, 0x00, 0xC6, 0xC6, 0xC6, 0x6C, 0x38, 0x00}, // 'v' (118)
    {0x00, 0x00, 0xC6, 0xD6, 0xFE, 0xFE, 0x6C, 0x00}, // 'w' (119)
    {0x00, 0x00, 0xC6, 0x6C, 0x38, 0x6C, 0xC6, 0x00}, // 'x' (120)
    {0x00, 0x00, 0xC6, 0xC6, 0xC6, 0x7E, 0x06, 0x7C}, // 'y' (121)
    {0x00, 0x00, 0xFE, 0x8C, 0x18, 0x32, 0xFE, 0x00}, // 'z' (122)
    {0x1C, 0x30, 0x30, 0xE0, 0x30, 0x30, 0x1C, 0x00}, // '{' (123)
    {0x18, 0x18, 0x18, 0x00, 0x18, 0x18, 0x18, 0x00}, // '|' (124)
    {0xE0, 0x30, 0x30, 0x1C, 0x30, 0x30, 0xE0, 0x00}, // '}' (125)
    {0x76, 0xDC, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, // '~' (126)
}};

void drawBitmapText(SDL_Renderer *renderer, std::string_view text, int x, int y,
                    SDL_Color color, int scale = 1) {
  SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
  int curX = x;
  for (char raw : text) {
    const unsigned char uch = static_cast<unsigned char>(raw);
    if (uch >= 32 && uch <= 126) {
      const auto &rows = kFont8x8[uch - 32];
      for (int row = 0; row < 8; ++row) {
        const uint8_t bits = rows[row];
        if (bits == 0) {
          continue;
        }
        for (int col = 0; col < 8; ++col) {
          if ((bits & (0x80 >> col)) != 0) {
            SDL_Rect px{curX + col * scale, y + row * scale, scale, scale};
            SDL_RenderFillRect(renderer, &px);
          }
        }
      }
    }
    curX += 8 * scale;
  }
}

void drawBevelBox(SDL_Renderer *renderer, const SDL_Rect &r, SDL_Color fill,
                  SDL_Color topLeft, SDL_Color bottomRight) {
  SDL_SetRenderDrawColor(renderer, fill.r, fill.g, fill.b, fill.a);
  SDL_RenderFillRect(renderer, &r);

  SDL_SetRenderDrawColor(renderer, topLeft.r, topLeft.g, topLeft.b, topLeft.a);
  SDL_RenderDrawLine(renderer, r.x, r.y, r.x + r.w - 1, r.y);
  SDL_RenderDrawLine(renderer, r.x, r.y, r.x, r.y + r.h - 1);

  SDL_SetRenderDrawColor(renderer, bottomRight.r, bottomRight.g, bottomRight.b,
                         bottomRight.a);
  SDL_RenderDrawLine(renderer, r.x, r.y + r.h - 1, r.x + r.w - 1,
                     r.y + r.h - 1);
  SDL_RenderDrawLine(renderer, r.x + r.w - 1, r.y, r.x + r.w - 1,
                     r.y + r.h - 1);
}

bool pointInRect(int x, int y, const SDL_Rect &r) {
  return x >= r.x && x < (r.x + r.w) && y >= r.y && y < (r.y + r.h);
}

std::string trimPathInput(std::string_view raw) {
  size_t start = 0;
  while (start < raw.size() &&
         std::isspace(static_cast<unsigned char>(raw[start]))) {
    ++start;
  }
  size_t end = raw.size();
  while (end > start &&
         std::isspace(static_cast<unsigned char>(raw[end - 1]))) {
    --end;
  }
  std::string out(raw.substr(start, end - start));
  if (out.size() >= 2 && ((out.front() == '"' && out.back() == '"') ||
                          (out.front() == '\'' && out.back() == '\''))) {
    out = out.substr(1, out.size() - 2);
  }
  return out;
}

std::string fitTextMiddle(std::string_view text, size_t maxChars) {
  if (text.size() <= maxChars || maxChars < 7) {
    return std::string(text);
  }
  const size_t head = (maxChars - 3) / 2;
  const size_t tail = maxChars - 3 - head;
  return std::string(text.substr(0, head)) + "..." +
         std::string(text.substr(text.size() - tail));
}

} // namespace

AssetSetupPromptResult promptForAssetsSetup(const std::string &defaultDestDir,
                                            const std::string &configPath,
                                            const std::string &initialPath,
                                            const std::string &initialError) {
  AssetSetupPromptResult result;

  constexpr int kWinW = 680;
  constexpr int kWinH = 360;

  SDL_Window *window = SDL_CreateWindow(
      "Viceroy - First-Run Assets Setup", SDL_WINDOWPOS_CENTERED,
      SDL_WINDOWPOS_CENTERED, kWinW, kWinH, SDL_WINDOW_SHOWN);
  if (!window) {
    return result;
  }

  SDL_Renderer *renderer = SDL_CreateRenderer(
      window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  if (!renderer) {
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
  }
  if (!renderer) {
    SDL_DestroyWindow(window);
    return result;
  }

  SDL_EventState(SDL_DROPFILE, SDL_ENABLE);
  SDL_StartTextInput();

  std::string pathText = initialPath;
  size_t cursorPos = pathText.size();
  bool copyToDefault = true;
  std::string statusText = initialError;
  bool statusIsError = !initialError.empty();

  const SDL_Rect inputRect{24, 128, 520, 28};
  const SDL_Rect browseRect{554, 128, 102, 28};
  const SDL_Rect checkboxRect{24, 174, 16, 16};
  const SDL_Rect checkboxHitRect{24, 170, 560, 24};
  const SDL_Rect continueRect{444, 306, 104, 30};
  const SDL_Rect quitRect{558, 306, 98, 30};

  constexpr SDL_Color kBgColor{46, 34, 24, 255};
  constexpr SDL_Color kPanelBorderHi{128, 98, 68, 255};
  constexpr SDL_Color kPanelBorderLo{24, 16, 10, 255};
  constexpr SDL_Color kFieldBg{22, 18, 14, 255};
  constexpr SDL_Color kButtonFill{86, 62, 40, 255};
  constexpr SDL_Color kButtonPrimaryFill{60, 98, 52, 255};
  constexpr SDL_Color kTextGold{240, 206, 112, 255};
  constexpr SDL_Color kTextLight{236, 228, 214, 255};
  constexpr SDL_Color kTextMuted{184, 172, 154, 255};
  constexpr SDL_Color kTextError{238, 108, 96, 255};
  constexpr SDL_Color kTextOk{138, 220, 128, 255};

  auto renderFrame = [&]() {
    SDL_SetRenderDrawColor(renderer, kBgColor.r, kBgColor.g, kBgColor.b, 255);
    SDL_RenderClear(renderer);

    drawBevelBox(renderer, SDL_Rect{8, 8, kWinW - 16, kWinH - 16}, kBgColor,
                 kPanelBorderHi, kPanelBorderLo);

    drawBitmapText(renderer, "VICEROY - COLONIZATION ASSETS SETUP", 24, 24,
                   kTextGold, 2);
    drawBitmapText(
        renderer,
        "Sid Meier's Colonization (1994) original DOS data files are required.",
        24, 54, kTextLight, 1);
    drawBitmapText(renderer,
                   "Enter, paste, browse, or drag-and-drop your Colonization "
                   "folder below:",
                   24, 70, kTextMuted, 1);
    drawBitmapText(renderer,
                   "(GOG / Steam parent folders with a COLONIZE subfolder are "
                   "also accepted.)",
                   24, 86, kTextMuted, 1);

    drawBitmapText(renderer, "Colonization Game Folder:", 24, 112, kTextLight,
                   1);
    drawBevelBox(renderer, inputRect, kFieldBg, kPanelBorderLo, kPanelBorderHi);

    // Render input text with horizontal viewport scrolling around cursor
    constexpr size_t kMaxVisibleChars = 62;
    size_t viewStart = 0;
    if (cursorPos > kMaxVisibleChars) {
      viewStart = cursorPos - kMaxVisibleChars;
    }
    std::string_view visibleText = std::string_view(pathText).substr(
        viewStart, std::min(kMaxVisibleChars, pathText.size() - viewStart));
    const int textX = inputRect.x + 8;
    const int textY = inputRect.y + 10;
    drawBitmapText(renderer, visibleText, textX, textY, kTextLight, 1);

    // Blinking caret
    if ((SDL_GetTicks() / 500) % 2 == 0) {
      const int caretX = textX + static_cast<int>(cursorPos - viewStart) * 8;
      SDL_SetRenderDrawColor(renderer, kTextGold.r, kTextGold.g, kTextGold.b,
                             255);
      SDL_RenderDrawLine(renderer, caretX, inputRect.y + 6, caretX,
                         inputRect.y + inputRect.h - 6);
    }

    // Browse button
    drawBevelBox(renderer, browseRect, kButtonFill, kPanelBorderHi,
                 kPanelBorderLo);
    drawBitmapText(renderer, "Browse...", browseRect.x + 15, browseRect.y + 10,
                   kTextLight, 1);

    // Copy checkbox + details
    drawBevelBox(renderer, checkboxRect, kFieldBg, kPanelBorderLo,
                 kPanelBorderHi);
    if (copyToDefault) {
      SDL_SetRenderDrawColor(renderer, kTextGold.r, kTextGold.g, kTextGold.b,
                             255);
      SDL_Rect inner{checkboxRect.x + 3, checkboxRect.y + 3, checkboxRect.w - 6,
                     checkboxRect.h - 6};
      SDL_RenderFillRect(renderer, &inner);
    }
    drawBitmapText(renderer,
                   "Copy required game files into Viceroy user folder", 48, 178,
                   kTextLight, 1);

    if (copyToDefault) {
      drawBitmapText(renderer,
                     "Destination: " + fitTextMiddle(defaultDestDir, 64), 48,
                     200, kTextMuted, 1);
      drawBitmapText(
          renderer,
          "Copies all required files for the game to run including save games.",
          48, 216, kTextMuted, 1);
    } else {
      drawBitmapText(
          renderer,
          "Use selected folder directly (saved as assets_path in viceroy.cfg):",
          48, 200, kTextMuted, 1);
      drawBitmapText(renderer, fitTextMiddle(configPath, 76), 48, 216,
                     kTextMuted, 1);
    }

    // Status / Error line(s)
    if (!statusText.empty()) {
      const SDL_Color col = statusIsError ? kTextError : kTextOk;
      constexpr size_t kStatusLineChars = 78;
      const std::string line1 =
          statusText.substr(0, std::min(kStatusLineChars, statusText.size()));
      drawBitmapText(renderer, line1, 24, 250, col, 1);
      if (statusText.size() > kStatusLineChars) {
        const std::string line2 = fitTextMiddle(
            statusText.substr(kStatusLineChars), kStatusLineChars);
        drawBitmapText(renderer, line2, 24, 266, col, 1);
      }
    }

    // Continue & Quit buttons
    drawBevelBox(renderer, continueRect, kButtonPrimaryFill, kPanelBorderHi,
                 kPanelBorderLo);
    drawBitmapText(renderer, "Continue", continueRect.x + 20,
                   continueRect.y + 11, kTextLight, 1);

    drawBevelBox(renderer, quitRect, kButtonFill, kPanelBorderHi,
                 kPanelBorderLo);
    drawBitmapText(renderer, "Quit", quitRect.x + 33, quitRect.y + 11,
                   kTextLight, 1);

    SDL_RenderPresent(renderer);
  };

  auto tryConfirm = [&]() -> bool {
    const std::string cleaned = trimPathInput(pathText);
    if (cleaned.empty()) {
      statusText =
          "Please enter or browse to your Colonization game directory.";
      statusIsError = true;
      return false;
    }

    const AssetValidationResult val = resolveSourceAssetsDirectory(cleaned);
    if (!val.valid) {
      std::string missing;
      for (size_t i = 0; i < val.missingRequiredFiles.size(); ++i) {
        if (i > 0)
          missing += ", ";
        missing += val.missingRequiredFiles[i];
      }
      statusText = "Missing required Colonization files: " + missing;
      statusIsError = true;
      return false;
    }

    if (copyToDefault) {
      statusText = "Copying game files into user folder...";
      statusIsError = false;
      renderFrame();

      const AssetCopyResult copyRes =
          copyRequiredAssets(val.resolvedDir, defaultDestDir);
      if (!copyRes.success) {
        statusText = copyRes.errorMessage;
        statusIsError = true;
        return false;
      }
      result.accepted = true;
      result.resolvedAssetsPath = defaultDestDir;
      result.copiedToDefaultDir = true;
      result.filesCopied = copyRes.filesCopied;
      return true;
    }

    result.accepted = true;
    result.resolvedAssetsPath = val.resolvedDir.string();
    result.copiedToDefaultDir = false;
    result.filesCopied = 0;
    return true;
  };

  bool running = true;
  while (running) {
    renderFrame();

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_QUIT) {
        running = false;
        break;
      }

      if (event.type == SDL_DROPFILE && event.drop.file != nullptr) {
        std::filesystem::path dropped(event.drop.file);
        SDL_free(event.drop.file);
        std::error_code ec;
        if (std::filesystem::is_regular_file(dropped, ec)) {
          dropped = dropped.parent_path();
        }
        pathText = dropped.string();
        cursorPos = pathText.size();
        statusText.clear();
        statusIsError = false;
        continue;
      }

      if (event.type == SDL_TEXTINPUT) {
        pathText.insert(cursorPos, event.text.text);
        cursorPos += std::strlen(event.text.text);
        statusText.clear();
        statusIsError = false;
        continue;
      }

      if (event.type == SDL_KEYDOWN) {
        const SDL_Keycode sym = event.key.keysym.sym;
        const SDL_Keymod mod = SDL_GetModState();
        const bool hasAccel = (mod & (KMOD_CTRL | KMOD_GUI)) != 0;

        if (sym == SDLK_ESCAPE) {
          running = false;
          break;
        }
        if (sym == SDLK_RETURN || sym == SDLK_KP_ENTER) {
          if (tryConfirm()) {
            running = false;
            break;
          }
          continue;
        }
        if (hasAccel && sym == SDLK_v) {
          if (char *clip = SDL_GetClipboardText()) {
            std::string pasted(clip);
            SDL_free(clip);
            pasted.erase(std::remove(pasted.begin(), pasted.end(), '\n'),
                         pasted.end());
            pasted.erase(std::remove(pasted.begin(), pasted.end(), '\r'),
                         pasted.end());
            pathText.insert(cursorPos, pasted);
            cursorPos += pasted.size();
            statusText.clear();
            statusIsError = false;
          }
          continue;
        }
        if (hasAccel && sym == SDLK_a) {
          pathText.clear();
          cursorPos = 0;
          continue;
        }
        if (sym == SDLK_BACKSPACE) {
          if (cursorPos > 0) {
            pathText.erase(cursorPos - 1, 1);
            --cursorPos;
          }
        } else if (sym == SDLK_DELETE) {
          if (cursorPos < pathText.size()) {
            pathText.erase(cursorPos, 1);
          }
        } else if (sym == SDLK_LEFT) {
          if (cursorPos > 0)
            --cursorPos;
        } else if (sym == SDLK_RIGHT) {
          if (cursorPos < pathText.size())
            ++cursorPos;
        } else if (sym == SDLK_HOME) {
          cursorPos = 0;
        } else if (sym == SDLK_END) {
          cursorPos = pathText.size();
        } else if (sym == SDLK_SPACE) {
          // Only toggle checkbox if path input isn't the active target? Keep
          // space literal in text input.
        }
        continue;
      }

      if (event.type == SDL_MOUSEBUTTONDOWN &&
          event.button.button == SDL_BUTTON_LEFT) {
        const int mx = event.button.x;
        const int my = event.button.y;

        if (pointInRect(mx, my, browseRect)) {
          if (const auto picked = browseForDirectory(
                  "Select Sid Meier's Colonization folder",
                  trimPathInput(pathText))) {
            pathText = *picked;
            cursorPos = pathText.size();
            statusText.clear();
            statusIsError = false;
          }
        } else if (pointInRect(mx, my, checkboxHitRect)) {
          copyToDefault = !copyToDefault;
        } else if (pointInRect(mx, my, continueRect)) {
          if (tryConfirm()) {
            running = false;
            break;
          }
        } else if (pointInRect(mx, my, quitRect)) {
          running = false;
          break;
        }
      }
    }

    SDL_Delay(16);
  }

  SDL_StopTextInput();
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  return result;
}

} // namespace Viceroy
