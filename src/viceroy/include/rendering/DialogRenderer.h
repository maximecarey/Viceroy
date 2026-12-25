#pragma once

#include <SDL2/SDL.h>
#include <memory>
#include <string>
#include <unordered_map>
#include "Dialog.h"
#include "FontManager.h"
#include "PaletteConstants.h"
#include "RenderUtils.h"
#include "rendering/UnitRenderer.h"
#include "rendering/WindowFrameRenderer.h"
#include "colonize/Font.h"
#include "colonize/Palette.h"

namespace Colonize {
class GameData;
}

namespace Viceroy {

// Forward declarations
class AssetManager;

/**
 * Color scheme for dialog rendering.
 * Colors dynamically populated from active Palette using PaletteIndex constants.
 */
struct DialogColors {
    SDL_Color background = {0x00, 0x00, 0x00, 0x00};      // Transparent (no background)
    SDL_Color border = {80, 44, 32, 0xFF};                // Mid brown border ring (Index 136)
    SDL_Color borderHighlight = {121, 72, 52, 0xFF};      // Inner bevel highlight (Index 128)
    SDL_Color borderShadow = {60, 32, 24, 0xFF};          // Inner bevel shadow (Index 138)
    SDL_Color text = {85, 149, 52, 0xFF};                 // Green text (Index 68)
    SDL_Color textDisabled = {93, 101, 52, 0xFF};         // Muted/disabled option text (Index 78)
    SDL_Color textHighlight = {121, 72, 52, 0xFF};        // Font highlight (Index 128)
    SDL_Color emphasis = {206, 149, 52, 0xFF};            // Golden emphasis (Index 80)
    SDL_Color emphasisHighlight = {121, 72, 52, 0xFF};    // Golden emphasis font highlight (Index 128)
    SDL_Color hotkey = {206, 149, 52, 0xFF};              // Golden hotkey (Index 80)
    SDL_Color hotkeyHighlight = {121, 72, 52, 0xFF};      // Hotkey highlight (Index 128)
    SDL_Color fontShadow = {0x00, 0x00, 0x00, 0xFF};      // Font shadow black (Index 0)
    SDL_Color selected = {60, 32, 24, 0xFF};              // Dark brown selection bar (Index 138)
    SDL_Color selectedText = {0xFF, 0xFF, 0xFF, 0xFF};    // White text on selection (Index 15)
    SDL_Color checkbox = {206, 149, 52, 0xFF};            // Golden checkbox (Index 80)
    SDL_Color checkboxFill = {206, 149, 52, 0xFF};        // Golden checkbox fill (Index 80)
};

/**
 * Cached texture for a rendered character.
 */
struct CharacterTexture {
    SDL_Texture* texture = nullptr;
    int width = 0;       // Actual texture width (includes shadow)
    int height = 0;
    int charWidth = 0;   // Logical character width for spacing
};

/**
 * Renders dialogs using SDL2.
 */
class DialogRenderer {
public:
    /**
     * Create a dialog renderer.
     * @param renderer The SDL renderer to use.
     * @param screenWidth The screen width for centering.
     * @param screenHeight The screen height for centering.
     */
    DialogRenderer(SDL_Renderer* renderer, int screenWidth, int screenHeight);
    ~DialogRenderer();
    
    // Non-copyable
    DialogRenderer(const DialogRenderer&) = delete;
    DialogRenderer& operator=(const DialogRenderer&) = delete;
    
    /**
     * Set the font manager to use for text rendering.
     * @param fontManager Shared pointer to the font manager.
     */
    void setFontManager(std::shared_ptr<FontManager> fontManager);

    /**
     * Set the global palette used by UI rendering.
     */
    void setPalette(std::shared_ptr<Colonize::Palette> palette);

    /**
     * Update all dialog colors from the active palette.
     */
    void updateColorsFromPalette();
    
    /**
     * Set the asset manager for loading background textures.
     * @param assetManager Pointer to the asset manager.
     */
    void setAssetManager(AssetManager* assetManager);

    /**
     * Set the game data for resolving unit/country names and order glyphs.
     */
    void setGameData(const Colonize::GameData* gameData) { _gameData = gameData; }
    const Colonize::GameData* getGameData() const { return _gameData; }
    
    /**
     * Update screen dimensions (e.g., on window resize).
     * This recalculates the scaling factors.
     */
    void setScreenSize(int width, int height);

    /**
     * Update viewport dimensions and optional uniform UI scale override (0 = Auto).
     */
    void setViewportSize(int width, int height, float uiScale = 0.0f);

    /**
     * Update viewport dimensions with explicit horizontal and vertical scale factors (e.g., CRT 4:3).
     */
    void setViewportSize(int width, int height, float scaleX, float scaleY);
    
    /**
     * Get the current scale factors.
     */
    float getScaleX() const { return _scaleX; }
    float getScaleY() const { return _scaleY; }
    
    /**
     * Render a dialog to the screen.
     * @param dialog The dialog to render.
     * @param showFrame Whether to render the dialog frame (background and border). Set to false for just text and options.
     */
    void renderDialog(const Dialog& dialog, bool showFrame = true);

    /**
     * Return the option index at the given screen coordinate, if any.
     */
    std::optional<int> getOptionIndexAtPoint(const Dialog& dialog, int screenX, int screenY) const;

    /**
     * Return the option index whose "..." browse button contains the given screen coordinate, if any.
     */
    std::optional<int> getInputBrowseButtonOptionAtPoint(const Dialog& dialog, int screenX, int screenY) const;

    /**
     * Return the dropdown popup choice index at the given screen coordinate, if a dropdown is open.
     */
    std::optional<int> getDropdownChoiceAtPoint(const Dialog& dialog, int screenX, int screenY) const;

    /**
     * Return whether the given screen coordinate lies inside the active dropdown popup menu.
     */
    bool isPointInOpenDropdown(const Dialog& dialog, int screenX, int screenY) const;

    /**
     * Return whether the given screen coordinate lies within the dialog bounds (including any open dropdown).
     */
    bool isPointInDialog(const Dialog& dialog, int screenX, int screenY) const;
    
    /**
     * Set custom colors for rendering.
     */
    void setColors(const DialogColors& colors) { _colors = colors; }
    
    /**
     * Get the current color scheme.
     */
    const DialogColors& getColors() const { return _colors; }
    
    /**
     * Check if the renderer is ready (has fonts loaded).
     */
    bool isReady() const { return _fontManager && _fontManager->isReady(); }
    
    struct DialogLayout {
        int dialogX = 0;
        int dialogY = 0;
        int dialogWidth = 0;
        int dialogHeight = 0;
        int contentOrigWidth = 0;
        int contentX = 0;
        int contentY = 0;
        int contentWidth = 0;
        int menuX = 0;
        int menuWidth = 0;
        int scaledFontHeight = 0;
        int scaledLineSpacing = 0;
        int scaledOptionSpacing = 0;
        int portraitX = 0;
        int portraitY = 0;
        int portraitWidth = 0;
        int portraitHeight = 0;
        bool hasPortrait = false;
        int sidebarIconX = 0;
        int sidebarOrigWidth = 0;
        int firstVisibleOption = 0;
        int visibleOptionCount = 0;
        bool isOptionListScrollable = false;
        int scrollIndicatorOrigHeight = 0;
    };

    DialogLayout calculateDialogLayout(const Dialog& dialog, const Colonize::Font& font) const;
    int calculateTextWidth(const std::string& text, const Colonize::Font& font) const;
    std::vector<Colonize::FormattedText> wrapFormattedLines(
        const std::vector<Colonize::FormattedText>& lines,
        int maxWidth,
        const Colonize::Font& font) const;

private:

    // Text rendering
    void renderText(const std::string& text, int x, int y, 
                    const Colonize::Font& font, SDL_Color color,
                    TextAlign align = TextAlign::Left,
                    const SDL_Color* hotkeyColor = nullptr);
    SDL_Color getFontHighlightColor(SDL_Color color) const;
    SDL_Color getFontShadowColor(SDL_Color color) const;
    
    void renderFormattedLine(const Colonize::FormattedText& line, int x, int y,
                             int maxWidth, const Colonize::Font& font);
    
    // Character rendering
    const CharacterTexture* getCharTextureInfo(char c, const Colonize::Font& font, SDL_Color color,
                                               const SDL_Color* overrideHighlight = nullptr);
    void clearCharCache();
    
    // Dialog box rendering
    void renderDialogBox(int x, int y, int width, int height);
    void renderBorder(int x, int y, int width, int height, int thickness);
    
    // Option rendering
    void renderOption(const DialogOption& option, int x, int y, int width,
                      bool selected, bool isCheckbox, const Colonize::Font& font,
                      bool isOpenDropdown = false);

    struct DropdownPopupLayout {
        SDL_Rect popupRect{};
        std::vector<SDL_Rect> itemRects;
    };

    SDL_Rect calculateDropdownBoxRect(const DialogOption& option,
                                      const SDL_Rect& optionRect,
                                      const Colonize::Font& font) const;
    SDL_Rect calculateInputBrowseButtonRect(const DialogOption& option,
                                            const SDL_Rect& optionRect,
                                            const Colonize::Font& font) const;
    DropdownPopupLayout calculateDropdownPopupLayout(const Dialog& dialog,
                                                     const Colonize::Font& font,
                                                     const DialogLayout& layout) const;
    void renderDropdownPopup(const Dialog& dialog,
                             const Colonize::Font& font,
                             const DialogLayout& layout);
    
    struct SidebarMetrics {
        bool hasIcons = false;
        int maxIconWidth = 0;
        int iconColShift = 0;
        int iconColHeight = 0;
    };

    // Calculate dimensions
    SidebarMetrics calculateSidebarMetrics(const Dialog& dialog) const;
    int calculateDialogHeight(const Dialog& dialog, int width) const;
    const Colonize::Font& getDialogFont(const Dialog& dialog) const;
    std::vector<DialogOption> getRenderableOptions(const Dialog& dialog) const;
    std::vector<SDL_Rect> calculateOptionRects(const Dialog& dialog, const Colonize::Font& font,
                                               const DialogLayout& layout) const;
    void applyViewportSize(int width, int height, float scaleX, float scaleY);
    void updateScreenDimensions() const;

    SDL_Renderer* _renderer;
    int _screenWidth;
    int _screenHeight;
    
    // Font manager (shared)
    std::shared_ptr<FontManager> _fontManager;
    std::shared_ptr<Colonize::Palette> _palette;
    
    // Asset manager for loading textures
    AssetManager* _assetManager = nullptr;
    const Colonize::GameData* _gameData = nullptr;
    
    // Unit renderer service
    mutable UnitRenderer _unitRenderer;
    
    // Character texture cache: key is (char, fontPtr, colorRGBA)
    std::unordered_map<uint64_t, CharacterTexture> _charCache;

    // Fallback wall-clock tracking for animated KING.SS/KING2.SS portraits
    // when rendered outside a screen calling Dialog::updatePortraitAnimation().
    mutable uint64_t _trackedKingDialogId = 0;
    mutable uint32_t _trackedKingStartTicks = 0;
    
    // Colors
    DialogColors _colors;
    
    // Scaling helpers
    int scaleX(int value) const { return static_cast<int>(value * _scaleX); }
    int scaleY(int value) const { return static_cast<int>(value * _scaleY); }
    int scaleFont(int value) const { return static_cast<int>(value * std::min(_scaleX, _scaleY)); }
    
    float _uiScaleOverride = 0.0f;
    float _uiScaleYOverride = 0.0f;
    float _scaleX = 1.0f;
    float _scaleY = 1.0f;
    bool _hasExplicitViewport = false;
    
    // Original game resolution
    static constexpr int ORIGINAL_WIDTH = 320;
    static constexpr int ORIGINAL_HEIGHT = 200;
    
    // Constants (in original resolution units)
    static constexpr int BORDER_SIZE = 3;       // 3 pixel border (black, brown, bevel)
    static constexpr int TEXT_MARGIN = 3;       // 3 pixel spacing from inner ridge for main text
    static constexpr int MENU_MARGIN = 1;       // 1 pixel spacing from inner ridge for menu section
    static constexpr int MENU_HIGHLIGHT_PAD = 1; // 1 pixel padding above text in highlight
    static constexpr int MENU_TEXT_INDENT = 5;  // 5 pixel indent for menu item text
    static constexpr int TEXT_TO_MENU_SPACING = 4;  // 4 pixel gap between text and menu
    static constexpr int TEXT_PADDING = BORDER_SIZE + TEXT_MARGIN;  // Total padding for text section
    static constexpr int MENU_PADDING = BORDER_SIZE + MENU_MARGIN;  // Total padding for menu section
    static constexpr int PADDING = TEXT_PADDING;  // Default padding (for backward compat)
    static constexpr int LINE_SPACING = 2;
    static constexpr int OPTION_SPACING = 3;
    static constexpr int BORDER_THICKNESS = 4;  // Thicker for visible beveled wood effect
    static constexpr int CHECKBOX_SIZE = 7;
    static constexpr int CHECKBOX_INDENT = 0;
    static constexpr int CHECKBOX_MARGIN = 3;
    static constexpr int SIDEBAR_ICON_LEFT_OFFSET = 2;
    static constexpr int SIDEBAR_ICON_GAP = 5;
    static constexpr int SIDEBAR_ICON_SPACING = 4;
    static constexpr int DEFAULT_WIDTH = 190;
};

} // namespace Viceroy
