#pragma once

#include "GameState.h"
#include "colonize/GameData.h"
#include <cstdint>

namespace Viceroy {

/**
 * Fog of War, Sight Radius & Shroud Exploration Engine.
 * 
 * Implements Story 1.3:
 * - Tile visibility tracked in Layer 3 upper nibble bitmask ((0x10 << playerNation) for European powers).
 * - Standard units have a 1-tile sight radius (3x3 square).
 * - Scouts, Seasoned Scouts, or nations possessing Hernando de Soto have a 2-tile sight radius (5x5 square).
 * - Detects first New World land sighting and updates game event flags.
 */
class FogOfWarSystem {
public:
    /**
     * Determine the sight radius for a specific unit in tiles.
     * @param state Current GameState.
     * @param gameData Loaded GameData tables.
     * @param unit Unit data to inspect.
     * @return 1 for regular units, 2 for Scouts / Seasoned Scouts / De Soto owners.
     */
    static int getUnitSightRadius(
        const GameState& state,
        const Colonize::GameData& gameData,
        const Colonize::UnitData& unit
    );

    /**
     * Check if a tile is currently visible/explored for a specific player nation.
     * @param state GameState to query.
     * @param playerNation European nation index (0-3).
     * @param x Tile X coordinate.
     * @param y Tile Y coordinate.
     */
    static bool isTileVisible(
        const GameState& state,
        int playerNation,
        int x, int y
    );

    /**
     * Reveal a single tile for a specific player nation.
     * @return True if the tile was previously hidden and is now revealed.
     */
    static bool revealTile(
        GameState& state,
        int playerNation,
        int x, int y
    );

    /**
     * Reveal shroud around the given unit according to its sight radius.
     * Updates Layer 2 visibility bits and flags New World land discovery if first land sighted.
     * 
     * @param state GameState to mutate.
     * @param gameData Loaded GameData tables.
     * @param unitIndex Index of unit in GameState::getUnits().
     * @return True if at least one previously unexplored tile was revealed.
     */
    static bool revealTilesAround(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex
    );

    /**
     * Helper to check if a specific player nation has Hernando de Soto in Congress.
     */
    static bool hasHernandoDeSoto(
        const GameState& state,
        const Colonize::GameData& gameData,
        int playerNation
    );
};

} // namespace Viceroy
