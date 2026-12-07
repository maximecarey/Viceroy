#pragma once

#include <string>
#include <string_view>
#include <map>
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

struct TextCacheKey {
    std::string text;
    uint32_t colorRGBA = 0;
    uint32_t highlightRGBA = 0;
    uint32_t shadowRGBA = 0;
    FontType fontType = FontType::Normal;
    int16_t scaleX100 = 0;
    int16_t scaleY100 = 0;

    bool operator==(const TextCacheKey& other) const {
        return colorRGBA == other.colorRGBA &&
               highlightRGBA == other.highlightRGBA &&
               shadowRGBA == other.shadowRGBA &&
               fontType == other.fontType &&
               scaleX100 == other.scaleX100 &&
               scaleY100 == other.scaleY100 &&
               text == other.text;
    }
};

struct TextCacheKeyView {
    std::string_view text;
    uint32_t colorRGBA = 0;
    uint32_t highlightRGBA = 0;
    uint32_t shadowRGBA = 0;
    FontType fontType = FontType::Normal;
    int16_t scaleX100 = 0;
    int16_t scaleY100 = 0;
};

struct TextCacheKeyLess {
    using is_transparent = void;

    bool operator()(const TextCacheKey& a, const TextCacheKey& b) const {
        if (a.colorRGBA != b.colorRGBA) return a.colorRGBA < b.colorRGBA;
        if (a.highlightRGBA != b.highlightRGBA) return a.highlightRGBA < b.highlightRGBA;
        if (a.shadowRGBA != b.shadowRGBA) return a.shadowRGBA < b.shadowRGBA;
        if (a.fontType != b.fontType) return a.fontType < b.fontType;
        if (a.scaleX100 != b.scaleX100) return a.scaleX100 < b.scaleX100;
        if (a.scaleY100 != b.scaleY100) return a.scaleY100 < b.scaleY100;
        return a.text < b.text;
    }

    bool operator()(const TextCacheKey& a, const TextCacheKeyView& b) const {
        if (a.colorRGBA != b.colorRGBA) return a.colorRGBA < b.colorRGBA;
        if (a.highlightRGBA != b.highlightRGBA) return a.highlightRGBA < b.highlightRGBA;
        if (a.shadowRGBA != b.shadowRGBA) return a.shadowRGBA < b.shadowRGBA;
        if (a.fontType != b.fontType) return a.fontType < b.fontType;
        if (a.scaleX100 != b.scaleX100) return a.scaleX100 < b.scaleX100;
        if (a.scaleY100 != b.scaleY100) return a.scaleY100 < b.scaleY100;
        return a.text < b.text;
    }

    bool operator()(const TextCacheKeyView& a, const TextCacheKey& b) const {
        if (a.colorRGBA != b.colorRGBA) return a.colorRGBA < b.colorRGBA;
        if (a.highlightRGBA != b.highlightRGBA) return a.highlightRGBA < b.highlightRGBA;
        if (a.shadowRGBA != b.shadowRGBA) return a.shadowRGBA < b.shadowRGBA;
        if (a.fontType != b.fontType) return a.fontType < b.fontType;
        if (a.scaleX100 != b.scaleX100) return a.scaleX100 < b.scaleX100;
        if (a.scaleY100 != b.scaleY100) return a.scaleY100 < b.scaleY100;
        return a.text < b.text;
    }
};

/**
 * Global text rendering cache.
 * 
 * Pre-renders text strings into SDL textures and caches them by a composite
 * key of (text, color, highlightColor, shadowColor, fontType, scaleX, scaleY).
 * Shared across all screens via std::shared_ptr to avoid re-rasterizing identical text every frame.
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
     * Look up a cached text entry using zero-allocation transparent string_view.
     * @return Pointer to the cached entry, or nullptr on cache miss.
     */
    const CachedTextEntry* find(std::string_view text, SDL_Color color,
                                FontType fontType, float scaleX, float scaleY,
                                SDL_Color highlightColor = SDL_Color{0, 0, 0, 0},
                                SDL_Color shadowColor = SDL_Color{0, 0, 0, 0}) const;
    
    /**
     * Store a rendered text entry in the cache.
     * Takes ownership of the texture.
     */
    void store(std::string_view text, SDL_Color color,
               FontType fontType, float scaleX, float scaleY,
               CachedTextEntry entry,
               SDL_Color highlightColor = SDL_Color{0, 0, 0, 0},
               SDL_Color shadowColor = SDL_Color{0, 0, 0, 0});
    
    /**
     * Clear all cached entries. Call on window resize.
     */
    void clear();
    
    /**
     * Get the number of cached entries.
     */
    size_t size() const { return _cache.size(); }

private:
    std::map<TextCacheKey, CachedTextEntry, TextCacheKeyLess> _cache;
};

} // namespace Viceroy
