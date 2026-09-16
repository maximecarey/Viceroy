#include "FontManager.h"
#include <fstream>

namespace Viceroy {

void FontManager::setAssetsPath(const std::string& path) {
    _assetsPath = path;
    // Ensure path ends with separator
    if (!_assetsPath.empty() && _assetsPath.back() != '/') {
        _assetsPath += '/';
    }
}

std::string FontManager::getFullPath(const std::string& filename) const {
    return _assetsPath + filename;
}

std::string FontManager::getFontFilename(FontType type) {
    switch (type) {
        case FontType::Normal:    return "FONTINTR.FF";
        case FontType::Small:     return "FONTSMAL.FF";
        case FontType::Tiny:      return "FONTTINY.FF";
        case FontType::King:      return "FONTKING.FF";
        case FontType::NoPalette: return "FONT-NP.FF";
        default:                  return "";
    }
}

bool FontManager::loadStandardFonts() {
    bool success = true;
    
    // Load normal font (required)
    if (!loadFont(getFontFilename(FontType::Normal))) {
        success = false;
    }
    
    // Load small font (required)
    if (!loadFont(getFontFilename(FontType::Small))) {
        success = false;
    }
    
    // Load optional fonts (don't fail if missing)
    loadFont(getFontFilename(FontType::Tiny));
    loadFont(getFontFilename(FontType::King));
    loadFont(getFontFilename(FontType::NoPalette));
    
    return success;
}

bool FontManager::loadFont(const std::string& filename) {
    std::string fullPath = getFullPath(filename);
    
    std::ifstream file(fullPath, std::ios::binary);
    if (!file) {
        return false;
    }
    
    try {
        auto pack = std::make_unique<Colonize::MadsPack>(file);
        auto font = std::make_unique<Colonize::Font>(*pack);
        
        // Store in the appropriate slot based on filename
        if (filename == getFontFilename(FontType::Normal)) {
            _normalFont = std::move(font);
        } else if (filename == getFontFilename(FontType::Small)) {
            _smallFont = std::move(font);
        } else if (filename == getFontFilename(FontType::Tiny)) {
            _tinyFont = std::move(font);
        } else if (filename == getFontFilename(FontType::King)) {
            _kingFont = std::move(font);
        } else if (filename == getFontFilename(FontType::NoPalette)) {
            _noPaletteFont = std::move(font);
        } else {
            // Custom font - store in map
            _customFonts[filename] = std::move(font);
        }
        
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

const Colonize::Font* FontManager::getFont(FontType type) const {
    switch (type) {
        case FontType::Normal:    return _normalFont.get();
        case FontType::Small:     return _smallFont.get();
        case FontType::Tiny:      return _tinyFont.get();
        case FontType::King:      return _kingFont.get();
        case FontType::NoPalette: return _noPaletteFont.get();
        default:                  return nullptr;
    }
}

const Colonize::Font* FontManager::getFont(const std::string& filename) const {
    // Check standard fonts first
    if (filename == getFontFilename(FontType::Normal)) return _normalFont.get();
    if (filename == getFontFilename(FontType::Small)) return _smallFont.get();
    if (filename == getFontFilename(FontType::Tiny)) return _tinyFont.get();
    if (filename == getFontFilename(FontType::King)) return _kingFont.get();
    if (filename == getFontFilename(FontType::NoPalette)) return _noPaletteFont.get();
    
    // Check custom fonts
    auto it = _customFonts.find(filename);
    if (it != _customFonts.end()) {
        return it->second.get();
    }
    
    return nullptr;
}

void FontManager::setPalette(std::shared_ptr<Colonize::Palette> palette) {
    _palette = std::move(palette);
}

bool FontManager::loadDefaultPalette() {
    std::string fullPath = getFullPath("VICEROY.PAL");
    
    std::ifstream file(fullPath, std::ios::binary);
    if (!file) {
        return false;
    }
    
    try {
        _palette = std::make_shared<Colonize::Palette>(file);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

} // namespace Viceroy
