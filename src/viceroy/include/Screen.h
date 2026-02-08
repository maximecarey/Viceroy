#pragma once

#include <memory>
#include <stack>
#include <string>
#include <SDL2/SDL.h>
#include "Dialog.h"
#include "DialogRenderer.h"
#include "FontManager.h"

namespace Viceroy {

class ScreenManager;  // Forward declaration
class AssetManager;   // Forward declaration

/**
 * Result of a screen update - determines flow control.
 */
enum class ScreenResult {
    Continue,       // Keep running this screen
    Exit,           // Exit the application
    PopScreen,      // Return to previous screen
    PushScreen      // Push a new screen (set via ScreenManager)
};

/**
 * Base class for all game screens/states.
 * Each screen represents a distinct UI state (main menu, game, colony view, etc.)
 */
class Screen {
public:
    virtual ~Screen() = default;
    
    /**
     * Called when the screen becomes active.
     */
    virtual void onEnter() {}
    
    /**
     * Called when the screen is about to be deactivated.
     */
    virtual void onExit() {}
    
    /**
     * Called when a modal dialog is pushed on top of this screen.
     */
    virtual void onPause() {}
    
    /**
     * Called when returning to this screen after a modal closes.
     */
    virtual void onResume() {}
    
    /**
     * Handle an SDL event.
     * @param event The SDL event to handle.
     * @return The result determining flow control.
     */
    virtual ScreenResult handleEvent(const SDL_Event& event) = 0;
    
    /**
     * Update screen state (called each frame).
     * @param deltaTime Time since last update in seconds.
     * @return The result determining flow control.
     */
    virtual ScreenResult update(float deltaTime) { return ScreenResult::Continue; }
    
    /**
     * Render the screen.
     * @param renderer The SDL renderer.
     */
    virtual void render(SDL_Renderer* renderer) = 0;
    
    /**
     * Set the screen manager (called by ScreenManager).
     */
    void setScreenManager(ScreenManager* manager) { _screenManager = manager; }
    
    /**
     * Get the dialog manager.
     */
    DialogManager* getDialogManager() const { return _dialogManager; }
    void setDialogManager(DialogManager* manager) { _dialogManager = manager; }
    
    /**
     * Get the dialog renderer.
     */
    DialogRenderer* getDialogRenderer() const { return _dialogRenderer; }
    void setDialogRenderer(DialogRenderer* renderer) { _dialogRenderer = renderer; }
    
    /**
     * Get the font manager.
     */
    std::shared_ptr<FontManager> getFontManager() const { return _fontManager; }
    void setFontManager(std::shared_ptr<FontManager> manager) { _fontManager = manager; }
    
    /**
     * Get the assets path.
     */
    const std::string& getAssetsPath() const { return _assetsPath; }
    void setAssetsPath(const std::string& path) { _assetsPath = path; }
    
    /**
     * Get the asset manager.
     */
    AssetManager* getAssetManager() const { return _assetManager; }
    void setAssetManager(AssetManager* manager) { _assetManager = manager; }

protected:
    ScreenManager* _screenManager = nullptr;
    DialogManager* _dialogManager = nullptr;
    DialogRenderer* _dialogRenderer = nullptr;
    AssetManager* _assetManager = nullptr;
    std::shared_ptr<FontManager> _fontManager;
    std::string _assetsPath;
};

/**
 * Manages the screen stack and transitions between screens.
 */
class ScreenManager {
public:
    ScreenManager() = default;
    ~ScreenManager() = default;
    
    // Non-copyable
    ScreenManager(const ScreenManager&) = delete;
    ScreenManager& operator=(const ScreenManager&) = delete;
    
    /**
     * Set shared resources that all screens will use.
     */
    void setDialogManager(DialogManager* manager) { _dialogManager = manager; }
    void setDialogRenderer(DialogRenderer* renderer) { _dialogRenderer = renderer; }
    void setFontManager(std::shared_ptr<FontManager> manager) { _fontManager = manager; }
    void setAssetManager(AssetManager* manager) { _assetManager = manager; }
    void setAssetsPath(const std::string& path) { _assetsPath = path; }
    
    /**
     * Push a new screen onto the stack.
     * The new screen becomes active.
     */
    void pushScreen(std::unique_ptr<Screen> screen);
    
    /**
     * Pop the current screen and return to the previous one.
     * @return True if there was a screen to pop.
     */
    bool popScreen();
    
    /**
     * Replace the current screen with a new one.
     */
    void replaceScreen(std::unique_ptr<Screen> screen);
    
    /**
     * Get the current active screen.
     */
    Screen* getCurrentScreen();
    
    /**
     * Check if there are any screens.
     */
    bool hasScreens() const { return !_screens.empty(); }
    
    /**
     * Handle an event - delegates to current screen.
     */
    ScreenResult handleEvent(const SDL_Event& event);
    
    /**
     * Update - delegates to current screen.
     */
    ScreenResult update(float deltaTime);
    
    /**
     * Render - delegates to current screen.
     */
    void render(SDL_Renderer* renderer);

private:
    void configureScreen(Screen* screen);
    
    std::stack<std::unique_ptr<Screen>> _screens;
    DialogManager* _dialogManager = nullptr;
    DialogRenderer* _dialogRenderer = nullptr;
    AssetManager* _assetManager = nullptr;
    std::shared_ptr<FontManager> _fontManager;
    std::string _assetsPath;
};

} // namespace Viceroy
