#include "Screen.h"
#include "AssetManager.h"
#include "RenderedTextTexture.h"
#include "rendering/EntityRenderer.h"
#include "colonize/GameData.h"
#include "colonize/Font.h"
#include <cassert>
#include <cmath>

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
    assert(renderer != nullptr && "Screen::renderBackground called with null renderer");
    // Always clear to black first
    const SDL_Color black = getColor(PaletteIndex::Black);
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
                    int screenW = 320, screenH = 200;
                    SDL_GetRendererOutputSize(renderer, &screenW, &screenH);
                    SDL_Rect screenRect = {0, 0, screenW, screenH};
                    _renderer = renderer;
                    fillTiledTexture(tile, screenRect);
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
    assert(renderer != nullptr && "Screen::render called with null renderer");
    _renderer = renderer;
    renderBackground(renderer);
}

void Screen::pushScreen(std::unique_ptr<Screen> screen) {
    if (_screenManager) {
        _screenManager->pushScreen(std::move(screen));
    }
}

void Screen::replaceScreen(std::unique_ptr<Screen> screen) {
    if (_screenManager) {
        _screenManager->replaceScreen(std::move(screen));
    }
}

void Screen::setRootScreen(std::unique_ptr<Screen> screen) {
    if (_screenManager) {
        _screenManager->setRootScreen(std::move(screen));
    }
}


const Colonize::TextFile* Screen::getMenuText() const {
    if (!_gameData) {
        return nullptr;
    }

    return &_gameData->getMenu();
}

float Screen::getScaleX() const {
    if (_renderer) {
        int screenW = 320, screenH = 200;
        SDL_GetRendererOutputSize(_renderer, &screenW, &screenH);
        return static_cast<float>(screenW) / 320.0f;
    }
    return 1.0f;
}

float Screen::getScaleY() const {
    if (_renderer) {
        int screenW = 320, screenH = 200;
        SDL_GetRendererOutputSize(_renderer, &screenW, &screenH);
        return static_cast<float>(screenH) / 200.0f;
    }
    return 1.0f;
}

SDL_Rect Screen::scaleRect(const SDL_Rect& rect) const {
    const float sx = getScaleX();
    const float sy = getScaleY();
    return SDL_Rect{
        static_cast<int>(rect.x * sx),
        static_cast<int>(rect.y * sy),
        std::max(1, static_cast<int>(rect.w * sx)),
        std::max(1, static_cast<int>(rect.h * sy))
    };
}

SDL_Point Screen::scalePoint(int x, int y) const {
    return SDL_Point{
        static_cast<int>(x * getScaleX()),
        static_cast<int>(y * getScaleY())
    };
}

SDL_Color Screen::getColor(uint8_t index) const {
    if (_screenManager) {
        return _screenManager->getColor(index);
    }
    const Colonize::Palette* pal = nullptr;
    if (_palette) {
        pal = _palette.get();
    } else if (_fontManager && _fontManager->getPalette()) {
        pal = _fontManager->getPalette().get();
    } else if (_assetManager && _assetManager->getDefaultPalette()) {
        pal = _assetManager->getDefaultPalette().get();
    }
    return EntityRenderer::getPaletteColor(pal, index);
}

// ============================================================================
// Text & Geometry Rendering Utilities
// ============================================================================

int Screen::drawText(const std::string& text, int x, int y,
                     SDL_Color color, FontType fontType, TextAlign align) {
    assert(_renderer != nullptr && "Screen::drawText called without an active renderer");
    return drawText(_renderer, text, x, y, color, fontType, align);
}

int Screen::drawText(SDL_Renderer* renderer, const std::string& text, int x, int y,
                     SDL_Color color, FontType fontType, TextAlign align) {
    if (renderer) {
        _renderer = renderer;
    }
    if (!renderer && _renderer) {
        renderer = _renderer;
    }
    assert(renderer != nullptr && "Screen::drawText called with null renderer");
    if (!renderer || !_fontManager || !_fontManager->isReady() || text.empty()) {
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
    const SDL_Color highlightColor = getColor(PaletteIndex::BrownHighlight);
    const SDL_Color shadowColor = getColor(PaletteIndex::Black);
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
    
    // Store in cache (cache takes ownership of a new texture copy)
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

int Screen::drawTextVirtual(const std::string& text, int vx, int vy,
                            SDL_Color color, FontType fontType, TextAlign align) {
    assert(_renderer != nullptr && "Screen::drawTextVirtual called without an active renderer");
    return drawTextVirtual(_renderer, text, vx, vy, color, fontType, align);
}

int Screen::drawTextVirtual(SDL_Renderer* renderer, const std::string& text, int vx, int vy,
                            SDL_Color color, FontType fontType, TextAlign align) {
    if (renderer) {
        _renderer = renderer;
    }
    if (!renderer && _renderer) {
        renderer = _renderer;
    }
    assert(renderer != nullptr && "Screen::drawTextVirtual called with null renderer");
    const float sx = getScaleX();
    const float sy = getScaleY();
    int screenX = static_cast<int>(std::lround(vx * sx));
    int screenY = static_cast<int>(std::lround(vy * sy));
    return drawText(renderer, text, screenX, screenY, color, fontType, align);
}

int Screen::drawOption(const std::string& text, int x, int y, int width,
                       bool selected, SDL_Color textColor, SDL_Color highlightColor, FontType fontType) {
    assert(_renderer != nullptr && "Screen::drawOption called without an active renderer");
    return drawOption(_renderer, text, x, y, width, selected, textColor, highlightColor, fontType);
}

int Screen::drawOption(SDL_Renderer* renderer, const std::string& text, int x, int y, int width,
                       bool selected, SDL_Color textColor, SDL_Color highlightColor, FontType fontType) {
    if (renderer) {
        _renderer = renderer;
    }
    if (!renderer && _renderer) {
        renderer = _renderer;
    }
    assert(renderer != nullptr && "Screen::drawOption called with null renderer");
    if (!renderer) return 0;

    int lineHeight = getLineHeight(fontType);
    float scaleX = getScaleX();
    float scaleY = getScaleY();
    
    if (selected) {
        SDL_SetRenderDrawColor(renderer, highlightColor.r, highlightColor.g, 
                               highlightColor.b, highlightColor.a);
        SDL_Rect highlightRect = {
            static_cast<int>(x * scaleX),
            static_cast<int>(y * scaleY),
            static_cast<int>(width * scaleX),
            std::max(1, static_cast<int>(lineHeight * scaleY))
        };
        SDL_RenderFillRect(renderer, &highlightRect);
    }
    
    int indent = 5;
    drawText(renderer, text, x + indent, y, textColor, fontType, TextAlign::Left);
    
    return lineHeight;
}

void Screen::drawFilledRect(const SDL_Rect& rect, SDL_Color color, bool scaled) {
    assert(_renderer != nullptr && "Screen::drawFilledRect called without an active renderer");
    if (!_renderer) return;
    SDL_Rect targetRect = scaled ? scaleRect(rect) : rect;
    SDL_SetRenderDrawColor(_renderer, color.r, color.g, color.b, color.a);
    SDL_RenderFillRect(_renderer, &targetRect);
}

void Screen::drawStrokedRect(const SDL_Rect& rect, SDL_Color color, int thickness, bool scaled) {
    assert(_renderer != nullptr && "Screen::drawStrokedRect called without an active renderer");
    if (!_renderer || thickness <= 0) return;
    SDL_Rect targetRect = scaled ? scaleRect(rect) : rect;
    int scaledThick = scaled ? std::max(1, static_cast<int>(thickness * std::min(getScaleX(), getScaleY()))) : thickness;

    SDL_SetRenderDrawColor(_renderer, color.r, color.g, color.b, color.a);
    
    SDL_Rect topRect = {targetRect.x, targetRect.y, targetRect.w, scaledThick};
    SDL_RenderFillRect(_renderer, &topRect);

    SDL_Rect bottomRect = {targetRect.x, targetRect.y + targetRect.h - scaledThick, targetRect.w, scaledThick};
    SDL_RenderFillRect(_renderer, &bottomRect);

    if (targetRect.h > scaledThick * 2) {
        SDL_Rect leftRect = {targetRect.x, targetRect.y + scaledThick, scaledThick, targetRect.h - scaledThick * 2};
        SDL_RenderFillRect(_renderer, &leftRect);

        SDL_Rect rightRect = {targetRect.x + targetRect.w - scaledThick, targetRect.y + scaledThick, scaledThick, targetRect.h - scaledThick * 2};
        SDL_RenderFillRect(_renderer, &rightRect);
    }
}

void Screen::drawSprite(SDL_Renderer* renderer, const std::string& sheetName, size_t spriteIdx,
                        int vx, int vy, float scaleX, float scaleY) {
    if (renderer) {
        _renderer = renderer;
    }
    if (!renderer && _renderer) {
        renderer = _renderer;
    }
    if (!renderer || !_assetManager) return;
    auto ss = _assetManager->loadSpriteSheet(sheetName);
    if (!ss || spriteIdx >= ss->getSpriteCount()) return;
    SDL_Texture* tex = ss->getSprite(spriteIdx);
    if (!tex) return;

    int sw = 0, sh = 0;
    if (ss->data && spriteIdx < ss->data->getSpriteCount()) {
        sw = ss->data->getSprite(spriteIdx).getWidth();
        sh = ss->data->getSprite(spriteIdx).getHeight();
    } else {
        SDL_QueryTexture(tex, nullptr, nullptr, &sw, &sh);
    }
    if (sw <= 0 || sh <= 0) return;

    SDL_Rect r{
        static_cast<int>(std::lround(vx * scaleX)),
        static_cast<int>(std::lround(vy * scaleY)),
        static_cast<int>(std::lround(sw * scaleX)),
        static_cast<int>(std::lround(sh * scaleY))
    };
    SDL_RenderCopy(renderer, tex, nullptr, &r);
}

void Screen::drawSprite(const std::string& sheetName, size_t spriteIdx, int vx, int vy) {
    drawSprite(_renderer, sheetName, spriteIdx, vx, vy, getScaleX(), getScaleY());
}

void Screen::drawSpriteScaled(SDL_Renderer* renderer, const std::string& sheetName, size_t spriteIdx,
                              int vx, int vy, int vw, int vh, float scaleX, float scaleY) {
    if (renderer) {
        _renderer = renderer;
    }
    if (!renderer && _renderer) {
        renderer = _renderer;
    }
    if (!renderer || !_assetManager) return;
    auto ss = _assetManager->loadSpriteSheet(sheetName);
    if (!ss || spriteIdx >= ss->getSpriteCount()) return;
    SDL_Texture* tex = ss->getSprite(spriteIdx);
    if (!tex) return;

    SDL_Rect r{
        static_cast<int>(std::lround(vx * scaleX)),
        static_cast<int>(std::lround(vy * scaleY)),
        static_cast<int>(std::lround(vw * scaleX)),
        static_cast<int>(std::lround(vh * scaleY))
    };
    SDL_RenderCopy(renderer, tex, nullptr, &r);
}

void Screen::drawSpriteScaled(const std::string& sheetName, size_t spriteIdx, int vx, int vy, int vw, int vh) {
    drawSpriteScaled(_renderer, sheetName, spriteIdx, vx, vy, vw, vh, getScaleX(), getScaleY());
}

void Screen::drawSpriteShadow(SDL_Renderer* renderer, const std::string& sheetName, size_t spriteIdx,
                              int vx, int vy, int shadowOffsetX, float scaleX, float scaleY) {
    if (renderer) {
        _renderer = renderer;
    }
    if (!renderer && _renderer) {
        renderer = _renderer;
    }
    if (!renderer || !_assetManager) return;
    auto ss = _assetManager->loadSpriteSheet(sheetName);
    if (!ss || spriteIdx >= ss->getSpriteCount()) return;
    SDL_Texture* tex = ss->getSprite(spriteIdx);
    if (!tex) return;

    int sw = 0, sh = 0;
    if (ss->data && spriteIdx < ss->data->getSpriteCount()) {
        sw = ss->data->getSprite(spriteIdx).getWidth();
        sh = ss->data->getSprite(spriteIdx).getHeight();
    } else {
        SDL_QueryTexture(tex, nullptr, nullptr, &sw, &sh);
    }
    if (sw <= 0 || sh <= 0) return;

    SDL_Rect shadowR{
        static_cast<int>(std::lround((vx - shadowOffsetX) * scaleX)),
        static_cast<int>(std::lround(vy * scaleY)),
        static_cast<int>(std::lround(sw * scaleX)),
        static_cast<int>(std::lround(sh * scaleY))
    };
    SDL_SetTextureColorMod(tex, 0, 0, 0);
    SDL_RenderCopy(renderer, tex, nullptr, &shadowR);
    SDL_SetTextureColorMod(tex, 255, 255, 255);

    SDL_Rect r{
        static_cast<int>(std::lround(vx * scaleX)),
        static_cast<int>(std::lround(vy * scaleY)),
        static_cast<int>(std::lround(sw * scaleX)),
        static_cast<int>(std::lround(sh * scaleY))
    };
    SDL_RenderCopy(renderer, tex, nullptr, &r);
}

void Screen::drawSpriteShadow(const std::string& sheetName, size_t spriteIdx, int vx, int vy, int shadowOffsetX) {
    drawSpriteShadow(_renderer, sheetName, spriteIdx, vx, vy, shadowOffsetX, getScaleX(), getScaleY());
}

void Screen::fillTiledTexture(SDL_Texture* texture, const SDL_Rect& rect, const SDL_Rect* srcTile) {
    assert(_renderer != nullptr && "Screen::fillTiledTexture called without an active renderer");
    if (!_renderer || !texture || rect.w <= 0 || rect.h <= 0) return;

    int tileW = 0, tileH = 0;
    if (srcTile) {
        tileW = srcTile->w;
        tileH = srcTile->h;
    } else {
        SDL_QueryTexture(texture, nullptr, nullptr, &tileW, &tileH);
    }
    if (tileW <= 0 || tileH <= 0) return;

    float sx = getScaleX();
    float sy = getScaleY();
    int scaledTileW = std::max(1, static_cast<int>(tileW * sx));
    int scaledTileH = std::max(1, static_cast<int>(tileH * sy));

    for (int ty = rect.y; ty < rect.y + rect.h; ty += scaledTileH) {
        for (int tx = rect.x; tx < rect.x + rect.w; tx += scaledTileW) {
            SDL_Rect dst = {
                tx, ty,
                std::min(scaledTileW, rect.x + rect.w - tx),
                std::min(scaledTileH, rect.y + rect.h - ty)
            };
            SDL_Rect src = {
                srcTile ? srcTile->x : 0,
                srcTile ? srcTile->y : 0,
                std::max(1, static_cast<int>(tileW * (static_cast<float>(dst.w) / scaledTileW))),
                std::max(1, static_cast<int>(tileH * (static_cast<float>(dst.h) / scaledTileH)))
            };
            SDL_RenderCopy(_renderer, texture, &src, &dst);
        }
    }
}

void Screen::fillTiledRect(const SDL_Rect& rect, const std::string& spriteSheetFile, size_t spriteIndex) {
    if (!_assetManager) return;
    auto spriteSheet = _assetManager->loadSpriteSheet(spriteSheetFile);
    if (!spriteSheet) return;
    SDL_Texture* tile = spriteSheet->getSprite(spriteIndex);
    if (!tile) return;

    SDL_Rect screenRect = scaleRect(rect);
    fillTiledTexture(tile, screenRect);
}

int Screen::measureText(const std::string& text, FontType fontType) {
    if (!_fontManager || !_fontManager->isReady()) return 0;
    
    const Colonize::Font* font = _fontManager->getFont(fontType);
    if (!font) font = _fontManager->getNormalFont();
    if (!font) return 0;
    
    return font->measureTextWidth(text, 0);
}

int Screen::getLineHeight(FontType fontType) {
    if (!_fontManager || !_fontManager->isReady()) return 16;  // Default fallback
    
    const Colonize::Font* font = _fontManager->getFont(fontType);
    if (!font) font = _fontManager->getNormalFont();
    if (!font) return 16;
    
    // Note: Returns unscaled height. Caller should scale if needed.
    return font->getMaxHeight();
}

void Screen::getScreenSize(int& outWidth, int& outHeight) const {
    if (_renderer) {
        SDL_GetRendererOutputSize(_renderer, &outWidth, &outHeight);
    } else {
        outWidth = 320;
        outHeight = 200;
    }
}

void Screen::getScreenSize(SDL_Renderer* renderer, int& outWidth, int& outHeight) {
    if (renderer) {
        _renderer = renderer;
        SDL_GetRendererOutputSize(renderer, &outWidth, &outHeight);
    } else {
        getScreenSize(outWidth, outHeight);
    }
}

void Screen::getScaleFactors(float& outScaleX, float& outScaleY) const {
    outScaleX = getScaleX();
    outScaleY = getScaleY();
}

void Screen::getScaleFactors(SDL_Renderer* renderer, float& outScaleX, float& outScaleY) {
    if (renderer) {
        _renderer = renderer;
    }
    outScaleX = getScaleX();
    outScaleY = getScaleY();
}

// ============================================================================
// ScreenManager implementation
// ============================================================================

void ScreenManager::pushScreen(std::unique_ptr<Screen> screen) {
    if (!screen) {
        return;
    }
    _pendingTransitions.push_back({PendingTransition::Push, std::move(screen)});
}

bool ScreenManager::popScreen() {
    if (_screens.empty() && _pendingTransitions.empty()) {
        return false;
    }
    _pendingTransitions.push_back({PendingTransition::Pop, nullptr});
    return true;
}

void ScreenManager::replaceScreen(std::unique_ptr<Screen> screen) {
    if (!screen) {
        return;
    }
    _pendingTransitions.push_back({PendingTransition::Replace, std::move(screen)});
}

void ScreenManager::setRootScreen(std::unique_ptr<Screen> screen) {
    if (!screen) {
        return;
    }
    _pendingTransitions.push_back({PendingTransition::SetRoot, std::move(screen)});
}

void ScreenManager::applyPendingTransitions() {
    while (!_pendingTransitions.empty()) {
        auto transitions = std::move(_pendingTransitions);
        _pendingTransitions.clear();

        for (auto& item : transitions) {
            switch (item.type) {
                case PendingTransition::Push:
                    if (item.screen) {
                        if (!_screens.empty()) {
                            _screens.top()->onPause();
                        }
                        configureScreen(item.screen.get());
                        item.screen->onEnter();
                        _screens.push(std::move(item.screen));
                    }
                    break;

                case PendingTransition::Pop:
                    if (!_screens.empty()) {
                        _screens.top()->onExit();
                        _screens.pop();
                        if (!_screens.empty()) {
                            _screens.top()->onResume();
                        }
                    }
                    break;

                case PendingTransition::Replace:
                    if (item.screen) {
                        if (!_screens.empty()) {
                            _screens.top()->onExit();
                            _screens.pop();
                        }
                        configureScreen(item.screen.get());
                        item.screen->onEnter();
                        _screens.push(std::move(item.screen));
                    }
                    break;

                case PendingTransition::SetRoot:
                    if (item.screen) {
                        while (!_screens.empty()) {
                            _screens.top()->onExit();
                            _screens.pop();
                        }
                        configureScreen(item.screen.get());
                        item.screen->onEnter();
                        _screens.push(std::move(item.screen));
                    }
                    break;

                case PendingTransition::None:
                    break;
            }
        }
    }
}


Screen* ScreenManager::getCurrentScreen() {
    return _screens.empty() ? nullptr : _screens.top().get();
}

ScreenResult ScreenManager::handleEvent(const SDL_Event& event) {
    if (_screens.empty()) {
        return ScreenResult::Exit;
    }
    
    ScreenResult result = _screens.top()->handleEvent(event);
    
    if (result == ScreenResult::PopScreen) {
        popScreen();
    } else if (result == ScreenResult::Exit) {
        return ScreenResult::Exit;
    }

    applyPendingTransitions();
    
    return _screens.empty() ? ScreenResult::Exit : ScreenResult::Continue;
}

ScreenResult ScreenManager::update(float deltaTime) {
    if (_screens.empty()) {
        return ScreenResult::Exit;
    }
    
    ScreenResult result = _screens.top()->update(deltaTime);
    
    if (result == ScreenResult::PopScreen) {
        popScreen();
    } else if (result == ScreenResult::Exit) {
        return ScreenResult::Exit;
    }

    applyPendingTransitions();
    
    return _screens.empty() ? ScreenResult::Exit : ScreenResult::Continue;
}

SDL_Color ScreenManager::getColor(uint8_t index) const {
    const Colonize::Palette* pal = nullptr;
    if (_palette) {
        pal = _palette.get();
    } else if (_fontManager && _fontManager->getPalette()) {
        pal = _fontManager->getPalette().get();
    } else if (_assetManager && _assetManager->getDefaultPalette()) {
        pal = _assetManager->getDefaultPalette().get();
    }
    return EntityRenderer::getPaletteColor(pal, index);
}

void ScreenManager::render(SDL_Renderer* renderer) {
    assert(renderer != nullptr && "ScreenManager::render called with null renderer");
    _renderer = renderer;
    if (!_screens.empty()) {
        _screens.top()->setRenderer(renderer);
        _screens.top()->render(renderer);
    }
}

void Screen::playSound(Colonize::SoundId id, float volume) {
    if (_soundManager) {
        _soundManager->playSound(id, volume);
    }
}

void Screen::playMusic(MusicTrack track, bool loop) {
    if (_soundManager) {
        _soundManager->playMusic(track, loop);
    }
}

void Screen::stopMusic() {
    if (_soundManager) {
        _soundManager->stopMusic();
    }
}

void ScreenManager::configureScreen(Screen* screen) {
    screen->setScreenManager(this);
    screen->setRenderer(_renderer);
    screen->setDialogManager(_dialogManager);
    screen->setDialogRenderer(_dialogRenderer);
    screen->setLabelManager(_labelManager);
    screen->setTextCache(_textCache);
    screen->setAssetManager(_assetManager);
    screen->setSoundManager(_soundManager);
    screen->setGameData(_gameData);
    screen->setFontManager(_fontManager);
    screen->setPalette(_palette);
    screen->setAssetsPath(_assetsPath);
}

} // namespace Viceroy
