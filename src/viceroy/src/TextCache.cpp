#include "TextCache.h"
#include <cstdio>

namespace Viceroy {

std::string TextCache::makeKey(const std::string& text, SDL_Color color,
                               FontType fontType, float scaleX, float scaleY) {
    // Build a unique key from all parameters that affect rendering.
    // Scale is quantized to 2 decimal places to avoid float precision issues.
    char buf[64];
    std::snprintf(buf, sizeof(buf), "|%d|%02x%02x%02x%02x|%d|%d",
                  static_cast<int>(fontType),
                  color.r, color.g, color.b, color.a,
                  static_cast<int>(scaleX * 100),
                  static_cast<int>(scaleY * 100));
    return text + buf;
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
    std::string key = makeKey(text, color, fontType, scaleX, scaleY);
    _cache[std::move(key)] = std::move(entry);
}

void TextCache::clear() {
    _cache.clear();
}

} // namespace Viceroy
