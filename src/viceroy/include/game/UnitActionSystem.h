#pragma once

#include "GameState.h"
#include "colonize/GameData.h"
#include "colonize/SaveGame.h"
#include <cstdint>

namespace Viceroy {

/**
 * Unit Command States, Pioneer Improvements & Turn Cycling System.
 * 
 * Implements Stories 1.4 and 1.5:
 * - Stationary command states (Fortify 'F', Sentry 'S', Wait 'W', Skip/No Orders 'Space', Disband 'Shift-D').
 * - Fortify: 1-turn preparation (Order 5) -> Fortified (Order 6, +50% defense bonus).
 * - Sentry: skipped in active unit cycling until awakened (Order 1).
 * - Wait ('W'): temporarily cycles active unit to back of turn queue without exhausting moves.
 * - Skip Movement / No Orders ('Space'): clears order and exhausts moves for the current turn, then cycles to next movable unit.
 * - Disband: cleanly removes unit from GameState and preserves transport chains.
 * - Pioneer terrain improvements:
 *   - Build Road (Order 9, 3 turns).
 *   - Plow Field (Order 8, 5 turns).
 *   - Clear Forest (Order 8, 8 turns, yields 20 lumber, clears forest permanently).
 *   - Hardy Pioneers perform work at 2x speed (2 turns per turn).
 *   - 20 tools consumed upon project completion; reverts to free colonist when tools reach 0.
 */
class UnitActionSystem {
public:
    // Order indices matching NAMES.TXT @ORDERS
    static constexpr uint8_t kOrderNone          = 0;
    static constexpr uint8_t kOrderSentry        = 1;
    static constexpr uint8_t kOrderTradeRoute    = 2;
    static constexpr uint8_t kOrderGoTo          = 3;
    static constexpr uint8_t kOrderLiveInVillage = 4;
    static constexpr uint8_t kOrderFortify       = 5;
    static constexpr uint8_t kOrderFortified     = 6;
    static constexpr uint8_t kOrderBuildColony   = 7;
    static constexpr uint8_t kOrderClearPlow     = 8;
    static constexpr uint8_t kOrderBuildRoad     = 9;

    // Required pioneer turns
    static constexpr int kRoadTurnsRequired  = 3;
    static constexpr int kPlowTurnsRequired  = 5;
    static constexpr int kClearTurnsRequired = 8;
    static constexpr int kToolsPerImprovement = 20;
    static constexpr int kClearLumberYield   = 20;

    /**
     * Set stationary order for the given unit.
     * @param state Active GameState.
     * @param unitIndex Index of unit in GameState.
     * @param order Target order enum / index.
     * @return True if order was validly set.
     */
    static bool setUnitOrder(
        GameState& state,
        int unitIndex,
        uint8_t order
    );

    /**
     * Put active unit on "Wait" ('W' key).
     * Temporarily cycles focus to the next movable unit without consuming moves,
     * returning to this unit later in the turn.
     */
    static bool waitActiveUnit(GameState& state);

    /**
     * Skip a unit for the remainder of the current turn ("No Orders" / Spacebar).
     * Keeps order at kOrderNone and marks its moves exhausted for this turn.
     */
    static bool skipUnit(GameState& state, int unitIndex);

    /**
     * Skip the currently active unit for the remainder of the current turn
     * and cycle focus to the next movable unit.
     * @return Index of newly active unit, or -1 if no movable units remain.
     */
    static int skipActiveUnit(GameState& state);

    /**
     * Find the next movable unit for the human player and set it active.
     * @param state GameState to mutate active unit on.
     * @return Index of newly active unit, or -1 if no movable units remain.
     */
    static int focusNextMovableUnit(GameState& state);

    /**
     * Check if a unit belongs to the Royal Expeditionary Force / Tory forces.
     */
    static bool isREFUnit(
        const GameState& state,
        const Colonize::UnitData& unit
    );

    /**
     * Check if a colony is currently occupied by the King's REF.
     */
    static bool isRefOccupiedColony(
        const GameState& state,
        const Colonize::ColonyData& colony
    );

    /**
     * Check if a unit is currently eligible for active turn movement.
     */
    static bool isUnitMovable(
        const GameState& state,
        int unitIndex
    );

    /**
     * Cleanly disband a unit, relinking transport chains and adjusting active index.
     */
    static bool disbandUnit(
        GameState& state,
        int unitIndex
    );

    /**
     * Get defense modifier for fortification stance.
     * Fortified units (order 6) receive a +50% (+0.5f) defense bonus.
     * Preparing to fortify (order 5) or other orders receive 0.0f.
     * 
     * @param order Unit order state enum/index.
     * @return Defense bonus float (0.5f for Fortified, 0.0f otherwise).
     */
    static float getFortificationDefenseBonus(uint8_t order);

    /**
     * Process turn advancement for all units on the map:
     * - Resets movement points using base stats from GameData.
     * - Advances Fortifying (Order 5) to Fortified (Order 6).
     * - Advances Pioneer work turns (Order 8, 9) and applies map modifications upon completion.
     * 
     * @param state GameState to mutate.
     * @param gameData Loaded GameData tables.
     */
    static void advanceTurnUnits(
        GameState& state,
        const Colonize::GameData& gameData,
        bool executeHumanGoTo = true
    );

    /**
     * Check if a tile can have its forest cleared.
     * Can only be done on forested land tiles (forest bit set, not water, not arctic).
     */
    static bool canClearForest(
        const GameState& state,
        int x, int y
    );

    /**
     * Check if a tile can be plowed.
     * Cannot be done on arctic (rows 0 and 71) or mountain tiles.
     * Cannot be done on water, forested (must clear first), or already plowed tiles.
     */
    static bool canPlowField(
        const GameState& state,
        int x, int y
    );

    /**
     * Check if a tile has a pillageable terrain improvement (road or plowed fields)
     * outside of colonies and water tiles.
     */
    static bool canPillage(
        const GameState& state,
        int x, int y
    );

    /**
     * Strip road or plowed improvement from unit's current tile, consuming remaining moves.
     */
    static bool executePillage(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex
    );

    /**
     * Helper to find nearest friendly colony to (x, y).
     * @return Colony index, or -1 if none exists.
     */
    static int findNearestFriendlyColony(
        const GameState& state,
        int nation,
        int x, int y
    );

    // ========================================================================
    // Story 2.1: Colony Founding
    // ========================================================================

    enum class FoundColonyStatus {
        Ok,
        NotAColonist,        // @ONLYCOL
        AtSea,               // @SEACOLONY
        OnMountain,          // @TOOMOUNTAIN
        TooNearColony,       // @TOONEAR
        MaxColoniesReached   // @TOOMANYCOLONIES
    };

    struct FoundColonyCheckResult {
        FoundColonyStatus status = FoundColonyStatus::Ok;
        std::string nearestColonyName;
        bool isCoastal = false;
        bool isOnIndianLand = false;
        int indianTribeId = -1;
    };

    /**
     * Checks if a tile is coastal (adjacent to an ocean water tile, not an inland lake).
     */
    static bool isCoastalTile(
        const GameState& state,
        int x, int y
    );

    /**
     * Evaluates colony founding eligibility for a given unit.
     */
    static FoundColonyCheckResult checkColonyFoundingEligibility(
        const GameState& state,
        int unitIndex,
        const Colonize::GameData* gameData = nullptr
    );

    /**
     * Executes the founding of a new colony:
     * - Consumes the founding unit (depositing any tools/muskets/horses into colony warehouse).
     * - Generates ColonyData with default buildings (Town Hall, Carpenter's Shop, Blacksmith's House).
     * - Returns the new colony index.
     */
    static int executeFoundColony(
        GameState& state,
        int unitIndex,
        const std::string& colonyName,
        const Colonize::GameData* gameData = nullptr
    );

    /**
     * Configures a newly spawned European dock unit's UnitType (and Pioneer tools)
     * from its innate profession (e.g., JesuitMissionary -> Missionary,
     * HardyPioneer -> Pioneer with 100 tools, VeteranSoldier -> Soldier,
     * SeasonedScout -> Scout, VeteranDragoon -> Dragoon).
     */
    static void configureEuropeDockUnitType(
        Colonize::UnitData& unit,
        uint8_t profession
    );
};

} // namespace Viceroy
