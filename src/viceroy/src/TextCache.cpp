#include "TextCache.h"

namespace Viceroy {

TextCacheKey TextCache::makeKey(const std::string& text, SDL_Color color,
                                FontType fontType, float scaleX, float scaleY) {
    uint32_t rgba = (static_cast<uint32_t>(color.r) << 24) |
                    (static_cast<uint32_t>(color.g) << 16) |
                    (static_cast<uint32_t>(color.b) << 8)  |
                    static_cast<uint32_t>(color.a);
    return TextCacheKey{
        text,
        rgba,
        fontType,
        static_cast<int16_t>(scaleX * 100.0f),
        static_cast<int16_t>(scaleY * 100.0f)
    };
}

const CachedTextEntry* TextCache::find(const std::string& text, SDL_Color color,
                                       FontType fontType, float scaleX, float scaleY) const {
    auto it = _cache.find(makeKey(text, color, fontType, scaleX, scaleY));
    if (it != _cache.end()) {
        return &it->second;
    }
    return nullptr;
}

void TextCache::store(const std::string& text, SDL_Color color,
                      FontType fontType, float scaleX, float scaleY,
                      CachedTextEntry entry) {
    TextCacheKey key = makeKey(text, color, fontType, scaleX, scaleY);
    _cache[std::move(key)] = std::move(entry);
}

void TextCache::clear() {
    _cache.clear();
}

} // namespace Viceroy
