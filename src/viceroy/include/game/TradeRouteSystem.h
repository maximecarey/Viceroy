#pragma once

#include "GameState.h"
#include "colonize/GameData.h"
#include "colonize/SaveGame.h"
#include <SDL2/SDL.h>
#include <string>
#include <vector>

namespace Viceroy {

struct TradeRouteExecResult {
    bool routeLoopTriggered = false;
    bool revolutionBlockedEurope = false;
    std::string routeName;
    int unitIndex = -1;
    int tileX = -1;
    int tileY = -1;
};

struct TradeRouteMovePlan {
    TradeRouteExecResult execResult;
    std::vector<SDL_Point> path;
    int targetX = -1;
    int targetY = -1;
    bool sailingToEurope = false;
    int stopIndex = 0;
};

/**
 * Domain service for Trade Routes, Automated Logistics, Shared European Market
 * Transactions, and Mapboard Transport Cargo Operations (Epic 11).
 */
class TradeRouteSystem {
public:
    // --- Eligibility & Reachability ---
    static bool canAssignUnitToTradeRoute(
        const Colonize::GameData& gameData,
        const Colonize::UnitData& unit
    );

    static bool isSeaUnit(
        const Colonize::GameData& gameData,
        uint8_t unitType
    );

    static bool isColonyCoastal(
        const GameState& state,
        int colonyIndex
    );

    static bool isDestinationReachableForRoute(
        const GameState& state,
        uint8_t nation,
        uint8_t routeType,
        int originStopDest,
        uint16_t candidateDest
    );

    static std::vector<uint16_t> getValidDestinations(
        const GameState& state,
        uint8_t nation,
        uint8_t routeType,
        int originStopDest
    );

    static std::string formatDestinationName(
        const GameState& state,
        const Colonize::GameData& gameData,
        uint8_t nation,
        uint16_t dest
    );

    // --- Route & Stop CRUD + Cleanup ---
    static std::string generateDefaultRouteName(
        const GameState& state,
        const Colonize::GameData& gameData,
        uint16_t stop0Dest
    );

    static int createTradeRoute(
        GameState& state,
        const std::string& name,
        uint8_t routeType,
        uint16_t stop0Dest,
        uint16_t stop1Dest
    );

    static bool deleteTradeRoute(
        GameState& state,
        const Colonize::GameData& gameData,
        int routeIdx
    );

    static bool addStop(
        GameState& state,
        int routeIdx,
        uint16_t dest
    );

    static bool setStopDestination(
        GameState& state,
        int routeIdx,
        int stopIdx,
        uint16_t dest
    );

    static bool deleteStop(
        GameState& state,
        const Colonize::GameData& gameData,
        int routeIdx,
        int stopIdx
    );

    static bool addStopCargo(
        GameState& state,
        int routeIdx,
        int stopIdx,
        bool isLoad,
        uint8_t cargoType
    );

    static bool removeStopCargo(
        GameState& state,
        int routeIdx,
        int stopIdx,
        bool isLoad,
        int cargoSlot
    );

    static void onColonyRemoved(
        GameState& state,
        int removedColonyIdx
    );

    static bool assignUnitToTradeRoute(
        GameState& state,
        int unitIndex,
        int routeIdx,
        int initialStopIdx
    );

    static bool hasOnlySingleDistinctPort(
        const Colonize::TradeRouteData& route
    );

    // --- Shared European Market Helpers ---
    static int getEuroBidPrice(
        const GameState& state,
        Colonize::Nation nation,
        Colonize::CargoType cargo
    );

    static void applyMarketVolumeDrift(
        GameState& state,
        const Colonize::GameData& gameData,
        Colonize::Nation nation,
        Colonize::CargoType cargo,
        int deltaTonsExported
    );

    static int sellCargoHoldInEurope(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        int holdSlot,
        bool ignoreBoycott = false
    );

    static int buyCargoInEurope(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        uint8_t cargoType
    );

    // --- Automated Execution Engine ---
    static bool isUnitAtDestination(
        const GameState& state,
        const Colonize::UnitData& unit,
        uint16_t dest
    );

    static TradeRouteMovePlan prepareUnitTradeRouteMove(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        bool forceUpdateTarget = false
    );

    static TradeRouteExecResult completeUnitTradeRouteArrival(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        bool wasBlocked = false
    );

    static TradeRouteExecResult executeUnitTradeRoute(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        bool forceUpdateTarget = false
    );

    static std::vector<TradeRouteExecResult> advanceTradeRouteUnits(
        GameState& state,
        const Colonize::GameData& gameData,
        bool includeHuman = true
    );

    // --- Mapboard Manual Cargo Orders (L, U, O) ---
    static int autoLoadBestCargoAtColony(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        int colonyIndex
    );

    static int findBestHoldToUnloadAtColony(
        const GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex
    );

    static bool dumpCargoHoldOverboard(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        int holdSlot
    );
};

} // namespace Viceroy
