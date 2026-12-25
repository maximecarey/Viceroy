#pragma once

#include "GameState.h"
#include "colonize/GameData.h"
#include "colonize/SaveGame.h"
#include "MovementAnimationConstants.h"
#include "ExplorationSystem.h"
#include "CombatSystem.h"
#include <SDL2/SDL.h>
#include <vector>
#include <optional>

namespace Viceroy {

/**
 * Result status from attempting a single-step or multi-step unit move.
 */
enum class MoveResultStatus {
    Success,              ///< Unit successfully moved to adjacent tile.
    Boarded,              ///< Land unit boarded a friendly transport.
    Disembarked,          ///< Unit disembarked from a naval transport onto land.
    EnteredIndianVillage, ///< Land unit moved onto an Indian settlement tile.
    LostCityDiscovered,   ///< Unit entered a Lost City Rumor tile.
    BlockedTerrain,       ///< Tile is impassable for unit type (e.g. land unit into water with no transport).
    BlockedEnemy,         ///< Tile occupied by hostile entity (triggers combat check).
    NoMovementPoints,     ///< Unit has 0 remaining movement sub-points.
    HighSeasReached,      ///< Naval unit reached a Sea Lane tile (prompts sail to Europe).
    DamagedByBombardment, ///< Naval unit damaged by coastal battery and routed to port.
    InvalidTarget         ///< Coordinates out of bounds or non-adjacent.
};

/**
 * Details returned after executing a move.
 */
struct MoveResult {
    MoveResultStatus status = MoveResultStatus::InvalidTarget;
    int subPointsConsumed = 0;
    int fromX = -1;
    int fromY = -1;
    int toX = -1;
    int toY = -1;
    RumorResolution rumor;
    int villageIndex = -1;
    int enteredColonyIndex = -1;
    bool reachedHighSeas = false;
    bool wasBombarded = false;
    std::optional<CombatResult> bombardResult;
};


/**
 * World Map Unit Movement, Pathfinding & Traversal System.
 * 
 * Implements Stories 1.1, 1.2, and 1.6:
 * - Movement points tracked in thirds (1 MP = 3 sub-points).
 * - All base movement rates and terrain costs queried dynamically from Colonize::GameData.
 * - Road/river cost reduction (1 sub-point / 1/3 MP).
 * - Guaranteed 1-step rule: unit with > 0 MP can always make at least one valid step.
 * - Land vs. naval passability and transport boarding/disembarking.
 * - A* grid pathfinding.
 */
class MovementSystem {
public:
    /// Colonization tracks movement in thirds: 1 full Movement Point (MP) = 3 sub-points.
    static constexpr int kSubPointsPerMove = 3;

    /**
     * Get maximum movement sub-points for a unit type based on GameData.
     * @param gameData GameData instance containing NAMES.TXT tables.
     * @param unitType Unit type index (UnitType enum).
     * @return Total sub-points (e.g. 1 MP -> 3, 4 MP -> 12).
     */
    static int getMaxSubPoints(const Colonize::GameData& gameData, uint8_t unitType);
    static int getMaxSubPoints(const Colonize::GameData& gameData, const Colonize::UnitData& unit, const GameState& state);

    /**
     * Get remaining movement sub-points for a unit (maxSubPoints - moves).
     * In Colonization, unit.moves tracks accumulated sub-points spent during the turn.
     * @param gameData GameData instance.
     * @param unit Unit data record.
     * @return Remaining sub-points (0 if unit has exhausted its moves).
     */
    static int getRemainingSubPoints(const Colonize::GameData& gameData, const Colonize::UnitData& unit);
    static int getRemainingSubPoints(const Colonize::GameData& gameData, const Colonize::UnitData& unit, const GameState& state);

    /**
     * Check if a unit has any remaining movement sub-points left this turn.
     */
    static bool hasMovesRemaining(const Colonize::GameData& gameData, const Colonize::UnitData& unit);
    static bool hasMovesRemaining(const Colonize::GameData& gameData, const Colonize::UnitData& unit, const GameState& state);

    /**
     * Calculate movement sub-point cost to enter destination tile (toX, toY) from (fromX, fromY).
     * @param state Active GameState.
     * @param gameData Loaded GameData tables.
     * @param unit Unit attempting the move.
     * @param fromX Starting tile X.
     * @param fromY Starting tile Y.
     * @param toX Destination tile X.
     * @param toY Destination tile Y.
     * @return Cost in sub-points (1 for road/river, 3 for open terrain, 6 for rough/forest, 9 for mountain).
     */
    static int calculateMovementCost(
        const GameState& state,
        const Colonize::GameData& gameData,
        const Colonize::UnitData& unit,
        int fromX, int fromY,
        int toX, int toY
    );

    /**
     * Determine whether the given unit can legally traverse or enter (toX, toY).
     * Handles water vs land restrictions and transport availability.
     */
    static bool canTraverse(
        const GameState& state,
        const Colonize::GameData& gameData,
        const Colonize::UnitData& unit,
        int toX, int toY
    );

    /**
     * Check whether any living on-map unit at (x, y) belongs to another faction
     * (including Rebel vs. REF splits during the War of Independence).
     */
    static bool hasForeignUnitAt(
        const GameState& state,
        const Colonize::UnitData& unit,
        int x, int y
    );

    /**
     * Determine whether the unit can board a friendly transport at (toX, toY).
     */
    static bool canBoardTransport(
        const GameState& state,
        const Colonize::GameData& gameData,
        const Colonize::UnitData& unit,
        int toX, int toY,
        int* outTransportIndex = nullptr
    );

    /**
     * Find carrier unit index for a unit loaded inside a transport, or -1 if not loaded.
     */
    static int getCarrierUnitIndex(
        const GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex
    );

    static int getCarrierUnitIndex(
        const GameState& state,
        int unitIndex
    );

    /**
     * Retrieve all unit indices loaded inside the given carrier unit.
     */
    static std::vector<int> getContainedUnits(
        const GameState& state,
        const Colonize::GameData& gameData,
        int carrierIndex
    );

    static std::vector<int> getContainedUnits(
        const GameState& state,
        int carrierIndex
    );

    /**
     * Board a unit onto a friendly naval transport ship.
     * Updates transport chains while keeping holdsOccupied strictly for commodity holds,
     * and sets unit to sentry.
     */
    static bool boardUnitOntoShip(
        GameState& state,
        const Colonize::GameData& gameData,
        int cargoUnitIdx,
        int shipUnitIdx
    );

    /**
     * Disembark a unit from its carrier ship onto destination tile (toX, toY).
     * If toX, toY < 0, unit remains at ship's current position.
     * Clears transport chain links and resets unit order without disturbing commodity holdsOccupied.
     */
    static bool disembarkUnitFromShip(
        GameState& state,
        const Colonize::GameData& gameData,
        int cargoUnitIdx,
        int toX = -1,
        int toY = -1
    );

    /**
     * Unlink a unit from any cargo/dock doubly-linked transportChain list.
     */
    static void unlinkUnitFromTransportChain(
        GameState& state,
        int unitIdx
    );

    /**
     * Execute a single step move from unit's current position to (toX, toY).
     * Updates unit coordinates, moves remaining, transport chains, and triggers Fog of War reveal.
     * 
     * @param state Active GameState.
     * @param gameData Loaded GameData tables.
     * @param unitIndex Index of unit in GameState::getUnits().
     * @param toX Destination X coordinate.
     * @param toY Destination Y coordinate.
     * @return MoveResult describing outcome and sub-points consumed.
     */
    static MoveResult executeMove(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        int toX, int toY
    );

    /**
     * Find optimal path from unit's current position to (targetX, targetY) using A*.
     * Respects unit land/naval capabilities and terrain traversal costs.
     * 
     * @return Vector of path steps including target tile, or empty vector if unreachable.
     */
    static std::vector<SDL_Point> findPath(
        const GameState& state,
        const Colonize::GameData& gameData,
        const Colonize::UnitData& unit,
        int targetX, int targetY
    );

    /**
     * Helper to check if a tile is water (ocean, sea lane, arctic).
     */
    static bool isWaterTile(const GameState& state, int x, int y);

    /**
     * Helper to check if a tile is a high seas / sea lane tile.
     */
    static bool isSeaLane(const GameState& state, int x, int y);

    /**
     * Helper to check if a water/sea-lane tile belongs to the Pacific Ocean (western sea lane),
     * checking both Layer 1 Pacific flag (0x20) and western-half coordinates (x < mapWidth / 2).
     */
    static bool isPacificTile(const GameState& state, int x, int y);

    /**
     * Find the optimal reachable High Seas (SeaLane) tile for a naval unit sailing to Europe.
     * Evaluates actual water path travel turns (using the unit's current remaining sub-points
     * and per-turn movement allowance, including Ferdinand Magellan's +1 MP) plus the
     * transatlantic transit turns from each reachable SeaLane (including the Pacific malus
     * until Ferdinand Magellan joins the Continental Congress).
     *
     * @param state Active GameState.
     * @param gameData Loaded GameData tables.
     * @param unit Naval unit to route.
     * @param startX Optional starting X override (-1 uses unit.x).
     * @param startY Optional starting Y override (-1 uses unit.y).
     * @param useFullTurnMoves If true, evaluates travel from a fresh turn (ignores unit.moves).
     * @return Optimal reachable SeaLane coordinate, or {-1, -1} if none is reachable.
     */
    static SDL_Point findBestSeaLaneForEurope(
        const GameState& state,
        const Colonize::GameData& gameData,
        const Colonize::UnitData& unit,
        int startX = -1,
        int startY = -1,
        bool useFullTurnMoves = false
    );

    /**
     * Find the nearest valid High Seas (SeaLane) arrival tile around (prefX, prefY)
     * that is not occupied by an enemy unit (MS-DOS VICEROY.EXE 0x41a06..0x41bb5).
     * Falls back to open water if the map has no SeaLane tiles (e.g. synthetic test maps).
     */
    static SDL_Point findHighSeasArrivalTile(const GameState& state, int owner, int prefX, int prefY);

    /**
     * Calculate transit turns between American high seas and Europe.
     */
    static int calculateTransatlanticTransitTurns(
        const GameState& state,
        const Colonize::GameData& gameData,
        const Colonize::UnitData& unit,
        int departureX, int departureY
    );

    /**
     * Dispatch a ship to Europe (sets state to BoundForEurope and initializes voyage transit timer).
     */
    static void sendShipToEurope(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        bool preserveTradeRoute = false
    );

    /**
     * Get total cargo holds currently occupied (active commodity slots + boarded passenger slots).
     */
    static int getTotalUsedHolds(
        const GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex
    );

    /**
     * Recalculate holdsOccupied strictly from active commodity cargo holds (DOS parity:
     * passengers occupy capacity via transportChain without incrementing holdsOccupied).
     */
    static void recalculateHoldsOccupied(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex
    );

    /**
     * Dispatch a ship from Europe to America (sets state to BoundForAmerica and initializes voyage transit timer).
     */
    static void sendShipToAmerica(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        int destX = -1, int destY = -1
    );

    /**
     * Reverse a ship's mid-voyage direction between Bound for Europe and Bound for America.
     */
    static void reverseShipVoyage(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex
    );

    /**
     * Helper to check if a tile has a river (minor or major).
     */
    static bool hasRiverAt(const GameState& state, int x, int y);

    /**
     * Helper to check if a land tile has a shore (adjacent to at least one water tile).
     */
    static bool hasShore(const GameState& state, int x, int y);

    /**
     * Check if a land tile is eligible for making landfall.
     * Must have a shore, and cannot be a foreign colony or an Indian settlement.
     */
    static bool canMakeLandfallAt(const GameState& state, int x, int y, uint8_t ownerNation);

    /**
     * Find path for a naval unit to the nearest adjacent water tile of a coastal target tile.
     */
    static std::vector<SDL_Point> findPathToAdjacentWater(
        const GameState& state,
        const Colonize::GameData& gameData,
        const Colonize::UnitData& unit,
        int targetX, int targetY
    );

    /**
     * Helper to check if a unit is naval.
     */
    static bool isNavalUnit(const Colonize::GameData& gameData, uint8_t unitType);
};

} // namespace Viceroy
