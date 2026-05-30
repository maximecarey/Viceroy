#include "Screen.h"
#include "AssetManager.h"
#include "RenderedTextTexture.h"
#include "colonize/GameData.h"
#include "colonize/Font.h"
#include <cassert>

namespace Viceroy {

// ============================================================================
// Screen implementation
// ============================================================================

void Screen::setBackgroundPicture(const std::string& filename) {
    _backgroundType = BackgroundType::Picture;
    _backgroundFilename = filename;
    _backgroundTexture = nullptr;
    _backgroundSpriteSheet = nullptr;
    
    // Pre-load the texture if asset manager is available
    if (_assetManager && !filename.empty()) {
        _backgroundTexture = _assetManager->loadPicture(filename);
    }
}

void Screen::setBackgroundTiledSprite(const std::string& filename, size_t spriteIndex) {
    _backgroundType = BackgroundType::TiledSprite;
    _backgroundFilename = filename;
    _backgroundSpriteIndex = spriteIndex;
    _backgroundTexture = nullptr;
    _backgroundSpriteSheet = nullptr;
    
    // Pre-load the sprite sheet if asset manager is available
    if (_assetManager && !filename.empty()) {
        _backgroundSpriteSheet = _assetManager->loadSpriteSheet(filename);
    }
}

void Screen::clearBackground() {
    _backgroundType = BackgroundType::None;
    _backgroundFilename.clear();
    _backgroundTexture = nullptr;
    _backgroundSpriteSheet = nullptr;
}

void Screen::renderBackground(SDL_Renderer* renderer) {
    // Always clear to black first
    assert(_palette && "Global palette must be set before rendering screens");
    const auto c = _palette->getColor(0);
    const SDL_Color black = SDL_Color{c.r, c.g, c.b, 255};
    SDL_SetRenderDrawColor(renderer, black.r, black.g, black.b, black.a);
    SDL_RenderClear(renderer);
    
    switch (_backgroundType) {
        case BackgroundType::Picture:
            // Lazy-load if not yet loaded
            if (!_backgroundTexture && _assetManager && !_backgroundFilename.empty()) {
                _backgroundTexture = _assetManager->loadPicture(_backgroundFilename);
            }
            if (_backgroundTexture && _backgroundTexture->texture) {
                SDL_RenderCopy(renderer, _backgroundTexture->texture, nullptr, nullptr);
            }
            break;
            
        case BackgroundType::TiledSprite:
            // Lazy-load if not yet loaded
            if (!_backgroundSpriteSheet && _assetManager && !_backgroundFilename.empty()) {
                _backgroundSpriteSheet = _assetManager->loadSpriteSheet(_backgroundFilename);
            }
            if (_backgroundSpriteSheet) {
                SDL_Texture* tile = _backgroundSpriteSheet->getSprite(_backgroundSpriteIndex);
                if (tile) {
                    int tileW, tileH;
                    SDL_QueryTexture(tile, nullptr, nullptr, &tileW, &tileH);
                    
                    int screenW, screenH;
                    SDL_GetRendererOutputSize(renderer, &screenW, &screenH);
                    float scaleX = static_cast<float>(screenW) / 320.0f;
                    float scaleY = static_cast<float>(screenH) / 200.0f;
                    int scaledTileW = std::max(1, static_cast<int>(tileW * scaleX));
                    int scaledTileH = std::max(1, static_cast<int>(tileH * scaleY));
                    
                    // Tile the sprite across the screen
                    SDL_Rect dst;
                    SDL_Rect src;
                    for (int y = 0; y < screenH; y += scaledTileH) {
                        for (int x = 0; x < screenW; x += scaledTileW) {
                            dst.x = x;
                            dst.y = y;
                            dst.w = std::min(scaledTileW, screenW - x);
                            dst.h = std::min(scaledTileH, screenH - y);
                            src.x = 0;
                            src.y = 0;
                            src.w = std::max(1, static_cast<int>(tileW * (static_cast<float>(dst.w) / scaledTileW)));
                            src.h = std::max(1, static_cast<int>(tileH * (static_cast<float>(dst.h) / scaledTileH)));
                            SDL_RenderCopy(renderer, tile, &src, &dst);
                        }
                    }
                }
            }
            break;
            
        case BackgroundType::None:
        default:
            // Already cleared to black
            break;
    }
}

void Screen::render(SDL_Renderer* renderer) {
    renderBackground(renderer);
}

void Screen::pushScreen(std::unique_ptr<Screen> screen) {
    if (_screenManager) {
        _screenManager->pushScreen(std::move(screen));
    }
}

const Colonize::TextFile* Screen::getMenuText() const {
    if (!_gameData) {
        return nullptr;
    }

    return &_gameData->getMenu();
}

// ============================================================================
// Text Rendering Utilities
// ============================================================================

int Screen::drawText(SDL_Renderer* renderer, const std::string& text, int x, int y,
                     SDL_Color color, FontType fontType, TextAlign align) {
    if (!_fontManager || !_fontManager->isReady() || text.empty()) {
        return 0;
    }
    
    const Colonize::Font* font = _fontManager->getFont(fontType);
    if (!font) font = _fontManager->getNormalFont();
    if (!font) return 0;
    
    // Get screen size for scaling
    int screenW, screenH;
    SDL_GetRendererOutputSize(renderer, &screenW, &screenH);
    float scaleX = static_cast<float>(screenW) / 320.0f;
    float scaleY = static_cast<float>(screenH) / 200.0f;
    
    // Check cache for a pre-rendered texture
    const CachedTextEntry* cached = nullptr;
    if (_textCache) {
        cached = _textCache->find(text, color, fontType, scaleX, scaleY);
    }
    
    if (cached && cached->texture) {
        // Cache hit - just blit the pre-rendered texture
        int startX = x;
        if (align == TextAlign::Center) {
            startX = x - cached->width / 2;
        } else if (align == TextAlign::Right) {
            startX = x - cached->width;
        }
        
        SDL_Rect dstRect = {startX, y, cached->width, cached->height};
        SDL_RenderCopy(renderer, cached->texture, nullptr, &dstRect);
        return cached->height;
    }
    
    Colonize::TextRenderOptions renderOptions;
    renderOptions.textColor = SDLUtil::toRGBA(color);
    SDL_Color highlightColor = {113, 79, 56, 255};
    assert(_palette && "Global palette must be set before rendering text");
    const auto shadow = _palette->getColor(0);
    const SDL_Color shadowColor = SDL_Color{shadow.r, shadow.g, shadow.b, 255};
    renderOptions.highlightColor = SDLUtil::toRGBA(highlightColor);
    renderOptions.shadowColor = SDLUtil::toRGBA(shadowColor);

    Colonize::RenderedText renderedText = font->renderText(text, renderOptions);
    int scaledTextWidth = static_cast<int>(renderedText.width * scaleX);
    int scaledTextHeight = static_cast<int>(renderedText.height * scaleY);

    if (scaledTextWidth <= 0 || scaledTextHeight <= 0) {
        return 0;
    }

    SDL_Texture* texture = SDLUtil::createTextureFromRenderedText(renderer, renderedText);
    
    if (!texture) {
        return 0;
    }
    
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    
    // Calculate position with alignment
    int startX = x;
    if (align == TextAlign::Center) {
        startX = x - scaledTextWidth / 2;
    } else if (align == TextAlign::Right) {
        startX = x - scaledTextWidth;
    }
    
    SDL_Rect dstRect = {startX, y, scaledTextWidth, scaledTextHeight};
    SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
    
    // Store in cache (cache takes ownership of a new texture copy;
    // we rendered once and will reuse on subsequent frames)
    if (_textCache) {
        CachedTextEntry entry;
        entry.texture = texture;  // Transfer ownership to cache
        entry.width = scaledTextWidth;
        entry.height = scaledTextHeight;
        _textCache->store(text, color, fontType, scaleX, scaleY, std::move(entry));
    } else {
        SDL_DestroyTexture(texture);
    }
    
    return scaledTextHeight;
}

int Screen::drawOption(SDL_Renderer* renderer, const std::string& text, int x, int y, int width,
                       bool selected, SDL_Color textColor, SDL_Color highlightColor, FontType fontType) {
    int lineHeight = getLineHeight(fontType);
    
    if (selected) {
        SDL_SetRenderDrawColor(renderer, highlightColor.r, highlightColor.g, 
                               highlightColor.b, highlightColor.a);
        SDL_Rect highlightRect = {x, y, width, lineHeight};
        SDL_RenderFillRect(renderer, &highlightRect);
    }
    
    // Small indent for text
    int screenW, screenH;
    SDL_GetRendererOutputSize(renderer, &screenW, &screenH);
    int indent = static_cast<int>(5 * (static_cast<float>(screenW) / 320.0f));
    
    drawText(renderer, text, x + indent, y, textColor, fontType, TextAlign::Left);
    
    return lineHeight;
}

int Screen::measureText(const std::string& text, FontType fontType) {
    if (!_fontManager || !_fontManager->isReady()) return 0;
    
    const Colonize::Font* font = _fontManager->getFont(fontType);
    if (!font) font = _fontManager->getNormalFont();
    if (!font) return 0;
    
    return font->measureTextWidth(text, 4);
}

int Screen::getLineHeight(FontType fontType) {
    if (!_fontManager || !_fontManager->isReady()) return 16;  // Default fallback
    
    const Colonize::Font* font = _fontManager->getFont(fontType);
    if (!font) font = _fontManager->getNormalFont();
    if (!font) return 16;
    
    // Note: Returns unscaled height. Caller should scale if needed.
    return font->getMaxHeight();
}

void Screen::getScreenSize(SDL_Renderer* renderer, int& outWidth, int& outHeight) {
    SDL_GetRendererOutputSize(renderer, &outWidth, &outHeight);
}

void Screen::getScaleFactors(SDL_Renderer* renderer, float& outScaleX, float& outScaleY) {
    int screenW, screenH;
    SDL_GetRendererOutputSize(renderer, &screenW, &screenH);
    outScaleX = static_cast<float>(screenW) / 320.0f;
    outScaleY = static_cast<float>(screenH) / 200.0f;
}

// ============================================================================
// ScreenManager implementation
// ============================================================================

void ScreenManager::pushScreen(std::unique_ptr<Screen> screen) {
    // Pause current screen if any
    if (!_screens.empty()) {
        _screens.top()->onPause();
    }
    
    // Configure and activate new screen
    configureScreen(screen.get());
    screen->onEnter();
    _screens.push(std::move(screen));
}

bool ScreenManager::popScreen() {
    if (_screens.empty()) {
        return false;
    }
    
    // Exit current screen
    _screens.top()->onExit();
    _screens.pop();
    
    // Resume previous screen if any
    if (!_screens.empty()) {
        _screens.top()->onResume();
    }
    
    return true;
}

void ScreenManager::replaceScreen(std::unique_ptr<Screen> screen) {
    if (!_screens.empty()) {
        _screens.top()->onExit();
        _screens.pop();
    }
    
    configureScreen(screen.get());
    screen->onEnter();
    _screens.push(std::move(screen));
}

Screen* ScreenManager::getCurrentScreen() {
    return _screens.empty() ? nullptr : _screens.top().get();
}

ScreenResult ScreenManager::handleEvent(const SDL_Event& event) {
    if (_screens.empty()) {
        return ScreenResult::Exit;
    }
    
    ScreenResult result = _screens.top()->handleEvent(event);
    
    switch (result) {
        case ScreenResult::PopScreen:
            popScreen();
            return _screens.empty() ? ScreenResult::Exit : ScreenResult::Continue;
        case ScreenResult::Exit:
            return ScreenResult::Exit;
        default:
            return ScreenResult::Continue;
    }
}

ScreenResult ScreenManager::update(float deltaTime) {
    if (_screens.empty()) {
        return ScreenResult::Exit;
    }
    
    ScreenResult result = _screens.top()->update(deltaTime);
    
    switch (result) {
        case ScreenResult::PopScreen:
            popScreen();
            return _screens.empty() ? ScreenResult::Exit : ScreenResult::Continue;
        case ScreenResult::Exit:
            return ScreenResult::Exit;
        default:
            return ScreenResult::Continue;
    }
}

SDL_Color ScreenManager::getColor(uint8_t index) const {
    assert(_palette && "Global palette must be set before querying colors");
    const auto c = _palette->getColor(index);
    return SDL_Color{c.r, c.g, c.b, 255};
}

void ScreenManager::render(SDL_Renderer* renderer) {
    if (!_screens.empty()) {
        _screens.top()->render(renderer);
    }
}

void ScreenManager::configureScreen(Screen* screen) {
    screen->setScreenManager(this);
    screen->setDialogManager(_dialogManager);
    screen->setDialogRenderer(_dialogRenderer);
    screen->setLabelManager(_labelManager);
    screen->setTextCache(_textCache);
    screen->setAssetManager(_assetManager);
    screen->setGameData(_gameData);
    screen->setFontManager(_fontManager);
    screen->setPalette(_palette);
    screen->setAssetsPath(_assetsPath);
}

} // namespace Viceroy
