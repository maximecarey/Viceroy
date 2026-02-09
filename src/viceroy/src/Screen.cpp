#include "Screen.h"
#include "AssetManager.h"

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
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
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
                    
                    // Tile the sprite across the screen
                    SDL_Rect dst;
                    dst.w = tileW;
                    dst.h = tileH;
                    for (int y = 0; y < screenH; y += tileH) {
                        for (int x = 0; x < screenW; x += tileW) {
                            dst.x = x;
                            dst.y = y;
                            SDL_RenderCopy(renderer, tile, nullptr, &dst);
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

void ScreenManager::render(SDL_Renderer* renderer) {
    if (!_screens.empty()) {
        _screens.top()->render(renderer);
    }
}

void ScreenManager::configureScreen(Screen* screen) {
    screen->setScreenManager(this);
    screen->setDialogManager(_dialogManager);
    screen->setDialogRenderer(_dialogRenderer);
    screen->setAssetManager(_assetManager);
    screen->setFontManager(_fontManager);
    screen->setAssetsPath(_assetsPath);
}

} // namespace Viceroy
