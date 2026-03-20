#pragma once

#include <string>
#include <unordered_map>
#include <SDL2/SDL.h>
#include "FontManager.h"

namespace Viceroy {

/**
 * Cached entry for a rendered text string.
 * Stores the pre-rendered texture and its dimensions.
 */
struct CachedTextEntry {
    SDL_Texture* texture = nullptr;
    int width = 0;
    int height = 0;
    
    ~CachedTextEntry() {
        if (texture) {
            SDL_DestroyTexture(texture);
        }
    }
    
    // Non-copyable, movable
    CachedTextEntry() = default;
    CachedTextEntry(const CachedTextEntry&) = delete;
    CachedTextEntry& operator=(const CachedTextEntry&) = delete;
    CachedTextEntry(CachedTextEntry&& other) noexcept
        : texture(other.texture), width(other.width), height(other.height) {
        other.texture = nullptr;
    }
    CachedTextEntry& operator=(CachedTextEntry&& other) noexcept {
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
 * Global text rendering cache.
 * 
 * Pre-renders text strings into SDL textures and caches them by a composite
 * key of (text, color, fontType, scaleX, scaleY). Shared across all screens
 * via std::shared_ptr to avoid re-rasterizing identical text every frame.
 * 
 * Must be invalidated on window resize since scale factors change.
 */
class TextCache {
public:
    TextCache() = default;
    ~TextCache() = default;
    
    // Non-copyable
    TextCache(const TextCache&) = delete;
    TextCache& operator=(const TextCache&) = delete;
    
    /**
     * Look up a cached text entry.
     * @return Pointer to the cached entry, or nullptr on cache miss.
     */
    const CachedTextEntry* find(const std::string& text, SDL_Color color,
                                FontType fontType, float scaleX, float scaleY) const;
    
    /**
     * Store a rendered text entry in the cache.
     * Takes ownership of the texture.
     */
    void store(const std::string& text, SDL_Color color,
               FontType fontType, float scaleX, float scaleY,
               CachedTextEntry entry);
    
    /**
     * Clear all cached entries. Call on window resize.
     */
    void clear();
    
    /**
     * Get the number of cached entries.
     */
    size_t size() const { return _cache.size(); }

private:
    /**
     * Build a cache key from the text parameters.
     */
    static std::string makeKey(const std::string& text, SDL_Color color,
                               FontType fontType, float scaleX, float scaleY);
    
    std::unordered_map<std::string, CachedTextEntry> _cache;
};

} // namespace Viceroy
