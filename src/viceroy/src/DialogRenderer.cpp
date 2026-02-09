#include "DialogRenderer.h"
#include "AssetManager.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cstring>

namespace Viceroy {

DialogRenderer::DialogRenderer(SDL_Renderer* renderer, int screenWidth, int screenHeight)
    : _renderer(renderer)
    , _screenWidth(screenWidth)
    , _screenHeight(screenHeight) {
    // Calculate initial scale factors
    _scaleX = static_cast<float>(screenWidth) / ORIGINAL_WIDTH;
    _scaleY = static_cast<float>(screenHeight) / ORIGINAL_HEIGHT;
}

DialogRenderer::~DialogRenderer() {
    clearCharCache();
}

void DialogRenderer::clearCharCache() {
    for (auto& [key, charTex] : _charCache) {
        if (charTex.texture) {
            SDL_DestroyTexture(charTex.texture);
        }
    }
    _charCache.clear();
}

void DialogRenderer::setFontManager(std::shared_ptr<FontManager> fontManager) {
    _fontManager = std::move(fontManager);
    // Clear cache since fonts may have changed
    clearCharCache();
}

void DialogRenderer::setAssetManager(AssetManager* assetManager) {
    _assetManager = assetManager;
}

void DialogRenderer::setScreenSize(int width, int height) {
    _screenWidth = width;
    _screenHeight = height;
    // Recalculate scale factors
    _scaleX = static_cast<float>(width) / ORIGINAL_WIDTH;
    _scaleY = static_cast<float>(height) / ORIGINAL_HEIGHT;
    // Clear character cache since font sizes may change
    clearCharCache();
}

void DialogRenderer::renderDialog(const Dialog& dialog) {
    if (!_fontManager || !_fontManager->isReady()) {
        return;  // No fonts loaded
    }
    
    // Choose font based on dialog settings
    // @smallfont uses FONTTINY.FF, otherwise use FONTINTR.FF (normal)
    const Colonize::Font* normalFont = _fontManager->getNormalFont();
    const Colonize::Font* tinyFont = _fontManager->getTinyFont();
    bool useSmallFont = dialog.useSmallFont() && tinyFont;
    const Colonize::Font& font = useSmallFont 
                                  ? *tinyFont 
                                  : (normalFont ? *normalFont : *tinyFont);
    
    // Get dialog dimensions in original resolution units
    // @width specifies the inner content width, so add padding for total box width
    int contentOrigWidth = dialog.getWidth().value_or(DEFAULT_WIDTH);
    int origWidth = contentOrigWidth + 2 * PADDING;
    
    // Calculate dialog height in original resolution units
    int origHeight = calculateDialogHeight(dialog, contentOrigWidth);
    
    // Scale to screen resolution
    int dialogWidth = scaleX(origWidth);
    int dialogHeight = scaleY(origHeight);
    
    // Calculate position (values from file are in original resolution)
    int dialogX, dialogY;
    
    if (dialog.getX().has_value()) {
        dialogX = scaleX(dialog.getX().value());
    } else {
        // Center horizontally
        dialogX = (_screenWidth - dialogWidth) / 2;
    }
    
    if (dialog.getY().has_value()) {
        dialogY = scaleY(dialog.getY().value());
    } else {
        // Center vertically
        dialogY = (_screenHeight - dialogHeight) / 2;
    }
    
    // Render dialog background
    renderDialogBox(dialogX, dialogY, dialogWidth, dialogHeight);
    
    // Render content (scale padding and spacing)
    int scaledTextPadding = scaleX(TEXT_PADDING);
    int scaledMenuPadding = scaleX(MENU_PADDING);
    int contentX = dialogX + scaledTextPadding;
    int contentY = dialogY + scaleY(TEXT_PADDING);
    int contentWidth = scaleX(contentOrigWidth);
    
    // Scale font height for rendering
    int scaledFontHeight = scaleY(font.getMaxHeight());
    int scaledLineSpacing = scaleY(LINE_SPACING);
    int scaledOptionSpacing = scaleY(OPTION_SPACING);
    
    // Render text lines (with placeholder substitution applied)
    for (const auto& line : dialog.getProcessedLines()) {
        if (line.underscore) {
            // Spacing line
            contentY += scaledFontHeight / 2;
            continue;
        }
        
        if (line.newParagraph) {
            contentY += scaledFontHeight;
        }
        
        renderFormattedLine(line, contentX, contentY, contentWidth, font);
        contentY += scaledFontHeight + scaledLineSpacing;
    }
    
    // Add spacing before options (4 pixels from last text line baseline)
    if (!dialog.getOptions().empty()) {
        // Subtract line spacing that was added after last line, then add text-to-menu gap
        contentY -= scaledLineSpacing;
        contentY += scaleY(TEXT_TO_MENU_SPACING);
    }
    
    // Render options (use menu padding - closer to border)
    const auto& options = dialog.getOptions();
    int menuX = dialogX + scaledMenuPadding;
    int menuWidth = scaleX(contentOrigWidth) + (scaledTextPadding - scaledMenuPadding) * 2;
    for (size_t i = 0; i < options.size(); ++i) {
        bool isSelected = (static_cast<int>(i) == dialog.getSelectedIndex());
        renderOption(options[i], menuX, contentY, menuWidth,
                     isSelected, dialog.isCheckbox(), font);
        contentY += scaledFontHeight + scaledOptionSpacing;
    }
}

void DialogRenderer::renderDialogBox(int x, int y, int width, int height) {
    // Try to use wood tile background if asset manager is available
    bool drewBackground = false;
    
    if (_assetManager) {
        const CachedSpriteSheet* woodTile = _assetManager->loadSpriteSheet("WOODTILE.SS");
        if (woodTile && woodTile->getSpriteCount() > 0) {
            SDL_Texture* tileTexture = woodTile->getSprite(0);
            if (tileTexture) {
                int tileW = woodTile->sprites[0].width;
                int tileH = woodTile->sprites[0].height;
                
                // Scale tile dimensions
                int scaledTileW = scaleX(tileW);
                int scaledTileH = scaleY(tileH);
                
                // Tile the texture across the dialog area
                for (int ty = y; ty < y + height; ty += scaledTileH) {
                    for (int tx = x; tx < x + width; tx += scaledTileW) {
                        SDL_Rect destRect = {
                            tx, ty,
                            std::min(scaledTileW, x + width - tx),
                            std::min(scaledTileH, y + height - ty)
                        };
                        // Source rect for clipping at edges
                        SDL_Rect srcRect = {
                            0, 0,
                            std::min(tileW, static_cast<int>((destRect.w * tileW) / scaledTileW)),
                            std::min(tileH, static_cast<int>((destRect.h * tileH) / scaledTileH))
                        };
                        SDL_RenderCopy(_renderer, tileTexture, &srcRect, &destRect);
                    }
                }
                drewBackground = true;
            }
        }
    }
    
    // Fall back to solid color if wood tile not available
    if (!drewBackground) {
        SDL_SetRenderDrawColor(_renderer, 
                               _colors.background.r, _colors.background.g,
                               _colors.background.b, _colors.background.a);
        SDL_Rect bgRect = {x, y, width, height};
        SDL_RenderFillRect(_renderer, &bgRect);
    }
    
    // Draw border
    renderBorder(x, y, width, height, BORDER_THICKNESS);
}

void DialogRenderer::renderBorder(int x, int y, int width, int height, int thickness) {
    // Create a 3D beveled wood border effect
    // From outside to inside (in native 320x200 pixels, scaled to screen):
    // 1. 1 black pixel (outermost)
    // 2. 1 brown pixel (84, 50, 42)
    // 3. Top and right: lighter brown (114, 75, 56)
    //    Left and bottom: darker brown (53, 33, 26)
    
    SDL_Color black = {0, 0, 0, 0xFF};
    SDL_Color brown = {84, 50, 42, 0xFF};
    SDL_Color lightBrown = {114, 75, 56, 0xFF};  // Top and right inner
    SDL_Color darkBrown = {53, 33, 26, 0xFF};    // Left and bottom inner
    
    // Scale pixel sizes from native resolution
    int p1 = std::max(1, scaleX(1));  // 1 native pixel scaled
    int p2 = std::max(1, scaleX(2));  // 2 native pixels scaled
    int p3 = std::max(1, scaleX(3));  // 3 native pixels scaled
    
    // Layer 1: Black outline (outermost, 1 native pixel)
    SDL_SetRenderDrawColor(_renderer, black.r, black.g, black.b, black.a);
    SDL_Rect topBlack = {x, y, width, p1};
    SDL_RenderFillRect(_renderer, &topBlack);
    SDL_Rect bottomBlack = {x, y + height - p1, width, p1};
    SDL_RenderFillRect(_renderer, &bottomBlack);
    SDL_Rect leftBlack = {x, y, p1, height};
    SDL_RenderFillRect(_renderer, &leftBlack);
    SDL_Rect rightBlack = {x + width - p1, y, p1, height};
    SDL_RenderFillRect(_renderer, &rightBlack);
    
    // Layer 2: Brown border (1 native pixel inward)
    SDL_SetRenderDrawColor(_renderer, brown.r, brown.g, brown.b, brown.a);
    SDL_Rect topBrown = {x + p1, y + p1, width - p2, p1};
    SDL_RenderFillRect(_renderer, &topBrown);
    SDL_Rect bottomBrown = {x + p1, y + height - p2, width - p2, p1};
    SDL_RenderFillRect(_renderer, &bottomBrown);
    SDL_Rect leftBrown = {x + p1, y + p1, p1, height - p2};
    SDL_RenderFillRect(_renderer, &leftBrown);
    SDL_Rect rightBrown = {x + width - p2, y + p1, p1, height - p2};
    SDL_RenderFillRect(_renderer, &rightBrown);
    
    // Layer 3: Inner bevel (1 native pixel inward from brown)
    // Top: light brown
    SDL_SetRenderDrawColor(_renderer, lightBrown.r, lightBrown.g, lightBrown.b, lightBrown.a);
    SDL_Rect topInner = {x + p2, y + p2, width - p2 - p2, p1};
    SDL_RenderFillRect(_renderer, &topInner);
    // Right: light brown
    SDL_Rect rightInner = {x + width - p3, y + p2, p1, height - p2 - p2};
    SDL_RenderFillRect(_renderer, &rightInner);
    
    // Left: dark brown (start 1 pixel below top-left corner to keep it light)
    SDL_SetRenderDrawColor(_renderer, darkBrown.r, darkBrown.g, darkBrown.b, darkBrown.a);
    SDL_Rect leftInner = {x + p2, y + p3, p1, height - p3 - p2};
    SDL_RenderFillRect(_renderer, &leftInner);
    // Bottom: dark brown
    SDL_Rect bottomInner = {x + p2, y + height - p3, width - p2 - p2, p1};
    SDL_RenderFillRect(_renderer, &bottomInner);
}

void DialogRenderer::renderFormattedLine(const Colonize::FormattedText& line, 
                                          int x, int y, int maxWidth,
                                          const Colonize::Font& font) {
    // Calculate total width for centering (in scaled units)
    int totalWidth = 0;
    for (const auto& span : line.spans) {
        totalWidth += scaleX(calculateTextWidth(span.text, font));
    }
    
    int startX = x;
    if (line.centered) {
        startX = x + (maxWidth - totalWidth) / 2;
    }
    
    int currentX = startX;
    
    for (const auto& span : line.spans) {
        SDL_Color color = span.emphasized ? _colors.emphasis : _colors.text;
        renderText(span.text, currentX, y, font, color);
        currentX += scaleX(calculateTextWidth(span.text, font));
    }
}

void DialogRenderer::renderText(const std::string& text, int x, int y,
                                 const Colonize::Font& font, SDL_Color color,
                                 TextAlign align) {
    if (text.empty() || !_fontManager || !_fontManager->getPalette()) return;
    
    // Calculate scaled text width for alignment
    int scaledTextWidth = 0;
    if (align != TextAlign::Left) {
        scaledTextWidth = scaleX(calculateTextWidth(text, font));
    }
    
    int startX = x;
    if (align == TextAlign::Center) {
        startX = x - scaledTextWidth / 2;
    } else if (align == TextAlign::Right) {
        startX = x - scaledTextWidth;
    }
    
    int currentX = startX;
    int fontHeight = font.getMaxHeight();
    int scaledFontHeight = scaleY(fontHeight);
    
    for (char c : text) {
        if (c == ' ') {
            int spaceWidth = font.getCharWidth(' ');
            if (spaceWidth == 0) spaceWidth = 4;  // Default space width
            currentX += scaleX(spaceWidth);
            continue;
        }
        
        const CharacterTexture* charTex = getCharTextureInfo(c, font, color);
        if (charTex && charTex->texture) {
            int charWidth = charTex->charWidth;
            int scaledCharWidth = scaleX(charWidth);
            int scaledTexWidth = scaleX(charTex->width);
            // Destination rect uses actual texture width to include shadow
            SDL_Rect dstRect = {currentX, y, scaledTexWidth, scaledFontHeight};
            // Source rect is full texture
            SDL_Rect srcRect = {0, 0, charTex->width, charTex->height};
            SDL_RenderCopy(_renderer, charTex->texture, &srcRect, &dstRect);
            // Advance by logical character width (not including shadow overlap)
            currentX += scaledCharWidth;
        }
    }
}

const CharacterTexture* DialogRenderer::getCharTextureInfo(char c, const Colonize::Font& font, SDL_Color color) {
    if (!_fontManager || !_fontManager->getPalette()) return nullptr;
    
    // Create cache key from char, font pointer, and color
    uint64_t key = static_cast<uint64_t>(c) 
                 | (static_cast<uint64_t>(reinterpret_cast<uintptr_t>(&font) & 0xFFFF) << 8)
                 | (static_cast<uint64_t>(color.r) << 24)
                 | (static_cast<uint64_t>(color.g) << 32)
                 | (static_cast<uint64_t>(color.b) << 40);
    
    auto it = _charCache.find(key);
    if (it != _charCache.end()) {
        return &it->second;
    }
    
    // Create new texture
    auto pixels = font.getCharacterPixels(c);
    if (pixels.empty()) {
        return nullptr;
    }
    
    int pixelWidth = font.getCharPixelWidth(c);
    int height = font.getMaxHeight();
    
    if (pixelWidth == 0 || height == 0) {
        return nullptr;
    }
    
    // Create RGBA surface - same size as pixel data
    SDL_Surface* surface = SDL_CreateRGBSurface(0, pixelWidth, height, 32,
        0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
    
    if (!surface) {
        return nullptr;
    }
    
    uint8_t* surfaceBytes = static_cast<uint8_t*>(surface->pixels);
    int pitch = surface->pitch;
    const auto& palette = _fontManager->getPalette();
    
    // Render using palette structure but with custom colors
    // Font palette typically has: transparent (0 or gray), foreground (bright), shadow (dark)
    // We map foreground → requested color, shadow → black
    for (int row = 0; row < height; ++row) {
        uint32_t* rowPtr = reinterpret_cast<uint32_t*>(surfaceBytes + row * pitch);
        for (int col = 0; col < pixelWidth; ++col) {
            size_t srcIdx = row * pixelWidth + col;
            if (srcIdx >= pixels.size()) break;
            
            uint8_t palIdx = pixels[srcIdx];
            const auto& palColor = palette->getColor(palIdx);
            
            // Index 0 is transparent, gray (206,206,206) is also transparent
            if (palIdx == 0 || (palColor.r == 206 && palColor.g == 206 && palColor.b == 206)) {
                rowPtr[col] = 0;  // Transparent
            } else {
                // Calculate luminance to determine if foreground or shadow
                int luminance = (palColor.r * 299 + palColor.g * 587 + palColor.b * 114) / 1000;
                
                if (luminance > 128) {
                    // Bright pixel = foreground, use requested color
                    rowPtr[col] = color.r | (color.g << 8) | (color.b << 16) | (0xFF << 24);
                } else {
                    // Dark pixel = shadow, use black
                    rowPtr[col] = 0x00 | (0x00 << 8) | (0x00 << 16) | (0xFF << 24);
                }
            }
        }
    }
    
    SDL_Texture* texture = SDL_CreateTextureFromSurface(_renderer, surface);
    SDL_FreeSurface(surface);
    
    if (texture) {
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        CharacterTexture charTex;
        charTex.texture = texture;
        charTex.width = pixelWidth;    // Actual texture width
        charTex.height = height;
        charTex.charWidth = font.getCharWidth(c);  // Logical width for spacing
        auto result = _charCache.emplace(key, charTex);
        return &result.first->second;
    }
    
    return nullptr;
}

SDL_Texture* DialogRenderer::getCharTexture(char c, const Colonize::Font& font, SDL_Color color) {
    const CharacterTexture* charTex = getCharTextureInfo(c, font, color);
    return charTex ? charTex->texture : nullptr;
}

void DialogRenderer::renderOption(const DialogOption& option, int x, int y, int width,
                                   bool selected, bool isCheckbox, const Colonize::Font& font) {
    // Scale dimensions
    int scaledFontHeight = scaleY(font.getMaxHeight());
    int scaledCheckboxSize = scaleY(CHECKBOX_SIZE);
    int scaledCheckboxMargin = scaleX(CHECKBOX_MARGIN);
    int scaledMenuMargin = scaleX(MENU_MARGIN);
    int scaledMenuTextIndent = scaleX(MENU_TEXT_INDENT);
    int scaledHighlightPad = scaleY(MENU_HIGHLIGHT_PAD);
    
    // Draw selection highlight (full width, 1 pixel padding above text)
    if (selected) {
        SDL_SetRenderDrawColor(_renderer,
                               _colors.selected.r, _colors.selected.g,
                               _colors.selected.b, _colors.selected.a);
        SDL_Rect highlightRect = {x, y - scaledHighlightPad, width, scaledFontHeight + scaledHighlightPad};
        SDL_RenderFillRect(_renderer, &highlightRect);
    }
    
    // Indent text within menu item
    int textX = x + scaledMenuTextIndent;
    
    // Draw checkbox if needed
    if (isCheckbox) {
        int checkboxY = y + (scaledFontHeight - scaledCheckboxSize) / 2;
        
        // Checkbox border
        SDL_SetRenderDrawColor(_renderer,
                               _colors.checkbox.r, _colors.checkbox.g,
                               _colors.checkbox.b, _colors.checkbox.a);
        SDL_Rect cbRect = {x, checkboxY, scaledCheckboxSize, scaledCheckboxSize};
        SDL_RenderDrawRect(_renderer, &cbRect);
        
        // Checkbox fill if checked
        if (option.checked) {
            SDL_SetRenderDrawColor(_renderer,
                                   _colors.checkboxFill.r, _colors.checkboxFill.g,
                                   _colors.checkboxFill.b, _colors.checkboxFill.a);
            int inset = scaleX(2);
            SDL_Rect fillRect = {x + inset, checkboxY + inset, 
                                 scaledCheckboxSize - 2 * inset, scaledCheckboxSize - 2 * inset};
            SDL_RenderFillRect(_renderer, &fillRect);
        }
        
        textX += scaledCheckboxSize + scaledCheckboxMargin;
    }
    
    // Draw option text (keep same color even when selected)
    SDL_Color textColor = _colors.text;
    
    // Handle hotkey highlighting
    std::string displayText = option.text;
    
    // For now, render the whole text in one color
    // TODO: Highlight the hotkey character differently
    renderText(displayText, textX, y, font, textColor);
}

int DialogRenderer::calculateTextWidth(const std::string& text, const Colonize::Font& font) {
    int width = 0;
    for (char c : text) {
        int charWidth = font.getCharWidth(c);
        if (charWidth == 0 && c == ' ') {
            charWidth = 4;  // Default space width
        }
        width += charWidth;
    }
    return width;
}

int DialogRenderer::calculateDialogHeight(const Dialog& dialog, int width) {
    if (!_fontManager || !_fontManager->isReady()) {
        // Estimate if no font loaded
        return 100;
    }
    
    const Colonize::Font* normalFont = _fontManager->getNormalFont();
    const Colonize::Font* smallFont = _fontManager->getSmallFont();
    const Colonize::Font& font = (dialog.useSmallFont() && smallFont) 
                                  ? *smallFont 
                                  : (normalFont ? *normalFont : *smallFont);
    
    int fontHeight = font.getMaxHeight();
    int height = TEXT_PADDING;  // Top padding for text section
    
    // Calculate height for text lines
    for (const auto& line : dialog.getLines()) {
        if (line.underscore) {
            height += fontHeight / 2;
        } else {
            if (line.newParagraph) {
                height += fontHeight;
            }
            height += fontHeight + LINE_SPACING;
        }
    }
    
    // Add spacing before options (replace line spacing with text-to-menu gap)
    if (!dialog.getOptions().empty()) {
        height -= LINE_SPACING;  // Remove last line spacing
        height += TEXT_TO_MENU_SPACING;  // Add text-to-menu gap
    }
    
    // Calculate height for options
    int numOptions = static_cast<int>(dialog.getOptions().size());
    if (numOptions > 0) {
        height += numOptions * (fontHeight + OPTION_SPACING);
        height -= OPTION_SPACING;  // Remove spacing after last option
    }
    
    // Bottom padding (menu uses smaller margin)
    height += MENU_PADDING;
    
    return height;
}

std::vector<std::string> DialogRenderer::wrapText(const std::string& text, int maxWidth,
                                                   const Colonize::Font& font) {
    std::vector<std::string> lines;
    std::istringstream words(text);
    std::string word;
    std::string currentLine;
    
    while (words >> word) {
        std::string testLine = currentLine.empty() ? word : currentLine + " " + word;
        int testWidth = calculateTextWidth(testLine, font);
        
        if (testWidth <= maxWidth) {
            currentLine = testLine;
        } else {
            if (!currentLine.empty()) {
                lines.push_back(currentLine);
            }
            currentLine = word;
        }
    }
    
    if (!currentLine.empty()) {
        lines.push_back(currentLine);
    }
    
    return lines;
}

} // namespace Viceroy
