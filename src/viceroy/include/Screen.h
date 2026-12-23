#pragma once

#include <functional>
#include <memory>
#include <stack>
#include <string>
#include <unordered_map>
#include <SDL2/SDL.h>
#include "Dialog.h"
#include "DialogRenderer.h"
#include "FontManager.h"
#include "LabelManager.h"
#include "PaletteConstants.h"
#include "RenderUtils.h"
#include "rendering/ResourceRenderer.h"
#include "TextCache.h"
#include "SoundManager.h"
#include "colonize/Palette.h"

namespace Colonize {
class GameData;
class TextFile;
}

namespace Viceroy {

class GameState;      // Forward declaration
class ClientConfig;   // Forward declaration
class OptionRegistry; // Forward declaration
class ScreenManager;  // Forward declaration
class AssetManager;   // Forward declaration
struct CachedTexture;       // Forward declaration
struct CachedSpriteSheet;   // Forward declaration

/**
 * Type of background rendering for a screen.
 */
enum class BackgroundType {
    None,           // No background (just clear to black)
    Picture,        // Full-screen picture (.PIK)
    TiledSprite     // Tiled sprite from sprite sheet (.SS)
};

/**
 * Result of a screen update - determines flow control.
 */
enum class ScreenResult {
    Continue,       // Keep running this screen
    Exit,           // Exit the application
    PopScreen,      // Return to previous screen
    PushScreen,     // Push a new screen (set via ScreenManager)
    ReplaceScreen,  // Replace current screen (set via ScreenManager)
    SetRootScreen   // Replace entire screen stack with a new root screen
};

/**
 * Centralized display & scaling metrics shared across ScreenManager, Screen,
 * widgets, and DialogRenderer.
 */
struct DisplayMetrics {
    int outputWidth = 320;
    int outputHeight = 200;
    int windowWidth = 320;
    int windowHeight = 200;
    float uiScale = 1.0f;   // Uniform UI horizontal scale (X)
    float uiScaleY = 1.0f;  // UI vertical scale (= uiScale * 1.2f in CRT 4:3 mode)
    float fitScale = 1.0f;  // Fixed 320x200 horizontal scale (X)
    float fitScaleY = 1.0f; // Fixed 320x200 vertical scale (= fitScale * 1.2f in CRT 4:3 mode)
    SDL_Rect fixedViewport{0, 0, 320, 200};
};

/**
 * Base class for all game screens/states.
 * Each screen represents a distinct UI state (main menu, game, colony view, etc.)
 */
class Screen {
public:
    virtual ~Screen() = default;

    /**
     * Get a default/null Screen instance for standalone widget usage.
     */
    static Screen& getDefaultScreen();
    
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
     * Called after this screen has been popped and deactivated via PopScreen
     * (and the underlying screen has resumed), right before destruction.
     */
    virtual void onPopped() {}
    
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
    virtual ScreenResult update(float /*deltaTime*/) { return ScreenResult::Continue; }
    
    /**
     * Render the screen.
     * Base implementation clears screen and renders background.
     * Override in subclasses and call Screen::render(renderer) first.
     * @param renderer The SDL renderer.
     */
    virtual void render(SDL_Renderer* renderer);
    
    /**
     * Whether this screen is an overlay rendered on top of the underlying screen.
     */
    virtual bool isOverlay() const { return false; }

    /**
     * Whether this screen adapts responsively to the full window at uiScale
     * rather than rendering into an aspect-locked centered 320x200 viewport.
     */
    virtual bool isResponsiveFullWindow() const { return false; }

    /**
     * Whether this screen can be presented as a floating windowed sub-screen
     * sized from uiScale above the underlying GameScreen when configured.
     */
    virtual bool supportsWindowedSubScreen() const { return false; }

    /**
     * Whether this screen currently has an active text input field that needs
     * SDL_TEXTINPUT events (managed automatically via SDL_StartTextInput/StopTextInput).
     */
    virtual bool wantsTextInput() const { return false; }
    
    /**
     * Set a picture as the screen background.
     * @param filename The picture filename (e.g., "OPENMENU.PIK").
     */
    void setBackgroundPicture(const std::string& filename);
    
    /**
     * Set a tiled sprite as the screen background.
     * @param filename The sprite sheet filename (e.g., "WOODTILE.SS").
     * @param spriteIndex The sprite index to tile.
     */
    void setBackgroundTiledSprite(const std::string& filename, size_t spriteIndex = 0);
    
    /**
     * Clear the background (no picture or tiling).
     */
    void clearBackground();
    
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
     * Handle modal dialog event (mouse click/motion/keyboard selection and activation).
     * @param event SDL event.
     * @param dialog Active modal dialog.
     * @param onDismiss Optional callback invoked when the dialog is dismissed.
     * @param onActivated Optional callback invoked when an option is activated.
     * @return True if the event was consumed by the modal dialog.
     */
    bool handleModalDialog(const SDL_Event& event, Dialog& dialog,
                           std::function<void()> onDismiss = nullptr,
                           std::function<void(int optionIndex)> onActivated = nullptr);

    /**
     * Render the active modal dialog if present.
     * @param renderer Active SDL renderer.
     * @param dialog Pointer to active dialog (can be null).
     * @param showFrame Whether to render the background and border.
     */
    void renderModalDialog(SDL_Renderer* renderer, const Dialog* dialog, bool showFrame = true) const;
    
    /**
     * Get the label manager.
     */
    LabelManager* getLabelManager() const { return _labelManager; }
    void setLabelManager(LabelManager* manager) { _labelManager = manager; }
    
    /**
     * Get the text cache.
     */
    std::shared_ptr<TextCache> getTextCache() const { return _textCache; }
    void setTextCache(std::shared_ptr<TextCache> cache) { _textCache = cache; }
    
    /**
     * Get the font manager.
     */
    std::shared_ptr<FontManager> getFontManager() const { return _fontManager; }
    void setFontManager(std::shared_ptr<FontManager> manager) { _fontManager = manager; }

    /**
     * Set/Get the globally shared palette.
     */
    void setPalette(std::shared_ptr<Colonize::Palette> palette) { _palette = std::move(palette); }
    std::shared_ptr<Colonize::Palette> getPalette() const { return _palette; }
    
    /**
     * Get the assets path.
     */
    const std::string& getAssetsPath() const { return _assetsPath; }
    void setAssetsPath(const std::string& path) { _assetsPath = path; }

    /**
     * User directory for native .VSV save files (kept separate from the Colonization assets directory).
     */
    const std::string& getVsvSavesPath() const { return _vsvSavesPath; }
    void setVsvSavesPath(const std::string& path) { _vsvSavesPath = path; }
    std::string getEffectiveVsvSavesPath() const;
    
    /**
     * Get the asset manager.
     */
    AssetManager* getAssetManager() const { return _assetManager; }
    void setAssetManager(AssetManager* manager) { _assetManager = manager; }

    /**
     * Get the shared game data.
     */
    std::shared_ptr<Colonize::GameData> getGameData() const { return _gameData; }
    void setGameData(std::shared_ptr<Colonize::GameData> gameData) { _gameData = std::move(gameData); }
    const Colonize::TextFile* getMenuText() const;

    /**
     * Get / Set the sound manager.
     */
    SoundManager* getSoundManager() const { return _soundManager; }
    void setSoundManager(SoundManager* manager) { _soundManager = manager; }

    /**
     * Get / Set the global client configuration and declarative option registry.
     */
    ClientConfig* getClientConfig() const { return _clientConfig; }
    void setClientConfig(ClientConfig* config) { _clientConfig = config; }

    OptionRegistry* getOptionRegistry() const { return _optionRegistry; }
    void setOptionRegistry(OptionRegistry* registry) { _optionRegistry = registry; }

    /**
     * Convenience methods for playing audio through SoundManager.
     */
    void playSound(Colonize::SoundId id, float volume = 1.0f);
    void playMusic(MusicTrack track, bool loop = true);
    void playEventMusic(MusicTrack track);
    void stopMusic();
    
    /**
     * Get the screen manager.
     */
    ScreenManager* getScreenManager() const { return _screenManager; }
    
    /**
     * Get / Set the active SDL renderer for drawing operations.
     */
    SDL_Renderer* getRenderer() const { return _renderer; }
    void setRenderer(SDL_Renderer* renderer) { _renderer = renderer; }

    /**
     * Push a new screen onto the stack.
     * Convenience method that delegates to ScreenManager.
     */
    void pushScreen(std::unique_ptr<Screen> screen);
    
    /**
     * Replace the current screen with a new one.
     * Convenience method that delegates to ScreenManager.
     */
    void replaceScreen(std::unique_ptr<Screen> screen);
    
    /**
     * Replace the entire screen stack with a new root screen.
     * Convenience method that delegates to ScreenManager.
     */
    void setRootScreen(std::unique_ptr<Screen> screen);
    
    // ========================================================================
    // Scaling & Coordinate Utilities (320x200 Virtual Resolution)
    // ========================================================================

    /**
     * Get scale factor for X dimension (window width / 320.0f).
     */
    float getScaleX() const;

    /**
     * Get scale factor for Y dimension (window height / 200.0f).
     */
    float getScaleY() const;

    /**
     * Scale a rectangle from 320x200 space to screen space.
     */
    SDL_Rect scaleRect(const SDL_Rect& rect) const;

    /**
     * Scale a point from 320x200 space to screen space.
     */
    SDL_Point scalePoint(int x, int y) const;

    /**
     * Look up a color by palette index.
     */
    SDL_Color getColor(uint8_t index) const;

    // ========================================================================
    // Drawing & Text Rendering Utilities
    // ========================================================================
    
    /**
     * Text alignment options for rendering.
     */
    using TextAlign = Viceroy::TextAlign;
    
    /**
     * Draw text using the screen's bound renderer.
     * @param text The text to draw.
     * @param x X position in 320x200 coordinates.
     * @param y Y position in 320x200 coordinates.
     * @param color Text color.
     * @param fontType Font type to use.
     * @param align Text alignment.
     * @return Height of the rendered text line.
     */
    int drawText(const std::string& text, int x, int y,
                 SDL_Color color, FontType fontType = FontType::Normal, TextAlign align = TextAlign::Left);

    /**
     * Draw text at a position with explicit renderer (compatibility).
     */
    int drawText(SDL_Renderer* renderer, const std::string& text, int x, int y,
                 SDL_Color color, FontType fontType = FontType::Normal, TextAlign align = TextAlign::Left);

    /**
     * Draw text using virtual 320x200 coordinates.
     * Automatically scales (vx, vy) to screen coordinates.
     */
    int drawTextVirtual(const std::string& text, int vx, int vy,
                        SDL_Color color, FontType fontType = FontType::Normal, TextAlign align = TextAlign::Left);

    /**
     * Draw text using virtual 320x200 coordinates with explicit renderer.
     */
    int drawTextVirtual(SDL_Renderer* renderer, const std::string& text, int vx, int vy,
                        SDL_Color color, FontType fontType = FontType::Normal, TextAlign align = TextAlign::Left);
    
    /**
     * Draw a menu option with selection highlight using the bound renderer.
     */
    int drawOption(const std::string& text, int x, int y, int width,
                   bool selected, SDL_Color textColor, SDL_Color highlightColor, FontType fontType = FontType::Normal);

    /**
     * Draw a menu option with selection highlight with explicit renderer (compatibility).
     */
    int drawOption(SDL_Renderer* renderer, const std::string& text, int x, int y, int width,
                   bool selected, SDL_Color textColor, SDL_Color highlightColor, FontType fontType = FontType::Normal);

    /**
     * Draw a solid filled rectangle.
     * @param rect Rectangle coordinates (in virtual 320x200 space if scaled is true, else screen pixel space).
     * @param color Fill color.
     * @param scaled If true, rect is scaled by getScaleX/getScaleY.
     */
    void drawFilledRect(const SDL_Rect& rect, SDL_Color color, bool scaled = true);

    /**
     * Draw an outline / stroked rectangle.
     * @param rect Rectangle coordinates (in virtual 320x200 space if scaled is true, else screen pixel space).
     * @param color Outline color.
     * @param thickness Border thickness in virtual pixels.
     * @param scaled If true, rect is scaled by getScaleX/getScaleY.
     */
    void drawStrokedRect(const SDL_Rect& rect, SDL_Color color, int thickness = 1, bool scaled = true);

    /**
     * Draw a 1-pixel line between two virtual 320x200 points.
     */
    void drawLineVirtual(int x1, int y1, int x2, int y2, SDL_Color color);

    /**
     * Draw a sprite from a sprite sheet at virtual 320x200 coordinates.
     */
    void drawSprite(const std::string& sheetName, size_t spriteIdx, int vx, int vy);
    void drawSprite(SDL_Renderer* renderer, const std::string& sheetName, size_t spriteIdx,
                    int vx, int vy, float scaleX, float scaleY);

    /**
     * Draw a sprite scaled to specific virtual width/height at virtual coordinates.
     */
    void drawSpriteScaled(const std::string& sheetName, size_t spriteIdx,
                          int vx, int vy, int vw, int vh);
    void drawSpriteScaled(SDL_Renderer* renderer, const std::string& sheetName, size_t spriteIdx,
                          int vx, int vy, int vw, int vh, float scaleX, float scaleY);

    /**
     * Draw a sprite with a drop shadow at virtual coordinates.
     */
    void drawSpriteShadow(const std::string& sheetName, size_t spriteIdx,
                          int vx, int vy, int shadowOffsetX = 2);
    void drawSpriteShadow(SDL_Renderer* renderer, const std::string& sheetName, size_t spriteIdx,
                          int vx, int vy, int shadowOffsetX, float scaleX, float scaleY);

    /**
     * Draw repeating resource icons with generic compacting, optional count badge, and optional overlay.
     */
    int drawResourceIcons(SDL_Renderer* renderer,
                          const std::string& sheetName,
                          size_t spriteIdx,
                          int count,
                          int startX, int startY,
                          int availableWidth,
                          bool drawNumber = false,
                          float scaleX = 1.0f,
                          float scaleY = 1.0f,
                          int overlaySpriteIdx = -1,
                          bool center = false,
                          int defaultStep = 0,
                          int minStep = 0);

    int drawResourceIcons(const std::string& sheetName,
                          size_t spriteIdx,
                          int count,
                          int startX, int startY,
                          int availableWidth,
                          bool drawNumber = false,
                          int overlaySpriteIdx = -1,
                          bool center = false,
                          int defaultStep = 0,
                          int minStep = 0);

    int drawResourceIconSequence(SDL_Renderer* renderer,
                                 const std::string& sheetName,
                                 const std::vector<size_t>& spriteIndices,
                                 int startX, int startY,
                                 int availableWidth,
                                 bool drawNumber = false,
                                 float scaleX = 1.0f,
                                 float scaleY = 1.0f,
                                 int overlaySpriteIdx = -1,
                                 bool center = false,
                                 int defaultStep = 0,
                                 int minStep = 0);

    int drawResourceIcons(SDL_Renderer* renderer,
                          const std::string& sheetName,
                          size_t spriteIdx,
                          int count,
                          int startX, int startY,
                          const ResourceRenderOptions& options);

    int drawResourceIcons(const std::string& sheetName,
                          size_t spriteIdx,
                          int count,
                          int startX, int startY,
                          const ResourceRenderOptions& options);

    int drawResourceIconSequence(SDL_Renderer* renderer,
                                 const std::string& sheetName,
                                 const std::vector<size_t>& spriteIndices,
                                 int startX, int startY,
                                 const ResourceRenderOptions& options);

    int drawResourceIconSequence(const std::string& sheetName,
                                 const std::vector<size_t>& spriteIndices,
                                 int startX, int startY,
                                 const ResourceRenderOptions& options);

    int drawDosResourceIcons(SDL_Renderer* renderer,
                             const std::string& sheetName,
                             size_t spriteIdx,
                             int count,
                             int startX, int startY,
                             int availableWidth,
                             int centerWidth,
                             bool alwaysShowNumbers,
                             float scaleX = 1.0f,
                             float scaleY = 1.0f);

    /**
     * Tile a sprite from a sprite sheet across a target rectangle.
     * @param rect Target rectangle (in virtual 320x200 coordinates).
     * @param spriteSheetFile The sprite sheet filename (e.g. "WOODTILE.SS").
     * @param spriteIndex The index of the sprite to tile.
     */
    void fillTiledRect(const SDL_Rect& rect, const std::string& spriteSheetFile = "WOODTILE.SS", size_t spriteIndex = 0);

    /**
     * Tile a texture across a target rectangle in screen pixel coordinates.
     */
    void fillTiledTexture(SDL_Texture* texture, const SDL_Rect& rect, const SDL_Rect* srcTile = nullptr);
    
    /**
     * Measure text width in screen coordinates.
     * @param text The text to measure.
     * @param fontType Font type to use.
     * @return Width in pixels.
     */
    int measureText(const std::string& text, FontType fontType = FontType::Normal) const;
    
    /**
     * Get line height in screen coordinates.
     * @param fontType Font type to use.
     * @return Height in pixels.
     */
    int getLineHeight(FontType fontType = FontType::Normal) const;
    
    /**
     * Get current screen dimensions.
     */
    void getScreenSize(int& outWidth, int& outHeight) const;
    void getScreenSize(SDL_Renderer* renderer, int& outWidth, int& outHeight) const;
    
    /**
     * Get scale factors from original 320x200 resolution.
     */
    void getScaleFactors(float& outScaleX, float& outScaleY) const;
    void getScaleFactors(SDL_Renderer* renderer, float& outScaleX, float& outScaleY) const;

protected:
    /**
     * Render just the background (clear + picture/tiles).
     * Called by render(), can also be called separately if needed.
     */
    void renderBackground(SDL_Renderer* renderer);

    /**
     * Build a one-time contextual tutorial dialog (@TUTORIALn) if enabled and not yet shown.
     */
    std::unique_ptr<Dialog> createTutorialDialog(
        GameState& state,
        int tutorialId,
        const std::unordered_map<std::string, std::string>& placeholders = {});
    
    ScreenManager* _screenManager = nullptr;
    SDL_Window* _window = nullptr;
    SDL_Renderer* _renderer = nullptr;
    DialogManager* _dialogManager = nullptr;
    DialogRenderer* _dialogRenderer = nullptr;
    LabelManager* _labelManager = nullptr;
    AssetManager* _assetManager = nullptr;
    SoundManager* _soundManager = nullptr;
    ClientConfig* _clientConfig = nullptr;
    OptionRegistry* _optionRegistry = nullptr;
    std::shared_ptr<Colonize::GameData> _gameData;
    std::shared_ptr<FontManager> _fontManager;
    std::shared_ptr<Colonize::Palette> _palette;
    std::shared_ptr<TextCache> _textCache;
    std::string _assetsPath;
    std::string _vsvSavesPath;
    DisplayMetrics _displayMetrics{};
    std::function<void(const ClientConfig&)> _displayConfigCallback;
    
    // Background rendering
    BackgroundType _backgroundType = BackgroundType::None;
    std::string _backgroundFilename;
    size_t _backgroundSpriteIndex = 0;
    std::shared_ptr<const CachedTexture> _backgroundTexture;
    std::shared_ptr<const CachedSpriteSheet> _backgroundSpriteSheet;

    // Modal dialog state
    Dialog* _lastModalDialog = nullptr;
    bool _modalMouseDownReceived = false;
    bool _suppressNextTextInput = false;
};

/**
 * Manages the screen stack and transitions between screens.
 */
class ScreenManager {
public:
    ScreenManager() = default;
    ~ScreenManager() {
        _destroying = true;
        _pendingTransitions.clear();
        while (!_screens.empty()) {
            auto top = std::move(_screens.back());
            _screens.pop_back();
            top.reset();
            _pendingTransitions.clear();
        }
        if (_textInputActive && _window) {
            SDL_StopTextInput();
            _textInputActive = false;
        }
    }
    
    // Non-copyable
    ScreenManager(const ScreenManager&) = delete;
    ScreenManager& operator=(const ScreenManager&) = delete;
    
    /**
     * Set shared resources that all screens will use.
     */
    void setWindow(SDL_Window* window) { _window = window; refreshDisplayMetrics(); }
    SDL_Window* getWindow() const { return _window; }
    void setRenderer(SDL_Renderer* renderer) { _renderer = renderer; refreshDisplayMetrics(); }
    SDL_Renderer* getRenderer() const { return _renderer; }
    void setDialogManager(DialogManager* manager) { _dialogManager = manager; }
    void setDialogRenderer(DialogRenderer* renderer) { _dialogRenderer = renderer; }
    void setLabelManager(LabelManager* manager) { _labelManager = manager; }
    void setFontManager(std::shared_ptr<FontManager> manager) { _fontManager = manager; }
    void setPalette(std::shared_ptr<Colonize::Palette> palette) { _palette = std::move(palette); }
    std::shared_ptr<Colonize::Palette> getPalette() const { return _palette; }
    SDL_Color getColor(uint8_t index) const;
    void setTextCache(std::shared_ptr<TextCache> cache) { _textCache = cache; }
    void setAssetManager(AssetManager* manager) { _assetManager = manager; }
    void setSoundManager(SoundManager* manager) { _soundManager = manager; }
    SoundManager* getSoundManager() const { return _soundManager; }
    void setClientConfig(ClientConfig* config) { _clientConfig = config; refreshDisplayMetrics(); }
    ClientConfig* getClientConfig() const { return _clientConfig; }
    void setOptionRegistry(OptionRegistry* registry) { _optionRegistry = registry; }
    OptionRegistry* getOptionRegistry() const { return _optionRegistry; }
    void setGameData(std::shared_ptr<Colonize::GameData> gameData) { _gameData = std::move(gameData); }
    void setAssetsPath(const std::string& path) { _assetsPath = path; }
    void setVsvSavesPath(const std::string& path) { _vsvSavesPath = path; }
    const std::string& getVsvSavesPath() const { return _vsvSavesPath; }

    // Centralized display metrics & live reconfiguration
    static DisplayMetrics computeDisplayMetrics(int outputW,
                                                int outputH,
                                                int windowW,
                                                int windowH,
                                                int configuredUiScale,
                                                bool crtAspect = false);
    const DisplayMetrics& getDisplayMetrics() const { return _displayMetrics; }
    void refreshDisplayMetrics();
    void applyDisplayConfig();
    void setDisplayConfigCallback(std::function<void(const ClientConfig&)> callback) {
        _displayConfigCallback = std::move(callback);
    }
    bool isScreenWindowed(const Screen& screen) const;
    SDL_Rect getViewportForScreen(const Screen& screen) const;
    float getScaleForScreen(const Screen& screen) const;
    float getScaleXForScreen(const Screen& screen) const;
    float getScaleYForScreen(const Screen& screen) const;
    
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
     * Replace the entire screen stack with a new root screen.
     */
    void setRootScreen(std::unique_ptr<Screen> screen);

    /**
     * Get the current active screen.
     */
    Screen* getCurrentScreen();
    
    /**
     * Check if there are any screens (active or pending).
     */
    bool hasScreens() const { return !_screens.empty() || !_pendingTransitions.empty(); }
    
    /**
     * Apply pending transitions immediately.
     */
    void applyPendingTransitions();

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
    enum class PendingTransition {
        None,
        Push,
        Pop,
        Replace,
        SetRoot
    };

    struct TransitionAction {
        PendingTransition type;
        std::unique_ptr<Screen> screen;
    };

    void configureScreen(Screen* screen);
    void syncTextInputState();
    std::vector<std::unique_ptr<Screen>> _screens;
    std::vector<TransitionAction> _pendingTransitions;
    bool _destroying = false;
    bool _textInputActive = false;

    SDL_Window* _window = nullptr;
    SDL_Renderer* _renderer = nullptr;
    DialogManager* _dialogManager = nullptr;
    DialogRenderer* _dialogRenderer = nullptr;
    LabelManager* _labelManager = nullptr;
    AssetManager* _assetManager = nullptr;
    SoundManager* _soundManager = nullptr;
    ClientConfig* _clientConfig = nullptr;
    OptionRegistry* _optionRegistry = nullptr;
    std::shared_ptr<Colonize::GameData> _gameData;
    std::shared_ptr<FontManager> _fontManager;
    std::shared_ptr<Colonize::Palette> _palette;
    std::shared_ptr<TextCache> _textCache;
    std::string _assetsPath;
    std::string _vsvSavesPath;
    DisplayMetrics _displayMetrics{};
    std::function<void(const ClientConfig&)> _displayConfigCallback;
};

} // namespace Viceroy
