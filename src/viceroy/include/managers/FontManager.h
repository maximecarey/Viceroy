#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include "colonize/Font.h"
#include "colonize/MadsPack.h"
#include "colonize/Palette.h"

namespace Viceroy {

/**
 * Standard font types used in the game.
 */
enum class FontType {
    Normal,     // FONTINTR.FF - Standard dialog text
    Small,      // FONTSMAL.FF - Small text, UI elements
    Tiny,       // FONTTINY.FF - Very small text
    King,       // FONTKING.FF - King's audience text
    NoPalette   // FONT-NP.FF - Font without embedded palette (woodcuts)
};

/**
 * Manages font loading and caching.
 * Provides shared access to game fonts across the application.
 */
class FontManager {
public:
    FontManager() = default;
    ~FontManager() = default;
    
    // Non-copyable, movable
    FontManager(const FontManager&) = delete;
    FontManager& operator=(const FontManager&) = delete;
    FontManager(FontManager&&) = default;
    FontManager& operator=(FontManager&&) = default;
    
    /**
     * Set the assets path for loading fonts.
     * @param path Path to the assets folder.
     */
    void setAssetsPath(const std::string& path);
    
    /**
     * Load all standard game fonts.
     * @return True if at least the normal and small fonts loaded successfully.
     */
    bool loadStandardFonts();
    
    /**
     * Load a specific font by filename.
     * @param filename The font filename (e.g., "FONTINTR.FF").
     * @return True if the font loaded successfully.
     */
    bool loadFont(const std::string& filename);
    
    /**
     * Get a font by type.
     * @param type The font type.
     * @return Pointer to the font, or nullptr if not loaded.
     */
    const Colonize::Font* getFont(FontType type) const;
    
    /**
     * Get a font by filename.
     * @param filename The font filename.
     * @return Pointer to the font, or nullptr if not loaded.
     */
    const Colonize::Font* getFont(const std::string& filename) const;
    
    /**
     * Get the normal (default) font.
     */
    const Colonize::Font* getNormalFont() const { return getFont(FontType::Normal); }
    
    /**
     * Get the small font (FONTSMAL.FF).
     */
    const Colonize::Font* getSmallFont() const { return getFont(FontType::Small); }
    
    /**
     * Get the tiny font (FONTTINY.FF) - used for @smallfont dialogs.
     */
    const Colonize::Font* getTinyFont() const { return getFont(FontType::Tiny); }
    
    /**
     * Set the palette used for font rendering.
     * @param palette The palette to use.
     */
    void setPalette(std::shared_ptr<Colonize::Palette> palette);
    
    /**
     * Load the default palette from assets.
     * @return True if loaded successfully.
     */
    bool loadDefaultPalette();
    
    /**
     * Get the current palette.
     */
    std::shared_ptr<Colonize::Palette> getPalette() const { return _palette; }
    
    /**
     * Check if fonts are loaded and ready.
     */
    bool isReady() const { return _normalFont != nullptr && _smallFont != nullptr; }

private:
    std::string getFullPath(const std::string& filename) const;
    static std::string getFontFilename(FontType type);
    
    std::string _assetsPath;
    
    // Standard fonts (quick access)
    std::unique_ptr<Colonize::Font> _normalFont;
    std::unique_ptr<Colonize::Font> _smallFont;
    std::unique_ptr<Colonize::Font> _tinyFont;
    std::unique_ptr<Colonize::Font> _kingFont;
    std::unique_ptr<Colonize::Font> _noPaletteFont;
    
    // Additional fonts loaded by filename
    std::unordered_map<std::string, std::unique_ptr<Colonize::Font>> _customFonts;
    
    // Shared palette for rendering
    std::shared_ptr<Colonize::Palette> _palette;
};

} // namespace Viceroy
