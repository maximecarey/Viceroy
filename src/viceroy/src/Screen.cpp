#include "Screen.h"

namespace Viceroy {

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
