#include "AssetManager.h"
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

const CachedTexture* AssetManager::loadPicture(const std::string& filename) {
    // Check if already loaded
    auto it = _pictures.find(filename);
    if (it != _pictures.end()) {
        return &it->second;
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
        SDL_Texture* texture = createTextureFromPixels(pixels, width, height, *palette);
        if (!texture) {
            return nullptr;
        }
        
        // Cache it
        CachedTexture cached;
        cached.texture = texture;
        cached.width = width;
        cached.height = height;
        
        auto result = _pictures.emplace(filename, std::move(cached));
        return &result.first->second;
        
    } catch (const std::exception& e) {
        std::cerr << "AssetManager: Error loading " << filename << ": " << e.what() << std::endl;
        return nullptr;
    }
}

const CachedSpriteSheet* AssetManager::loadSpriteSheet(const std::string& filename) {
    // Check if already loaded
    auto it = _spriteSheets.find(filename);
    if (it != _spriteSheets.end()) {
        return &it->second;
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
        Colonize::SpriteSheet spriteSheet(pack);
        
        // Get palette (prefer embedded, fall back to default)
        const Colonize::Palette* palette = nullptr;
        if (spriteSheet.hasPalette()) {
            palette = &spriteSheet.getPalette();
        } else if (_defaultPalette) {
            palette = _defaultPalette.get();
        }
        
        if (!palette) {
            std::cerr << "AssetManager: No palette available for " << filename << std::endl;
            return nullptr;
        }
        
        // Create textures for each sprite
        CachedSpriteSheet cached;
        cached.sprites.reserve(spriteSheet.getSpriteCount());
        const bool transparentGray = filename == "PHYS0.SS";
        
        for (size_t i = 0; i < spriteSheet.getSpriteCount(); ++i) {
            const auto& sprite = spriteSheet.getSprite(i);
            int width = sprite.getWidth();
            int height = sprite.getHeight();
            const auto& pixels = sprite.getPixels();
            
            // Create true RGB texture with transparency (index 0 is transparent)
            SDL_Texture* texture = createTextureFromPixels(
                pixels, width, height, *palette, 0, true, transparentGray
            );
            
            CachedTexture spriteTexture;
            spriteTexture.texture = texture;
            spriteTexture.width = width;
            spriteTexture.height = height;
            cached.sprites.push_back(std::move(spriteTexture));
        }
        
        auto result = _spriteSheets.emplace(filename, std::move(cached));
        return &result.first->second;
        
    } catch (const std::exception& e) {
        std::cerr << "AssetManager: Error loading " << filename << ": " << e.what() << std::endl;
        return nullptr;
    }
}

const CachedTexture* AssetManager::getPicture(const std::string& filename) const {
    auto it = _pictures.find(filename);
    return it != _pictures.end() ? &it->second : nullptr;
}

const CachedSpriteSheet* AssetManager::getSpriteSheet(const std::string& filename) const {
    auto it = _spriteSheets.find(filename);
    return it != _spriteSheets.end() ? &it->second : nullptr;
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

SDL_Texture* AssetManager::createTextureFromPixels(
    const std::vector<uint8_t>& pixels,
    int width, int height,
    const Colonize::Palette& palette,
    uint8_t transparentIndex,
    bool useTransparency,
    bool transparentGray
) {
    if (width <= 0 || height <= 0 || pixels.empty()) {
        return nullptr;
    }
    
    // Create RGBA pixel data
    std::vector<uint32_t> rgbaPixels(width * height);
    
    for (size_t i = 0; i < pixels.size() && i < rgbaPixels.size(); ++i) {
        uint8_t colorIndex = pixels[i];
        auto [r, g, b] = palette.getColor(colorIndex);
        
        if (useTransparency && (
                colorIndex == transparentIndex ||
                (transparentGray && (colorIndex == 255 || (r == 129 && g == 129 && b == 129)))
            )) {
            // Fully transparent
            rgbaPixels[i] = 0;
        } else {
            // SDL_PIXELFORMAT_RGBA8888: 0xRRGGBBAA
            rgbaPixels[i] = (r << 24) | (g << 16) | (b << 8) | 255u;
        }
    }
    
    // Create SDL texture
    SDL_Texture* texture = SDL_CreateTexture(
        _renderer,
        SDL_PIXELFORMAT_RGBA8888,
        SDL_TEXTUREACCESS_STATIC,
        width, height
    );
    
    if (texture) {
        SDL_UpdateTexture(texture, nullptr, rgbaPixels.data(), width * sizeof(uint32_t));
        
        if (useTransparency) {
            SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        }
    }
    
    return texture;
}

} // namespace Viceroy
