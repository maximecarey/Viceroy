#pragma once

#include "GameState.h"
#include "colonize/GameData.h"
#include "game/CombatSystem.h"
#include "game/ai/AIEventSink.h"
#include "screens/WoodcutScreen.h"
#include <string>
#include <vector>
#include <optional>

namespace Viceroy::AI {
class AITurnManager;
}

namespace Viceroy {

enum class TurnAlertKind {
    BuildingCompleted,
    NewColonistBorn,
    ColonyStarvation,
    ColonyVanished,
    FoodDepleting,
    WarehouseExceeded,
    PioneerClearedForest,
    WoodcutMilestone,
    RebelMajority,
    RebelUnanimous,
    ToryInefficient,
    ToryEfficient,
    ColonistEducated,
    NeedTools,
    AlreadyHave,
    TaxHikeDemand,
    FoundingFatherNomination,
    FoundingFatherElected,
    ConvertsLostFaith,
    MercenaryOffer,
    RevolutionIndependence,
    RevolutionMobilize,
    RevolutionSeizure,
    RevolutionAmbushHint,
    RevolutionInvasionWave,
    RevolutionToryUprising,
    KingBuyForce,
    InterventionConsidered,
    ForeignIntervention,
    InterventionForceArrived,
    RevolutionDefeatColonies,
    RevolutionDefeatPorts,
    RevolutionDefeatPopulation,
    RevolutionWarningPorts,
    RevolutionWarningColonies,
    RevolutionWarningPopulation,
    RevolutionVictory,
    GameOver,
    CargoReady,
    NoMoreWagons,
    TradeRouteLoop,
    TradeRouteEuropeBlocked,
    AIEvent
};

struct TurnAlert {
    TurnAlertKind kind{TurnAlertKind::BuildingCompleted};
    std::string dialogName;
    std::string title;
    std::string message;
    std::string placeholderString0;
    std::string placeholderString1;
    std::string placeholderString2;
    std::string placeholderString3;
    std::string placeholderString4;
    uint32_t placeholderNumber0 = 0;
    uint32_t placeholderNumber1 = 0;
    uint32_t placeholderNumber2 = 0;
    int colonyIndex = -1;
    int tileX = -1;
    int tileY = -1;
    int targetUnitIndex = -1;
    int fatherId = -1;
    MercenaryPackage mercenaryPackage{};
    WoodcutEvent woodcutEvent = WoodcutEvent::NewWorld;
    std::optional<AI::AIDiplomacyPrompt> aiPrompt;
};

struct TurnExecutionResult {
    uint16_t turn = 0;
    uint16_t year = 1492;
    bool isAutumn = false;
    bool isGameOver = false;
    std::vector<TurnAlert> alerts;
    std::vector<WoodcutEvent> woodcutEvents;
    std::vector<std::string> statusMessages;
};

class TurnSystem {
public:
    /**
     * Advance the game calendar according to classic Colonization rules:
     * - Phase 1 (1492–1600): 1 turn = 1 year (108 turns, autumn = 0 / Spring).
     * - Phase 2 (1600–1850): 2 turns per year (Spring and Autumn).
     */
    static void advanceCalendar(GameState& state);

    /**
     * Check if game turn limit has been reached:
     * - Year 1800 (turn 508): Normal game limit if independence not declared.
     * - Year 1850 (turn 608): Hard cutoff / extension limit during revolution.
     */
    static bool isGameOver(const GameState& state);

    /**
     * Checks if the human player has any movable units remaining.
     */
    static bool hasMovableUnits(
        const GameState& state,
        const Colonize::GameData* gameData = nullptr
    );

    /**
     * Executes turn progression:
     * 1. Colony production, growth, starvation, warehouse capacity/spoilage, building completion.
     * 2. Unit turn reset (movement allowances, pioneer work, fortify upgrades, auto-sentry on boats).
     * 3. Woodcut milestone events checking.
     * 4. Calendar advancement.
     */
    static TurnExecutionResult advanceTurn(
        GameState& state,
        const Colonize::GameData& gameData
    );

    /**
     * Execute full end-of-turn sequence including autonomous European, Native,
     * REF, and Diplomacy AI passes when an AITurnManager is provided.
     */
    static TurnExecutionResult advanceTurn(
        GameState& state,
        const Colonize::GameData& gameData,
        AI::AITurnManager* aiManager,
        bool deferHumanAutoMoves = false,
        bool deferAITurn = false
    );

    /**
     * Checks for instant map exploration woodcut triggers (e.g. Pacific Ocean).
     */
    static std::optional<WoodcutEvent> checkMapExploreMilestones(
        GameState& state,
        int revealedTileX,
        int revealedTileY
    );

    /**
     * Helper to test if a water tile is part of the Pacific Ocean (western ocean contiguous to x=0).
     */
    static bool isPacificOceanTile(
        const GameState& state,
        int x, int y
    );
};

} // namespace Viceroy
