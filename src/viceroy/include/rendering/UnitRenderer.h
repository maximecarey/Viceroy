#pragma once

#include "managers/AssetManager.h"
#include "colonize/Font.h"
#include "colonize/Palette.h"
#include "colonize/SaveGame.h"
#include "colonize/GameData.h"

#include <SDL2/SDL.h>
#include <cstdint>
#include <unordered_map>

namespace Viceroy {

/**
 * Unified unit rendering service.
 * Manages unit composite rendering (drop shadow, nation order badge, order glyph, sprite)
 * and encapsulates the GPU order glyph texture cache with automatic RAII lifecycle cleanup.
 */
class UnitRenderer {
public:
    UnitRenderer() = default;
    ~UnitRenderer();

    // Move-only, non-copyable to safely manage GPU texture resources
    UnitRenderer(const UnitRenderer&) = delete;
    UnitRenderer& operator=(const UnitRenderer&) = delete;
    UnitRenderer(UnitRenderer&& other) noexcept;
    UnitRenderer& operator=(UnitRenderer&& other) noexcept;

    /**
     * Clear all cached order glyph textures.
     */
    void clearCache();

    /**
     * Render a unit composite icon in screen space:
     * 1. Drop shadow (2 DOS px left) using black silhouette mask
     * 2. Scaled-pixel nation order badge (outer black rect + inset nation color + stacked frame if stacked)
     * 3. Order glyph centered inside badge ('X' for foreign privateers)
     * 4. Unit sprite on top
     */
    void render(SDL_Renderer* renderer,
                const CachedSpriteSheet& icons,
                const Colonize::Font* tinyFont,
                const Colonize::UnitData& unit,
                int screenCellX, int screenCellY,
                float zoomFactor, float scaleX, float scaleY,
                bool isStacked = false,
                const Colonize::Palette* palette = nullptr,
                const Colonize::GameData* gameData = nullptr,
                int humanNation = -1);

    /**
     * Convenience helper to render a unit composite icon in virtual 320x200 space.
     */
    void renderVirtual(SDL_Renderer* renderer,
                       const CachedSpriteSheet& icons,
                       const Colonize::Font* tinyFont,
                       const Colonize::UnitData& unit,
                       int virtualX, int virtualY,
                       float scaleX, float scaleY,
                       bool isStacked = false,
                       const Colonize::Palette* palette = nullptr,
                       const Colonize::GameData* gameData = nullptr,
                       int humanNation = -1);

    /**
     * Access underlying glyph cache.
     */
    std::unordered_map<uint32_t, SDL_Texture*>& getGlyphCache() { return _glyphCache; }
    const std::unordered_map<uint32_t, SDL_Texture*>& getGlyphCache() const { return _glyphCache; }

private:
    std::unordered_map<uint32_t, SDL_Texture*> _glyphCache;
};

} // namespace Viceroy
