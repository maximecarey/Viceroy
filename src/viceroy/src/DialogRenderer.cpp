#include "DialogRenderer.h"
#include "AssetManager.h"
#include "RenderedTextTexture.h"
#include <algorithm>
#include <cassert>

namespace Viceroy {

namespace {
constexpr int INPUT_FIELD_BORDER = 1;
constexpr int INPUT_FIELD_PADDING = 2;
constexpr int INPUT_FIELD_TOP_PADDING_EXTRA = 1;
constexpr int COMPACT_INPUT_LABEL_SPACING = 2;

bool sameColor(SDL_Color lhs, SDL_Color rhs) {
    return lhs.r == rhs.r && lhs.g == rhs.g && lhs.b == rhs.b && lhs.a == rhs.a;
}

SDL_Color colorFromPaletteIndex(const std::shared_ptr<Colonize::Palette>& palette, uint8_t index) {
    assert(palette && "DialogRenderer palette must be set before rendering");
    const auto c = palette->getColor(index);
    return SDL_Color{c.r, c.g, c.b, 255};
}
}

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

void DialogRenderer::setPalette(std::shared_ptr<Colonize::Palette> palette) {
    _palette = std::move(palette);
    updateColorsFromPalette();
}

void DialogRenderer::updateColorsFromPalette() {
    if (!_palette) return;
    _colors.background = colorFromPaletteIndex(_palette, PaletteIndex::Black);
    _colors.border = colorFromPaletteIndex(_palette, PaletteIndex::BrownBorder);
    _colors.borderHighlight = colorFromPaletteIndex(_palette, PaletteIndex::BrownHighlight);
    _colors.borderShadow = colorFromPaletteIndex(_palette, PaletteIndex::BrownSelection);
    _colors.text = colorFromPaletteIndex(_palette, PaletteIndex::TextGreen);
    _colors.textHighlight = colorFromPaletteIndex(_palette, PaletteIndex::BrownHighlight);
    _colors.emphasis = colorFromPaletteIndex(_palette, PaletteIndex::GoldEmphasis);
    _colors.emphasisHighlight = colorFromPaletteIndex(_palette, PaletteIndex::BrownHighlight);
    _colors.hotkey = colorFromPaletteIndex(_palette, PaletteIndex::GoldEmphasis);
    _colors.hotkeyHighlight = colorFromPaletteIndex(_palette, PaletteIndex::BrownHighlight);
    _colors.fontShadow = colorFromPaletteIndex(_palette, PaletteIndex::Black);
    _colors.selected = colorFromPaletteIndex(_palette, PaletteIndex::BrownSelection);
    _colors.selectedText = colorFromPaletteIndex(_palette, PaletteIndex::White);
    _colors.checkbox = _colors.emphasis;
    _colors.checkboxFill = _colors.emphasis;
    clearCharCache();
}

void DialogRenderer::setFontManager(std::shared_ptr<FontManager> fontManager) {
    _fontManager = std::move(fontManager);
    updateColorsFromPalette();
}

void DialogRenderer::setAssetManager(AssetManager* assetManager) {
    _assetManager = assetManager;
}

void DialogRenderer::setScreenSize(int width, int height) {
    if (width <= 0 || height <= 0) {
        return;
    }
    _screenWidth = width;
    _screenHeight = height;
    // Recalculate scale factors
    _scaleX = static_cast<float>(width) / ORIGINAL_WIDTH;
    _scaleY = static_cast<float>(height) / ORIGINAL_HEIGHT;
    // Clear character cache since font sizes may change
    clearCharCache();
}

void DialogRenderer::updateScreenDimensions() const {
    if (_renderer) {
        int w = _screenWidth;
        int h = _screenHeight;
        SDL_GetRendererOutputSize(_renderer, &w, &h);
        if (w > 0 && h > 0 && (w != _screenWidth || h != _screenHeight)) {
            const_cast<DialogRenderer*>(this)->setScreenSize(w, h);
        }
    }
}

DialogRenderer::DialogLayout DialogRenderer::calculateDialogLayout(const Dialog& dialog,
                                                                   const Colonize::Font& font) const {
    updateScreenDimensions();
    DialogLayout layout;

    layout.contentOrigWidth = dialog.getWidth().value_or(DEFAULT_WIDTH);
    int origWidth = layout.contentOrigWidth + 2 * PADDING;
    int origHeight = calculateDialogHeight(dialog, layout.contentOrigWidth);

    layout.dialogWidth = scaleX(origWidth);
    layout.dialogHeight = scaleY(origHeight);

    if (dialog.getX().has_value()) {
        layout.dialogX = scaleX(dialog.getX().value());
    } else {
        layout.dialogX = (_screenWidth - layout.dialogWidth) / 2;
    }

    if (dialog.getY().has_value()) {
        layout.dialogY = scaleY(dialog.getY().value());
    } else {
        layout.dialogY = (_screenHeight - layout.dialogHeight) / 2;
    }

    int scaledTextPadding = scaleX(TEXT_PADDING);
    int scaledMenuPadding = scaleX(MENU_PADDING);

    layout.contentX = layout.dialogX + scaledTextPadding;
    layout.contentY = layout.dialogY + scaleY(TEXT_PADDING);
    layout.contentWidth = scaleX(layout.contentOrigWidth);
    layout.menuX = layout.dialogX + scaledMenuPadding;
    layout.menuWidth = scaleX(layout.contentOrigWidth) + (scaledTextPadding - scaledMenuPadding) * 2;
    layout.scaledFontHeight = scaleY(font.getMaxHeight());
    layout.scaledLineSpacing = scaleY(LINE_SPACING);
    layout.scaledOptionSpacing = scaleY(OPTION_SPACING);

    return layout;
}

std::vector<DialogOption> DialogRenderer::getRenderableOptions(const Dialog& dialog) const {
    auto options = dialog.getOptions();
    for (auto& option : options) {
        if (!option.text.empty() && option.text.find_first_not_of('_') == std::string::npos) {
            option.isInputField = true;
            option.inputText = dialog.getInputText();
        }
    }
    return options;
}

std::vector<SDL_Rect> DialogRenderer::calculateOptionRects(const Dialog& dialog,
                                                           const Colonize::Font& font,
                                                           const DialogLayout& layout) const {
    std::vector<SDL_Rect> optionRects;
    optionRects.reserve(dialog.getOptions().size());

    int contentY = layout.contentY;
    const bool compactInputLabelLayout = dialog.isCompactInputLayout();

    for (const auto& line : dialog.getProcessedLines()) {
        if (line.underscore) {
            if (compactInputLabelLayout) {
                continue;
            }
            contentY += layout.scaledFontHeight / 2;
            continue;
        }

        if (line.newParagraph) {
            contentY += layout.scaledFontHeight;
        }

        contentY += layout.scaledFontHeight + layout.scaledLineSpacing;
    }

    if (!dialog.getOptions().empty()) {
        int textToMenuSpacing = compactInputLabelLayout ? COMPACT_INPUT_LABEL_SPACING
                                                        : TEXT_TO_MENU_SPACING;
        contentY -= layout.scaledLineSpacing;
        contentY += scaleY(textToMenuSpacing);
    }

    for (const auto& option : getRenderableOptions(dialog)) {
        int optionHeight = layout.scaledFontHeight;
        if (option.isInputField) {
            optionHeight += std::max(1, scaleY(INPUT_FIELD_PADDING + INPUT_FIELD_TOP_PADDING_EXTRA));
            optionHeight += std::max(1, scaleY(INPUT_FIELD_PADDING));
        }

        int top = option.isInputField ? contentY : (contentY - scaleY(MENU_HIGHLIGHT_PAD));
        int height = option.isInputField ? optionHeight : (layout.scaledFontHeight + scaleY(MENU_HIGHLIGHT_PAD));
        optionRects.push_back(SDL_Rect{layout.menuX, top, layout.menuWidth, height});
        contentY += optionHeight + layout.scaledOptionSpacing;
    }

    return optionRects;
}

void DialogRenderer::renderDialog(const Dialog& dialog, bool showFrame) {
    assert(_renderer != nullptr && "DialogRenderer::renderDialog called with null renderer");
    if (!_renderer) return;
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
    DialogLayout layout = calculateDialogLayout(dialog, font);
    
    // Render dialog background
    if(showFrame) {
        renderDialogBox(layout.dialogX, layout.dialogY, layout.dialogWidth, layout.dialogHeight);
    }

    int contentY = layout.contentY;
    
    const bool compactInputLabelLayout = dialog.isCompactInputLayout();

    // Render text lines (with placeholder substitution applied)
    for (const auto& line : dialog.getProcessedLines()) {
        if (line.underscore) {
            if (compactInputLabelLayout) {
                continue;
            }
            // Spacing line
            contentY += layout.scaledFontHeight / 2;
            continue;
        }
        
        if (line.newParagraph) {
            contentY += layout.scaledFontHeight;
        }
        
        renderFormattedLine(line, layout.contentX, contentY, layout.contentWidth, font);
        contentY += layout.scaledFontHeight + layout.scaledLineSpacing;
    }
    
    // Add spacing before options (4 pixels from last text line baseline)
    if (!dialog.getOptions().empty()) {
        int textToMenuSpacing = compactInputLabelLayout ? COMPACT_INPUT_LABEL_SPACING
                                                        : TEXT_TO_MENU_SPACING;
        // Subtract line spacing that was added after last line, then add text-to-menu gap
        contentY -= layout.scaledLineSpacing;
        contentY += scaleY(textToMenuSpacing);
    }
    
    // Render options (use menu padding - closer to border)
    auto options = getRenderableOptions(dialog);
    for (size_t i = 0; i < options.size(); ++i) {
        bool isSelected = (static_cast<int>(i) == dialog.getSelectedIndex());
        renderOption(options[i], layout.menuX, contentY, layout.menuWidth,
                     isSelected, dialog.isCheckbox(), font);
        int optionHeight = layout.scaledFontHeight;
        if (options[i].isInputField) {
            optionHeight += std::max(1, scaleY(INPUT_FIELD_PADDING + INPUT_FIELD_TOP_PADDING_EXTRA));
            optionHeight += std::max(1, scaleY(INPUT_FIELD_PADDING));
        }
        contentY += optionHeight + layout.scaledOptionSpacing;
    }
}

std::optional<int> DialogRenderer::getOptionIndexAtPoint(const Dialog& dialog,
                                                         int screenX,
                                                         int screenY) const {
    if (!_fontManager || !_fontManager->isReady()) {
        return std::nullopt;
    }

    const Colonize::Font* normalFont = _fontManager->getNormalFont();
    const Colonize::Font* tinyFont = _fontManager->getTinyFont();
    if (!normalFont && !tinyFont) {
        return std::nullopt;
    }

    bool useSmallFont = dialog.useSmallFont() && tinyFont;
    const Colonize::Font& font = useSmallFont
                                  ? *tinyFont
                                  : (normalFont ? *normalFont : *tinyFont);
    DialogLayout layout = calculateDialogLayout(dialog, font);
    auto optionRects = calculateOptionRects(dialog, font, layout);

    for (size_t index = 0; index < optionRects.size(); ++index) {
        SDL_Point point{screenX, screenY};
        if (SDL_PointInRect(&point, &optionRects[index])) {
            return static_cast<int>(index);
        }
    }

    return std::nullopt;
}

bool DialogRenderer::isPointInDialog(const Dialog& dialog, int screenX, int screenY) const {
    if (!_fontManager || !_fontManager->isReady()) {
        return false;
    }

    const Colonize::Font* normalFont = _fontManager->getNormalFont();
    const Colonize::Font* tinyFont = _fontManager->getTinyFont();
    if (!normalFont && !tinyFont) {
        return false;
    }

    bool useSmallFont = dialog.useSmallFont() && tinyFont;
    const Colonize::Font& font = useSmallFont
                                  ? *tinyFont
                                  : (normalFont ? *normalFont : *tinyFont);
    DialogLayout layout = calculateDialogLayout(dialog, font);
    SDL_Point point{screenX, screenY};
    SDL_Rect dialogRect{layout.dialogX, layout.dialogY, layout.dialogWidth, layout.dialogHeight};
    return SDL_PointInRect(&point, &dialogRect);
}

void DialogRenderer::renderDialogBox(int x, int y, int width, int height) {
    assert(_renderer != nullptr && "DialogRenderer::renderDialogBox called with null renderer");
    if (!_renderer) return;
    // Try to use wood tile background if asset manager is available
    bool drewBackground = false;
    
    if (_assetManager) {
        auto woodTile = _assetManager->loadSpriteSheet("WOODTILE.SS");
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
    
    const SDL_Color black = colorFromPaletteIndex(_palette, 0);
    const SDL_Color brown = _colors.border;
    const SDL_Color lightBrown = _colors.borderHighlight;
    const SDL_Color darkBrown = _colors.borderShadow;
    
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
        renderText(span.text, currentX, y, font, color, TextAlign::Left, &_colors.hotkey);
        currentX += scaleX(calculateTextWidth(span.text, font));
    }
}

void DialogRenderer::renderText(const std::string& text, int x, int y,
                                 const Colonize::Font& font, SDL_Color color,
                                 TextAlign align, const SDL_Color* hotkeyColor) {
    if (text.empty()) return;
    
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
    bool highlightNext = false;
    
    for (size_t index = 0; index < text.size(); ++index) {
        char c = text[index];

        if (c == '~' && index + 1 < text.size()) {
            highlightNext = true;
            continue;
        }

        if (c == ' ') {
            int spaceWidth = font.getCharWidth(' ');
            if (spaceWidth == 0) spaceWidth = 4;  // Default space width
            currentX += scaleX(spaceWidth);
            highlightNext = false;
            continue;
        }
        
        const SDL_Color drawColor = (highlightNext && hotkeyColor) ? *hotkeyColor : color;
        const SDL_Color* overrideHighlight = (highlightNext && hotkeyColor) ? &_colors.hotkeyHighlight : nullptr;
        const CharacterTexture* charTex = getCharTextureInfo(c, font, drawColor, overrideHighlight);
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

        highlightNext = false;
    }
}

SDL_Color DialogRenderer::getFontHighlightColor(SDL_Color color) const {
    if (sameColor(color, _colors.hotkey)) {
        return _colors.hotkeyHighlight;
    }
    if (sameColor(color, _colors.emphasis)) {
        return _colors.emphasisHighlight;
    }
    return _colors.textHighlight;
}

SDL_Color DialogRenderer::getFontShadowColor(SDL_Color color) const {
    return _colors.fontShadow;
}

const CharacterTexture* DialogRenderer::getCharTextureInfo(char c, const Colonize::Font& font, SDL_Color color,
                                                           const SDL_Color* overrideHighlight) {
    if (!_fontManager) return nullptr;
    
    // Create cache key from char, font pointer, and color
    SDL_Color highlightColor = overrideHighlight ? *overrideHighlight : getFontHighlightColor(color);
    SDL_Color shadowColor = getFontShadowColor(color);

    auto hashCombine = [](uint64_t seed, uint64_t value) {
        return seed ^ (value + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2));
    };

    uint64_t key = hashCombine(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(&font)),
                               static_cast<uint64_t>(static_cast<unsigned char>(c)));
    key = hashCombine(key, static_cast<uint64_t>(color.r) << 24 | static_cast<uint64_t>(color.g) << 16 |
                           static_cast<uint64_t>(color.b) << 8 | static_cast<uint64_t>(color.a));
    key = hashCombine(key, static_cast<uint64_t>(highlightColor.r) << 24 |
                           static_cast<uint64_t>(highlightColor.g) << 16 |
                           static_cast<uint64_t>(highlightColor.b) << 8 |
                           static_cast<uint64_t>(highlightColor.a));
    key = hashCombine(key, static_cast<uint64_t>(shadowColor.r) << 24 |
                           static_cast<uint64_t>(shadowColor.g) << 16 |
                           static_cast<uint64_t>(shadowColor.b) << 8 |
                           static_cast<uint64_t>(shadowColor.a));
    
    auto it = _charCache.find(key);
    if (it != _charCache.end()) {
        return &it->second;
    }
    
    Colonize::TextRenderOptions renderOptions;
    renderOptions.textColor = SDLUtil::toRGBA(color);
    renderOptions.highlightColor = SDLUtil::toRGBA(highlightColor);
    renderOptions.shadowColor = SDLUtil::toRGBA(shadowColor);

    Colonize::RenderedText renderedText = font.renderText(std::string(1, c), renderOptions);
    if (renderedText.width <= 0 || renderedText.height <= 0 || renderedText.pixels.empty()) {
        return nullptr;
    }
    SDL_Texture* texture = SDLUtil::createTextureFromRenderedText(_renderer, renderedText);
    
    if (texture) {
        CharacterTexture charTex;
        charTex.texture = texture;
        charTex.width = renderedText.width;
        charTex.height = renderedText.height;
        charTex.charWidth = font.getCharWidth(c);  // Logical width for spacing
        auto result = _charCache.emplace(key, charTex);
        return &result.first->second;
    }
    
    return nullptr;
}

void DialogRenderer::renderOption(const DialogOption& option, int x, int y, int width,
                                   bool selected, bool isCheckbox, const Colonize::Font& font) {
    // Scale dimensions
    int scaledFontHeight = scaleY(font.getMaxHeight());
    int scaledCheckboxWidth = scaleX(CHECKBOX_SIZE);
    int scaledCheckboxHeight = scaleY(CHECKBOX_SIZE);
    int scaledCheckboxIndent = scaleX(CHECKBOX_INDENT);
    int scaledCheckboxMargin = scaleX(CHECKBOX_MARGIN);
    int scaledMenuMargin = scaleX(MENU_MARGIN);
    int scaledMenuTextIndent = scaleX(MENU_TEXT_INDENT);
    int scaledHighlightPad = scaleY(MENU_HIGHLIGHT_PAD);
    
    // Handle input field options (text is all underscores)
    if (option.isInputField) {
        int borderThickness = std::max(1, scaleY(INPUT_FIELD_BORDER));
        int innerPadX = std::max(1, scaleX(INPUT_FIELD_PADDING));
        int innerPadTop = std::max(1, scaleY(INPUT_FIELD_PADDING + INPUT_FIELD_TOP_PADDING_EXTRA));
        int innerPadBottom = std::max(1, scaleY(INPUT_FIELD_PADDING));
        int inputTextWidth = scaleX(calculateTextWidth(option.text, font));
        int inputFieldWidth = inputTextWidth + 2 * innerPadX;
        int inputFieldHeight = scaledFontHeight + innerPadTop + innerPadBottom;
        int textX = x + (width - inputFieldWidth) / 2 + innerPadX;
        int textY = y + innerPadTop;
        int boxX = textX - innerPadX;
        int boxY = textY - innerPadTop;
        
        // Draw 1px green border rectangle
        SDL_SetRenderDrawColor(_renderer,
                               _colors.text.r, _colors.text.g,
                               _colors.text.b, _colors.text.a);
        // Top
        SDL_Rect topBorder = {boxX, boxY, inputFieldWidth, borderThickness};
        SDL_RenderFillRect(_renderer, &topBorder);
        // Bottom
        SDL_Rect bottomBorder = {boxX, boxY + inputFieldHeight - borderThickness, inputFieldWidth, borderThickness};
        SDL_RenderFillRect(_renderer, &bottomBorder);
        // Left
        SDL_Rect leftBorder = {boxX, boxY, borderThickness, inputFieldHeight};
        SDL_RenderFillRect(_renderer, &leftBorder);
        // Right
        SDL_Rect rightBorder = {boxX + inputFieldWidth - borderThickness, boxY, borderThickness, inputFieldHeight};
        SDL_RenderFillRect(_renderer, &rightBorder);
        
        // Render input text inside the box
        if (!option.inputText.empty()) {
            renderText(option.inputText, textX, textY, font, _colors.text);
        }
        
        // Draw cursor when selected
        if (selected) {
            int cursorX = textX + scaleX(calculateTextWidth(option.inputText, font));
            renderText("_", cursorX, textY, font, _colors.text);
        }
        
        return;
    }
    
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
        int checkboxX = x + scaledCheckboxIndent;
        int checkboxY = y + (scaledFontHeight - scaledCheckboxHeight) / 2;
        
        // Original DOS Colonization checkbox (7x7 footprint: 6x6 circle + 1px drop shadow/bevel)
        // 0 = Transparent, 1 = Gold, 2 = Black (groove/shadow), 3 = Brown Highlight (bottom bevel)
        static constexpr uint8_t kUncheckedPattern[7][7] = {
            {0, 1, 1, 1, 1, 2, 0},
            {1, 1, 2, 2, 1, 1, 2},
            {1, 2, 2, 2, 2, 1, 2},
            {1, 2, 2, 2, 2, 1, 2},
            {1, 1, 2, 2, 1, 1, 2},
            {3, 1, 1, 1, 1, 2, 0},
            {0, 3, 3, 3, 3, 0, 0}
        };

        static constexpr uint8_t kCheckedPattern[7][7] = {
            {0, 1, 1, 1, 1, 2, 0},
            {1, 1, 2, 2, 1, 1, 2},
            {1, 2, 1, 1, 2, 1, 2},
            {1, 2, 1, 1, 2, 1, 2},
            {1, 1, 2, 2, 1, 1, 2},
            {3, 1, 1, 1, 1, 2, 0},
            {0, 3, 3, 3, 3, 0, 0}
        };

        const auto& pattern = option.checked ? kCheckedPattern : kUncheckedPattern;
        const SDL_Color goldColor = _colors.checkbox;
        const SDL_Color blackColor = _colors.fontShadow;
        const SDL_Color highlightColor = _colors.textHighlight;

        for (int row = 0; row < 7; ++row) {
            int py0 = checkboxY + scaleY(row);
            int py1 = checkboxY + scaleY(row + 1);
            int rowHeight = py1 - py0;

            int col = 0;
            while (col < 7) {
                uint8_t type = pattern[row][col];
                if (type == 0) {
                    ++col;
                    continue;
                }
                int startCol = col;
                while (col < 7 && pattern[row][col] == type) {
                    ++col;
                }
                int px0 = checkboxX + scaleX(startCol);
                int px1 = checkboxX + scaleX(col);
                SDL_Rect spanRect = {px0, py0, px1 - px0, rowHeight};

                if (type == 1) {
                    SDL_SetRenderDrawColor(_renderer, goldColor.r, goldColor.g, goldColor.b, goldColor.a);
                } else if (type == 2) {
                    SDL_SetRenderDrawColor(_renderer, blackColor.r, blackColor.g, blackColor.b, blackColor.a);
                } else if (type == 3) {
                    SDL_SetRenderDrawColor(_renderer, highlightColor.r, highlightColor.g, highlightColor.b, highlightColor.a);
                }
                SDL_RenderFillRect(_renderer, &spanRect);
            }
        }
        
        textX = checkboxX + scaledCheckboxWidth + scaledCheckboxMargin;
    }
    
    // Draw option text (keep same color even when selected)
    SDL_Color textColor = _colors.text;
    
    // Handle hotkey highlighting
    std::string displayText = option.text;
    
    // For now, render the whole text in one color
    // TODO: Highlight the hotkey character differently
    renderText(displayText, textX, y, font, textColor, TextAlign::Left, &_colors.hotkey);
}

int DialogRenderer::calculateTextWidth(const std::string& text, const Colonize::Font& font) {
    int width = 0;
    for (size_t index = 0; index < text.size(); ++index) {
        char c = text[index];
        if (c == '~' && index + 1 < text.size()) {
            continue;
        }
        int charWidth = font.getCharWidth(c);
        if (charWidth == 0 && c == ' ') {
            charWidth = 4;  // Default space width
        }
        width += charWidth;
    }
    return width;
}

int DialogRenderer::calculateDialogHeight(const Dialog& dialog, int width) const {
    if (!_fontManager || !_fontManager->isReady()) {
        // Estimate if no font loaded
        return 100;
    }
    
    const Colonize::Font* normalFont = _fontManager->getNormalFont();
    const Colonize::Font* tinyFont = _fontManager->getTinyFont();
    const Colonize::Font& font = (dialog.useSmallFont() && tinyFont) 
                                  ? *tinyFont 
                                  : (normalFont ? *normalFont : *tinyFont);
    
    int fontHeight = font.getMaxHeight();
    int height = TEXT_PADDING;  // Top padding for text section
    
    const bool compactInputLabelLayout = (dialog.getName() == "LEADERNAME");

    // Calculate height for text lines
    for (const auto& line : dialog.getLines()) {
        if (line.underscore) {
            if (compactInputLabelLayout) {
                continue;
            }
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
        int textToMenuSpacing = compactInputLabelLayout ? COMPACT_INPUT_LABEL_SPACING
                                                        : TEXT_TO_MENU_SPACING;
        height -= LINE_SPACING;  // Remove last line spacing
        height += textToMenuSpacing;  // Add text-to-menu gap
    }
    
    // Calculate height for options
    int numOptions = static_cast<int>(dialog.getOptions().size());
    if (numOptions > 0) {
        for (const auto& option : dialog.getOptions()) {
            bool isInputField = !option.text.empty() &&
                                option.text.find_first_not_of('_') == std::string::npos;
            int optionHeight = fontHeight;
            if (isInputField) {
                optionHeight += (INPUT_FIELD_PADDING + INPUT_FIELD_TOP_PADDING_EXTRA) + INPUT_FIELD_PADDING;
            }
            height += optionHeight + OPTION_SPACING;
        }
        height -= OPTION_SPACING;  // Remove spacing after last option
    }
    
    // Bottom padding (menu uses smaller margin)
    height += MENU_PADDING;
    
    return height;
}

} // namespace Viceroy
