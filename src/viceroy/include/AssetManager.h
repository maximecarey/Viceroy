#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <SDL2/SDL.h>
#include "colonize/Picture.h"
#include "colonize/SpriteSheet.h"
#include "colonize/Palette.h"
#include "colonize/MadsPack.h"

namespace Viceroy {

/**
 * Cached texture with metadata.
 */
struct CachedTexture {
    SDL_Texture* texture = nullptr;
    int width = 0;
    int height = 0;
    
    ~CachedTexture() {
        if (texture) {
            SDL_DestroyTexture(texture);
        }
    }
    
    // Non-copyable, movable
    CachedTexture() = default;
    CachedTexture(const CachedTexture&) = delete;
    CachedTexture& operator=(const CachedTexture&) = delete;
    CachedTexture(CachedTexture&& other) noexcept 
        : texture(other.texture), width(other.width), height(other.height) {
        other.texture = nullptr;
    }
    CachedTexture& operator=(CachedTexture&& other) noexcept {
        if (this != &other) {
            if (texture) SDL_DestroyTexture(texture);
            texture = other.texture;
            width = other.width;
            height = other.height;
            other.texture = nullptr;
        }
        return *this;
    }
};

/**
 * Cached sprite sheet with individual sprite textures.
 */
struct CachedSpriteSheet {
    std::vector<CachedTexture> sprites;
    
    SDL_Texture* getSprite(size_t index) const {
        return index < sprites.size() ? sprites[index].texture : nullptr;
    }
    
    size_t getSpriteCount() const { return sprites.size(); }
};

/**
 * Manages loading and caching of game assets.
 * Provides centralized access to textures, sprites, and other resources.
 */
class AssetManager {
public:
    AssetManager() = default;
    ~AssetManager();
    
    // Non-copyable
    AssetManager(const AssetManager&) = delete;
    AssetManager& operator=(const AssetManager&) = delete;
    
    /**
     * Initialize the asset manager.
     * @param renderer The SDL renderer for creating textures.
     * @param assetsPath Path to the assets folder.
     */
    void initialize(SDL_Renderer* renderer, const std::string& assetsPath);
    
    /**
     * Set the default palette for assets without embedded palettes.
     * Assets are converted to true RGB textures at load time using either
     * their embedded palette or this fallback palette.
     * @param palette The palette to use as fallback.
     */
    void setDefaultPalette(std::shared_ptr<Colonize::Palette> palette);
    
    /**
     * Get the default palette.
     */
    std::shared_ptr<Colonize::Palette> getDefaultPalette() const { return _defaultPalette; }
    
    /**
     * Load a picture file (.PIK) as a texture.
     * @param filename The picture filename (e.g., "OPENMENU.PIK").
     * @return Pointer to the cached texture, or nullptr if loading failed.
     */
    const CachedTexture* loadPicture(const std::string& filename);
    
    /**
     * Load a sprite sheet file (.SS).
     * @param filename The sprite sheet filename (e.g., "CURSOR.SS").
     * @return Pointer to the cached sprite sheet, or nullptr if loading failed.
     */
    const CachedSpriteSheet* loadSpriteSheet(const std::string& filename);
    
    /**
     * Get a previously loaded picture texture.
     * @param filename The picture filename.
     * @return Pointer to the cached texture, or nullptr if not loaded.
     */
    const CachedTexture* getPicture(const std::string& filename) const;
    
    /**
     * Get a previously loaded sprite sheet.
     * @param filename The sprite sheet filename.
     * @return Pointer to the cached sprite sheet, or nullptr if not loaded.
     */
    const CachedSpriteSheet* getSpriteSheet(const std::string& filename) const;
    
    /**
     * Unload a specific picture from cache.
     */
    void unloadPicture(const std::string& filename);
    
    /**
     * Unload a specific sprite sheet from cache.
     */
    void unloadSpriteSheet(const std::string& filename);
    
    /**
     * Clear all cached assets.
     */
    void clearCache();
    
    /**
     * Get the full path for an asset filename.
     */
    std::string getFullPath(const std::string& filename) const;

private:
    // Create SDL texture from indexed pixels and palette
    SDL_Texture* createTextureFromPixels(
        const std::vector<uint8_t>& pixels,
        int width, int height,
        const Colonize::Palette& palette,
        uint8_t transparentIndex = 0,
        bool useTransparency = false,
        bool transparentGray = false
    );
    
    SDL_Renderer* _renderer = nullptr;
    std::string _assetsPath;
    std::shared_ptr<Colonize::Palette> _defaultPalette;
    
    // Cached assets
    std::unordered_map<std::string, CachedTexture> _pictures;
    std::unordered_map<std::string, CachedSpriteSheet> _spriteSheets;
};

} // namespace Viceroy
