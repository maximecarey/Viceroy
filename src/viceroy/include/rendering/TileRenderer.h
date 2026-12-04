#pragma once

#include <SDL2/SDL.h>
#include <cstdint>
#include <vector>
#include "colonize/SaveGame.h"

namespace Colonize {
class SpriteSheet;
class Map;
}

namespace Viceroy {
class AssetManager;
class GameState;
class TerrainBlender;
struct CachedSpriteSheet;

/**
 * TileRenderer provides reusable queries and multi-pass rendering for map tiles
 * across the main map viewport, mini-maps, and settlement screens.
 */
class TileRenderer {
public:
    /**
     * Check whether a tile is rendered as Arctic ice (map polar borders or Sea=0x18 with type 0).
     */
    static bool isArcticTile(uint8_t terrainByte, int tileY, int mapHeight = Colonize::MAP_HEIGHT);

    /**
     * Determine the base terrain sprite index in TERRAIN.SS based on latitude/type.
     */
    static int getTerrainTileIndex(uint8_t terrainByte, int tileY, int mapHeight = Colonize::MAP_HEIGHT);

    /**
     * Check if a specific terrain feature flag is active on the given tile.
     */
    static bool hasFeatureAt(const GameState& gameState, int tileX, int tileY, uint8_t featureMask);
    static bool hasFeatureAt(const Colonize::SaveGame& saveGame, int tileX, int tileY, uint8_t featureMask);
    static bool hasFeatureAt(const Colonize::Map& map, int tileX, int tileY, uint8_t featureMask);

    /**
     * Retrieve physical feature sprite indices (hills, mountains, forests, inland rivers).
     */
    static std::vector<int> getPhysSpriteIndices(const GameState& gameState, int tileX, int tileY);
    static std::vector<int> getPhysSpriteIndices(const Colonize::SaveGame& saveGame, int tileX, int tileY);
    static std::vector<int> getPhysSpriteIndices(const Colonize::Map& map, int tileX, int tileY);

    /**
     * Retrieve tile improvement sprite index (plowed fields, mines), or -1 if none.
     */
    static int getImprovementSpriteIndex(const GameState& gameState, int tileX, int tileY);
    static int getImprovementSpriteIndex(const Colonize::SaveGame& saveGame, int tileX, int tileY);

    /**
     * Retrieve prime resource bonus icon sprite index (silver, tobacco, game, etc.), or -1 if none.
     */
    static int getResourceSpriteIndex(const GameState& gameState, int tileX, int tileY);
    static int getResourceSpriteIndex(const Colonize::SaveGame& saveGame, int tileX, int tileY);

    /**
     * Compute the screen-space destination rectangle for a prime natural resource
     * sprite within `dstRect`, keeping it at 16/virtualTileSize when rendered
     * on enlarged mini-map cells (e.g. 24x24 ColonyScreen surroundings tiles)
     * without shrinking 16x16 world tiles at >= 2x window scales.
     */
    static SDL_Rect computeResourceDestRect(const SDL_Rect& dstRect, int virtualTileSize = 16);

    /**
     * Render a complete terrain tile using the full authentic rendering pipeline:
     * 1. Base terrain (TERRAIN.SS)
     * 2. Terrain edge blending (dither masks)
     * 3. Shorelines & river mouths (cove/corner masks)
     * 4. Physical features (hills, mountains, forests, rivers from PHYS0.SS)
     * 5. Improvements & prime natural resources (PHYS0.SS)
     * 6. Roads (hub + connecting spokes from PHYS0.SS)
     */
    static void renderTile(SDL_Renderer* renderer,
                           AssetManager& assetManager,
                           const GameState& gameState,
                           TerrainBlender& terrainBlender,
                           int tileX, int tileY,
                           const SDL_Rect& dstRect,
                           bool renderRoads = true,
                           bool renderImprovements = true,
                           bool renderResources = true,
                           int virtualTileSize = 16);
};

} // namespace Viceroy

