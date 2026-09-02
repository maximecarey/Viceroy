#include "AssetManager.h"
#include "TextureUtils.h"
#include <fstream>
#include <iostream>

namespace Viceroy {

AssetManager::~AssetManager() {
    clearCache();
}

void AssetManager::initialize(SDL_Renderer* renderer, const std::string& assetsPath) {
    _renderer = renderer;
    _assetsPath = assetsPath;
    
    // Ensure path ends with separator
    if (!_assetsPath.empty() && _assetsPath.back() != '/') {
        _assetsPath += '/';
    }
}

void AssetManager::setDefaultPalette(std::shared_ptr<Colonize::Palette> palette) {
    _defaultPalette = palette;
}

std::string AssetManager::getFullPath(const std::string& filename) const {
    return _assetsPath + filename;
}

std::shared_ptr<const CachedTexture> AssetManager::loadPicture(const std::string& filename) {
    // Check if already loaded
    auto it = _pictures.find(filename);
    if (it != _pictures.end()) {
        return it->second;
    }
    
    if (!_renderer) {
        std::cerr << "AssetManager: Renderer not initialized" << std::endl;
        return nullptr;
    }
    
    std::string fullPath = getFullPath(filename);
    std::ifstream file(fullPath, std::ios::binary);
    if (!file) {
        std::cerr << "AssetManager: Could not open " << fullPath << std::endl;
        return nullptr;
    }
    
    try {
        Colonize::MadsPack pack(file);
        Colonize::Picture picture(pack);
        
        int width = picture.getWidth();
        int height = picture.getHeight();
        const auto& pixels = picture.getPixels();
        
        // Get palette (prefer embedded, fall back to default)
        const Colonize::Palette* palette = nullptr;
        if (picture.hasPalette()) {
            palette = &picture.getPalette();
        } else if (_defaultPalette) {
            palette = _defaultPalette.get();
        }
        
        if (!palette) {
            std::cerr << "AssetManager: No palette available for " << filename << std::endl;
            return nullptr;
        }
        
        // Create true RGB texture (converted from indexed at load time)
        bool useTrans = (filename == "OPENBORD.PIK");
        SDL_Texture* texture = SDLUtil::createTextureFromIndexedPixels(
            _renderer, pixels, width, height, *palette, 0, useTrans
        );
        if (!texture) {
            return nullptr;
        }
        
        // Cache it
        auto cached = std::make_shared<CachedTexture>();
        cached->texture = texture;
        cached->width = width;
        cached->height = height;
        
        _pictures[filename] = cached;
        return cached;
        
    } catch (const std::exception& e) {
        std::cerr << "AssetManager: Error loading " << filename << ": " << e.what() << std::endl;
        return nullptr;
    }
}

std::shared_ptr<const CachedSpriteSheet> AssetManager::loadSpriteSheet(const std::string& filename) {
    // Check if already loaded
    auto it = _spriteSheets.find(filename);
    if (it != _spriteSheets.end()) {
        return it->second;
    }
    
    if (!_renderer) {
        std::cerr << "AssetManager: Renderer not initialized" << std::endl;
        return nullptr;
    }
    
    std::string fullPath = getFullPath(filename);
    std::ifstream file(fullPath, std::ios::binary);
    if (!file) {
        std::cerr << "AssetManager: Could not open " << fullPath << std::endl;
        return nullptr;
    }
    
    try {
        Colonize::MadsPack pack(file);
        auto spriteSheetData = std::make_shared<Colonize::SpriteSheet>(pack);
        
        // Get palette (prefer embedded, fall back to default)
        const Colonize::Palette* palette = nullptr;
        if (spriteSheetData->hasPalette()) {
            palette = &spriteSheetData->getPalette();
        } else if (_defaultPalette) {
            palette = _defaultPalette.get();
        }
        
        if (!palette) {
            std::cerr << "AssetManager: No palette available for " << filename << std::endl;
            return nullptr;
        }
        
        // Create textures for each sprite
        auto cached = std::make_shared<CachedSpriteSheet>();
        cached->data = spriteSheetData;
        cached->sprites.reserve(spriteSheetData->getSpriteCount());
        const bool transparentGray = (filename != "TERRAIN.SS" && filename != "WOODTILE.SS" && filename != "WOODFRAM.SS");
        for (size_t i = 0; i < spriteSheetData->getSpriteCount(); ++i) {
            const auto& sprite = spriteSheetData->getSprite(i);
            int width = sprite.getWidth();
            int height = sprite.getHeight();
            const auto& pixels = sprite.getPixels();
            
            // Create RGB texture with transparent gray/255 mask (index 0 is opaque black)
            SDL_Texture* texture = SDLUtil::createTextureFromIndexedPixels(
                _renderer, pixels, width, height, *palette, 0, false, transparentGray
            );
            CachedTexture spriteTexture;
            spriteTexture.texture = texture;
            spriteTexture.width = width;
            spriteTexture.height = height;
            cached->sprites.push_back(std::move(spriteTexture));
        }
        
        _spriteSheets[filename] = cached;
        return cached;
        
    } catch (const std::exception& e) {
        std::cerr << "AssetManager: Error loading " << filename << ": " << e.what() << std::endl;
        return nullptr;
    }
}

std::shared_ptr<const CachedTexture> AssetManager::getPicture(const std::string& filename) const {
    auto it = _pictures.find(filename);
    return it != _pictures.end() ? it->second : nullptr;
}

std::shared_ptr<const CachedSpriteSheet> AssetManager::getSpriteSheet(const std::string& filename) const {
    auto it = _spriteSheets.find(filename);
    return it != _spriteSheets.end() ? it->second : nullptr;
}

void AssetManager::unloadPicture(const std::string& filename) {
    _pictures.erase(filename);
}

void AssetManager::unloadSpriteSheet(const std::string& filename) {
    _spriteSheets.erase(filename);
}

void AssetManager::clearCache() {
    _pictures.clear();
    _spriteSheets.clear();
}

} // namespace Viceroy
