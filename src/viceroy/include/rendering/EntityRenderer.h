#pragma once

#include <SDL2/SDL.h>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <memory>
#include "AssetManager.h"
#include "PaletteConstants.h"
#include "colonize/Palette.h"
#include "colonize/Font.h"
#include "colonize/SaveGame.h"

namespace Colonize {
class GameData;
}

namespace Viceroy {
class FontManager;

/**
 * EntityRenderer encapsulates all rendering and resource lookup for:
 * - Units (composite icons with scaled badges, drop shadows, and order glyphs)
 * - European Colonies (basic colony, stockade, fort, fortress, and nation flags)
 * - Native Villages (tribal camps/villages/cities, mission crosses, and capital stars)
 *
 * All functions resolve strings and palette colors dynamically from resource files
 * (GameData, LabelManager, and Colonize::Palette) whenever available, falling back
 * cleanly to palette-derived defaults when running headless or without assets.
 */
class EntityRenderer {
public:
    // ========================================================================
    // Color & Palette Helpers
    // ========================================================================
    static SDL_Color getPaletteColor(const Colonize::Palette* palette, uint8_t index,
                                    SDL_Color fallback = {255, 255, 255, 255});
    static SDL_Color getPaletteColor(const AssetManager* assetManager, const FontManager* fontManager,
                                    uint8_t index, SDL_Color fallback = {255, 255, 255, 255});

    // ========================================================================
    // Unit Rendering & Metadata
    // ========================================================================
    static int getCitizenSpriteIndex(uint8_t profession);
    static int getUnitSpriteIndex(const Colonize::UnitData& unit);
    static SDL_Color getUnitNationColor(const Colonize::UnitData& unit,
                                        const Colonize::Palette* palette = nullptr,
                                        const Colonize::GameData* gameData = nullptr,
                                        int humanNation = -1);
    static SDL_Color getUnitNationDarkColor(const Colonize::UnitData& unit,
                                            const Colonize::Palette* palette = nullptr,
                                            const Colonize::GameData* gameData = nullptr,
                                            int humanNation = -1);
    static SDL_Color getUnitOrderTextColor(const Colonize::UnitData& unit,
                                           const Colonize::Palette* palette = nullptr,
                                           const Colonize::GameData* gameData = nullptr,
                                           int humanNation = -1);
    static char getUnitOrderShortcut(uint8_t order, const Colonize::GameData* gameData = nullptr);
    static std::string getUnitOrderName(uint8_t order, const Colonize::GameData* gameData = nullptr);
    static int getUnitShadowOffsetX(float zoomFactor, float scaleX);
    static SDL_Point getUnitBadgeNativeOffset(const Colonize::UnitData& unit, int spriteW = 16);

    /**
     * Render a unit composite icon in screen space:
     * 1. Drop shadow (2 DOS px left)
     * 2. Scaled-pixel nation order badge (outer black rect + inset nation color + stacked frame if stacked)
     * 3. Black order glyph centered inside badge ('X' for foreign privateers)
     * 4. Unit sprite on top
     */
    static void renderUnitComposite(SDL_Renderer* renderer,
                                    const CachedSpriteSheet& icons,
                                    const Colonize::Font* tinyFont,
                                    std::unordered_map<uint32_t, SDL_Texture*>& glyphCache,
                                    const Colonize::UnitData& unit,
                                    int screenCellX, int screenCellY,
                                    float zoomFactor, float scaleX, float scaleY,
                                    bool isStacked = false,
                                    const Colonize::Palette* palette = nullptr,
                                    const Colonize::GameData* gameData = nullptr,
                                    int humanNation = -1);

    /**
     * Convenience helper to render a unit composite icon in virtual 320x200 coordinates.
     */
    static void renderUnitCompositeVirtual(SDL_Renderer* renderer,
                                           const CachedSpriteSheet& icons,
                                           const Colonize::Font* tinyFont,
                                           std::unordered_map<uint32_t, SDL_Texture*>& glyphCache,
                                           const Colonize::UnitData& unit,
                                           int virtualX, int virtualY,
                                           float scaleX, float scaleY,
                                           bool isStacked = false,
                                           const Colonize::Palette* palette = nullptr,
                                           const Colonize::GameData* gameData = nullptr,
                                           int humanNation = -1);

    static void clearOrderGlyphCache(std::unordered_map<uint32_t, SDL_Texture*>& glyphCache);

    // ========================================================================
    // Colony Rendering & Metadata
    // ========================================================================
    static int getColonySpriteIndex(uint8_t stockadeLevel);

    /**
     * Render a colony:
     * - Base defense structure sprite (Stockade, Fort, Fortress, or basic colony).
     *   Supports wide sprites (21px or wider) by querying metadata dynamically.
     *   When centerOverCell is true, centers over a 16x16 tile using (16 - spriteW) / 2.
     * - Nation mini-flag on the flagpole (offset +5, +0 relative to colony sprite).
     */
    static void renderColony(SDL_Renderer* renderer,
                             const CachedSpriteSheet& icons,
                             uint8_t stockadeLevel, uint8_t nation,
                             int targetX, int targetY,
                             float zoomFactor = 1.0f, float scaleX = 1.0f, float scaleY = 1.0f,
                             bool centerOverCell = true,
                             int cellW = 16, int cellH = 16,
                             bool targetInScreenPixels = false);

    // ========================================================================
    // Native Village Rendering & Metadata
    // ========================================================================
    static int getIndianVillageSpriteIndex(uint8_t nation);
    static uint8_t resolveTribeColorIndex(int tribeIdx, const Colonize::GameData* gameData);

    /**
     * Render an Indian village:
     * - Base tribal habitation sprite (Camp, Village/Longhouse, Aztec Pyramid, Inca City) + tribal roof/door color accents.
     * - Capital star overlay (16x16 at offset +2, +0 relative to village sprite).
     * - Sequential roof badge starting at dstX + 8: 3x7 outlined exclamation marks followed by 5x6 mission cross.
     */
    static void renderIndianVillage(SDL_Renderer* renderer,
                                    const CachedSpriteSheet& icons,
                                    uint8_t nation, int mission, bool isCapital,
                                    int targetX, int targetY,
                                    float zoomFactor = 1.0f, float scaleX = 1.0f, float scaleY = 1.0f,
                                    bool centerOverCell = true,
                                    const Colonize::Palette* palette = nullptr,
                                    const Colonize::GameData* gameData = nullptr,
                                    int exclamCount = 0,
                                    uint8_t exclamColor = PaletteIndex::SelectionGreen,
                                    int rivalNationBg = -1,
                                    int exclamThreatValue = -1,
                                    bool targetInScreenPixels = false);
};

} // namespace Viceroy
