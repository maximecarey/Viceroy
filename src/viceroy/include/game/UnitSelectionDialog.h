#pragma once

#include <string>
#include <vector>
#include <memory>
#include "colonize/SaveGame.h"
#include "colonize/GameData.h"
#include "colonize/Font.h"
#include "widgets/Dialog.h"
#include "game/GameState.h"

namespace Viceroy {

class DialogManager;

/**
 * Format a unit display string for tile unit selection dialog:
 * "{Country} {Unit type} ({Colonist profession})"
 * Examples:
 *   "Spanish Dragoons (Soldier)"
 *   "Spanish Soldier (Fisherman)"
 *   "Spanish Caravel"
 */
std::string formatTileUnitName(const Colonize::UnitData& unit, const Colonize::GameData* gameData);

/**
 * Retrieve all units belonging to the specified player at the given map coordinates,
 * including passenger units in sentry aboard carrier ships.
 */
std::vector<int> getPlayerUnitsAtTile(const GameState& gameState, int humanNation, int tileX, int tileY);

/**
 * Arrange unit indices for tile selection so units without active orders
 * (kOrderNone) come first (carrier ships with their carried units, then
 * remaining unordered units), and units with active orders are pushed to
 * the end (ordered carrier ships with their carried units, then remaining
 * ordered units).
 */
std::vector<int> sortUnitsForTileSelection(const GameState& gameState, const Colonize::GameData* gameData, const std::vector<int>& unitIndices);

/**
 * Create a modal Dialog listing the units present at a map tile.
 */
std::unique_ptr<Dialog> createTileUnitSelectionDialog(
    DialogManager& dialogManager,
    const GameState& gameState,
    const Colonize::GameData* gameData,
    const std::vector<int>& unitIndices,
    int activeUnitIndex,
    const Colonize::Font* font = nullptr
);

} // namespace Viceroy
