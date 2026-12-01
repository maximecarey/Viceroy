#pragma once

#include "colonize/SaveGame.h"
#include <array>
#include <cstdint>
#include <vector>

namespace Viceroy {
class GameState;
}

namespace Viceroy::AI {

/**
 * DOS VICEROY.EXE internal AI unit order opcodes (UnitData::order 0x10..0x22).
 * Stored alongside human orders (0..9) in UnitData::order.
 */
constexpr uint8_t kOrderAI1  = 0x10; ///< Garrison / Urgent Colony Defense
constexpr uint8_t kOrderAI2  = 0x11; ///< Active Colony Garrison / Militia
constexpr uint8_t kOrderAI3  = 0x12; ///< Distant Exploration / Lost City Rumors
constexpr uint8_t kOrderAI4  = 0x13; ///< Pioneering (Roads, Plowing, Clearing)
constexpr uint8_t kOrderAI5  = 0x14; ///< Settler / Establish New Colony
constexpr uint8_t kOrderAI6  = 0x15; ///< Strategic Reserve / Perimeter Guard
constexpr uint8_t kOrderAI7  = 0x16; ///< Coastal Garrison / Fortification Duty
constexpr uint8_t kOrderAI8  = 0x17; ///< Caravel / Merchantman Coastal Freight
constexpr uint8_t kOrderAI9  = 0x18; ///< Galleon Ocean Freight & Treasure Haul
constexpr uint8_t kOrderAI10 = 0x19; ///< Troopship Military Expedition
constexpr uint8_t kOrderAI11 = 0x1A; ///< Colonist Ferrier / Ferrying Settlers
constexpr uint8_t kOrderAI12 = 0x1B; ///< Warship Escort / Coastal Defense Patrol
constexpr uint8_t kOrderAI13 = 0x1C; ///< Privateer / Raider
constexpr uint8_t kOrderAI14 = 0x1D; ///< Offensive Field Army / Siege Unit
constexpr uint8_t kOrderAI15 = 0x1E; ///< Amphibious Assault / REF Landing Force
constexpr uint8_t kOrderAI16 = 0x1F; ///< Jesuit / Firebrand Missionary
constexpr uint8_t kOrderAI17 = 0x20; ///< Overland Wagon Train Hauling
constexpr uint8_t kOrderAI18 = 0x21; ///< High-Seas Return / Atlantic Crossing
constexpr uint8_t kOrderAI19 = 0x22; ///< Idle / Holding Position

inline bool isAIOrder(uint8_t order) {
    return order >= kOrderAI1 && order <= kOrderAI19;
}

inline int aiOrderIndex(uint8_t order) {
    return isAIOrder(order) ? static_cast<int>(order - kOrderAI1) + 1 : 0;
}

/**
 * High-level goal tags tracked on the AI Blackboard per nation & continent.
 */
enum class AIGoalType {
    None = 0,
    DefendColony,
    AttackColony,
    AttackUnit,
    FoundColony,
    ExploreRumor,
    ImproveLand,
    TransportCargo,
    NavalPatrol,
    Privateer,
    Missionary,
    REFBeachhead,
    WageWar
};

struct AIGoal {
    AIGoalType type = AIGoalType::None;
    int continentId = -1;
    int targetX = -1;
    int targetY = -1;
    int targetEntityIdx = -1;
    int priority = 0;
    int assignedUnitIdx = -1;
    uint8_t desiredAIOrder = kOrderAI19;
};

/**
 * Continental threat/opportunity posture computed in OVL13:09de Stage 1.
 */
enum class ContinentPosture {
    Uncontested = 0,
    Peaceful,
    Cautious,
    Defensive,
    Aggressive,
    REFInvasion
};

struct ContinentSummary {
    int continentId = -1;
    ContinentPosture posture = ContinentPosture::Uncontested;
    int friendlyColonies = 0;
    int friendlyUnits = 0;
    int friendlyStrength = 0;
    int enemyColonies = 0;
    int enemyUnits = 0;
    int enemyStrength = 0;
    bool coastalPortAvailable = false;
};

/**
 * Persistent-in-session bilateral diplomatic bookkeeping between an AI power
 * and another European power (mirroring DOS OVL15:153e runtime state).
 */
struct NationDiplomacyState {
    int reputation = 50;             ///< 0..100 friendliness rating
    int hostileScore = 0;            ///< Accumulated hostility incidents
    int peaceLockTurns = 0;          ///< Remaining cooldown before treaty can break
    bool ceasefireActive = false;
    bool tradeAgreement = false;
    bool firstContactDone = false;
    bool hasGrudge = false;          ///< Bypasses early-game diplomacy grace (OVL15)
    int lastAudienceTurn = -10;
    std::string lastOutcomeDialog;   ///< Outcome dialog key from last audience / scout resolution
    int pendingMercenaryTarget = -1; ///< Target European (0..3) or tribe (4..11) for alliance war
    int pendingMercenaryCost = 0;    ///< Offered gold price for mercenary war declaration
};

/**
 * Per-European-power (0..3) and REF (index 4) blackboard state.
 */
struct NationAIState {
    uint8_t nation = 0;
    std::vector<ContinentSummary> continents;
    std::vector<AIGoal> goals;
    std::array<NationDiplomacyState, Colonize::NUM_NATIONS> diplomacyWith{};
    int kingTaxCooldown = 0;
    int europeMusketsReserve = 0;    ///< Europe Arsenal 50-musket batch reserve (OVL13:5c8c)
    int europeHorsesReserve = 0;     ///< Europe Stable horse head reserve (OVL13:5c8c)
    int lastReportedRebels = 0;      ///< For @OTHERMIGHT / @OTHERLESS tracking (OVL03)
    bool spanishSuccessionHandled = false;
    bool independenceAnnounced = false;
};

/**
 * Per-Native-tribe (0..7) runtime state for grudge, raids, gifts & extinction checks.
 */
struct TribeAIState {
    uint8_t tribe = 0;
    std::array<int, Colonize::NUM_NATIONS> alarmTowardNation{};
    std::array<bool, Colonize::NUM_NATIONS> grudgeWarned{};
    std::array<bool, Colonize::NUM_NATIONS> burnWarned{};
    std::array<bool, Colonize::NUM_NATIONS> hasGrudge{}; ///< Prior provocation enables Tory War Council
    int horsePool = 0;               ///< Tribal bred horse reserve (OVL12:1816)
    bool joinedTories = false;       ///< Joined Crown side during Revolution
    int lastGiftTurn = -10;
    bool extinctNotified = false;
};

/**
 * Shared Blackboard aggregating continent maps, nation states, and tribal states
 * across turns so modular AI strategies collaborate cleanly.
 */
struct AIBlackboard {
    static constexpr int kMaxEuropeanPowers = Colonize::NUM_NATIONS + 1; // 0..3 European + 4 REF
    static constexpr int kMaxTribes = Colonize::NUM_INDIAN_NATIONS;

    std::array<NationAIState, kMaxEuropeanPowers> nations{};
    std::array<TribeAIState, kMaxTribes> tribes{};

    int cachedMapWidth = 0;
    int cachedMapHeight = 0;
    std::vector<int> tileContinentCache; ///< -1 for water, >= 0 for connected land ID

    AIBlackboard() { resetForNewGame(); }

    void resetForNewGame();
    void rebuildContinentCache(const GameState& state);
    int getContinentId(int x, int y) const;
};

} // namespace Viceroy::AI
