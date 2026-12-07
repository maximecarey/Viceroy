#include "TextCache.h"

namespace Viceroy {

namespace {

inline uint32_t toRGBA(SDL_Color color) {
    return (static_cast<uint32_t>(color.r) << 24) |
           (static_cast<uint32_t>(color.g) << 16) |
           (static_cast<uint32_t>(color.b) << 8)  |
           static_cast<uint32_t>(color.a);
}

} // namespace

const CachedTextEntry* TextCache::find(std::string_view text, SDL_Color color,
                                       FontType fontType, float scaleX, float scaleY,
                                       SDL_Color highlightColor, SDL_Color shadowColor) const {
    TextCacheKeyView key{
        text,
        toRGBA(color),
        toRGBA(highlightColor),
        toRGBA(shadowColor),
        fontType,
        static_cast<int16_t>(scaleX * 100.0f),
        static_cast<int16_t>(scaleY * 100.0f)
    };
    auto it = _cache.find(key);
    if (it != _cache.end()) {
        return &it->second;
    }
    return nullptr;
}

void TextCache::store(std::string_view text, SDL_Color color,
                      FontType fontType, float scaleX, float scaleY,
                      CachedTextEntry entry,
                      SDL_Color highlightColor, SDL_Color shadowColor) {
    TextCacheKey key{
        std::string(text),
        toRGBA(color),
        toRGBA(highlightColor),
        toRGBA(shadowColor),
        fontType,
        static_cast<int16_t>(scaleX * 100.0f),
        static_cast<int16_t>(scaleY * 100.0f)
    };
    _cache[std::move(key)] = std::move(entry);
}

void TextCache::clear() {
    _cache.clear();
}

} // namespace Viceroy
