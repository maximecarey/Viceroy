#pragma once

#include "managers/AssetManager.h"
#include "colonize/SaveGame.h"
#include "colonize/Palette.h"
#include "colonize/GameData.h"
#include "PaletteConstants.h"

#include <SDL2/SDL.h>

namespace Viceroy {

struct VillageRenderOptions {
    float zoomFactor = 1.0f;
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    bool centerOverCell = true;
    const Colonize::Palette* palette = nullptr;
    const Colonize::GameData* gameData = nullptr;
    int exclamCount = 0;
    uint8_t exclamColor = PaletteIndex::SelectionGreen;
    int rivalNationBg = -1;
    int exclamThreatValue = -1;
    bool targetInScreenPixels = false;
};

struct ColonyRenderOptions {
    float zoomFactor = 1.0f;
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    bool centerOverCell = true;
    int cellW = 16;
    int cellH = 16;
    bool targetInScreenPixels = false;
};

/**
 * Unified settlement rendering service.
 * Handles rendering of European colonies (stockades/forts/fortresses, nation flags)
 * and Indian villages (tribal longhouses/wigwams/pyramids, capital stars, alarm flags, missions).
 */
class SettlementRenderer {
public:
    SettlementRenderer() = default;

    static int getColonySpriteIndex(uint8_t stockadeLevel);
    static int getIndianVillageSpriteIndex(uint8_t nation);

    static void renderColony(SDL_Renderer* renderer,
                             const CachedSpriteSheet& icons,
                             uint8_t stockadeLevel, uint8_t nation,
                             int targetX, int targetY,
                             const ColonyRenderOptions& options = {});

    static void renderIndianVillage(SDL_Renderer* renderer,
                                    const CachedSpriteSheet& icons,
                                    uint8_t nation, int mission, bool isCapital,
                                    int targetX, int targetY,
                                    const VillageRenderOptions& options = {});
};

} // namespace Viceroy
