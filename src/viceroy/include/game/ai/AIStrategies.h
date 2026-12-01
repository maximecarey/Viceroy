#pragma once

#include "AIBlackboard.h"
#include "AIEventSink.h"
#include "AIPersonality.h"
#include "AIRandom.h"
#include "colonize/GameData.h"

namespace Viceroy {
class GameState;
}

namespace Viceroy::AI {

/**
 * Dependency-injected execution context shared across all pluggable AI
 * strategies during a single turn or interactive diplomatic resolution.
 */
struct AIContext {
    GameState& state;
    const Colonize::GameData& gameData;
    AIBlackboard& blackboard;
    IAIRandomSource& rng;
    IAIEventSink& eventSink;
    AITurnReport& report;
    bool cheatMapRevealed = false;
};

/**
 * Evaluates map tiles for AI colony founding (OVL13:03ce / OVL13:0653).
 */
class ISiteEvaluator {
public:
    virtual ~ISiteEvaluator() = default;

    virtual int evaluateColonySite(
        const AIContext& ctx,
        int nation,
        int x,
        int y,
        const IEuropeanPersonality& personality
    ) const = 0;

    virtual bool findBestColonySite(
        const AIContext& ctx,
        int nation,
        int originX,
        int originY,
        int maxRadius,
        const IEuropeanPersonality& personality,
        int& outX,
        int& outY,
        int& outScore
    ) const = 0;
};

/**
 * Manages AI colony citizen job assignment, 22-step building prioritization,
 * rush buying, and local equipping (OVL14:0000..035e).
 */
class IColonyGovernor {
public:
    virtual ~IColonyGovernor() = default;

    virtual void governColony(
        AIContext& ctx,
        int nation,
        int colonyIndex,
        const IEuropeanPersonality& personality
    ) = 0;

    virtual int selectNextBuildingProject(
        const AIContext& ctx,
        int nation,
        int colonyIndex,
        const IEuropeanPersonality& personality
    ) const = 0;
};

/**
 * Handles Europe subsidies, ship procurement, arsenal reserves, immigrant
 * dock recruiting, and Atlantic dispatch (OVL13:5c8c).
 */
class IEuropeLogisticsStrategy {
public:
    virtual ~IEuropeLogisticsStrategy() = default;

    virtual void manageEuropeAndSubsidies(
        AIContext& ctx,
        int nation,
        const IEuropeanPersonality& personality
    ) = 0;
};

/**
 * Computes continental posture, matches unit AI orders AI1..AI19, executes
 * tactical moves/combat, and commands REF amphibious invasions (OVL13:09de).
 */
class IUnitTacticsStrategy {
public:
    virtual ~IUnitTacticsStrategy() = default;

    virtual void executeContinentalTactics(
        AIContext& ctx,
        int nation,
        const IEuropeanPersonality& personality
    ) = 0;

    virtual void executeREFInvasion(AIContext& ctx) = 0;
};

/**
 * Manages European-to-European diplomacy audiences, King's foreign wars,
 * Spanish succession, rival independence, and Scout/Ship colony visits
 * (OVL15 / OVL04 / OVL06 / OVL03).
 */
class IEuropeanDiplomacyStrategy {
public:
    virtual ~IEuropeanDiplomacyStrategy() = default;

    virtual void evaluateTurnDiplomacy(
        AIContext& ctx,
        int nation,
        const IEuropeanPersonality& personality
    ) = 0;

    virtual void evaluateMacroEvents(AIContext& ctx) = 0;

    virtual void initiateEuropeanAudience(
        AIContext& ctx,
        int aiNation,
        int humanNation,
        const IEuropeanPersonality& personality
    ) = 0;

    virtual bool checkFirstContact(
        AIContext& ctx,
        int aiNation,
        int humanNation,
        const IEuropeanPersonality& personality
    ) {
        (void)ctx;
        (void)aiNation;
        (void)humanNation;
        (void)personality;
        return false;
    }

    virtual void resolveScoutColonyEntry(
        AIContext& ctx,
        int unitIndex,
        int colonyIndex
    ) = 0;

    virtual void resolveMerchantColonyEntry(
        AIContext& ctx,
        int unitIndex,
        int colonyIndex
    ) = 0;
};

/**
 * Manages Native village diplomacy audiences, skill teaching, peace talks,
 * and gift/tribute interactions (OVL15 / OVL12).
 */
class INativeDiplomacyStrategy {
public:
    virtual ~INativeDiplomacyStrategy() = default;

    virtual void initiateChiefAudience(
        AIContext& ctx,
        int unitIndex,
        int villageIndex,
        const INativePersonality& personality
    ) = 0;

    virtual void evaluateGiftOrWarning(
        AIContext& ctx,
        int tribeId,
        int villageIndex,
        int targetNation,
        const INativePersonality& personality
    ) = 0;
};

/**
 * Orchestrates a Native American tribe's turn: village growth, alarm updates,
 * 9-direction brave patrolling/raiding/ambush, and extinction checks (OVL12 / OVL16).
 */
class INativeTribeController {
public:
    virtual ~INativeTribeController() = default;

    virtual void executeNativeTurn(
        AIContext& ctx,
        int tribeId,
        const INativePersonality& personality
    ) = 0;
};

/**
 * Orchestrates the 5-stage European nation AI turn (OVL13:6d16).
 */
class IEuropeanNationController {
public:
    virtual ~IEuropeanNationController() = default;

    virtual void executeNationTurn(
        AIContext& ctx,
        int nation,
        const IEuropeanPersonality& personality
    ) = 0;
};

} // namespace Viceroy::AI
