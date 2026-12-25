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
    TooManyUnits,
    TimeScaleChange,
    RetiringSoon,
    MandatoryRetirement,
    LoseNoColonies,
    MineDepleted,
    TreasureDelivered,
    BrewsterRecruitChoice,
    NewImmigrant,
    ShipArrivedEurope,
    RoyalEvent,
    TutorialHint,
    SonsOfLibertyChange,
    RawMaterialShortage,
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
    std::string extraString0;
    std::string extraString1;
    std::string extraString2;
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

struct NativeContactResult {
    std::optional<WoodcutEvent> woodcut;
    std::vector<int> newlyMetTribes; ///< Normalized tribe indices (0..7) whose met bit 0x20 transitioned 0 -> 1.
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
     * Checks for instant map exploration woodcut triggers (e.g. Pacific Ocean, Meeting Natives)
     * and returns any newly contacted Native American tribes (0..7).
     * When actingNation >= 0, only triggers if actingNation is the human player.
     */
    static NativeContactResult checkMapExploreMilestonesWithContacts(
        GameState& state,
        int revealedTileX,
        int revealedTileY,
        bool isNavalUnit = false,
        int actingNation = -1
    );

    /**
     * Checks for instant map exploration woodcut triggers (e.g. Pacific Ocean, Meeting Natives).
     * When actingNation >= 0, only triggers if actingNation is the human player.
     */
    static std::optional<WoodcutEvent> checkMapExploreMilestones(
        GameState& state,
        int revealedTileX,
        int revealedTileY,
        bool isNavalUnit = false,
        int actingNation = -1
    );

    /**
     * Checks whether a native brave moving onto (braveX, braveY) establishes
     * first land contact with any human ground unit or colony on land, returning
     * both any triggered woodcut and newly met tribe indices (0..7).
     */
    static NativeContactResult checkNativeContactFromBraveMoveDetailed(
        GameState& state,
        const Colonize::GameData& gameData,
        int braveX,
        int braveY,
        uint8_t braveOwner
    );

    /**
     * Checks whether a native brave moving onto (braveX, braveY) establishes
     * first land contact with any human ground unit or colony on land.
     */
    static std::optional<WoodcutEvent> checkNativeContactFromBraveMove(
        GameState& state,
        const Colonize::GameData& gameData,
        int braveX,
        int braveY,
        uint8_t braveOwner
    );

    /**
     * Helper to test if a water tile is part of the Pacific Ocean (western ocean contiguous to x=0).
     */
    static bool isPacificOceanTile(
        const GameState& state,
        int x, int y
    );

    /**
     * Marks a Mountain Silver Deposit tile as depleted (layer1 |= 0x04).
     * @return True if the tile was newly depleted, false if already depleted or out of bounds.
     */
    static bool depleteSilverMine(
        GameState& state,
        int tileX, int tileY
    );

    /**
     * Exact DOS cross threshold required for next European immigrant
     * (VICEROY.EXE:0x35BD0..0x35CB4) plus base crosses/turn (+2 or -2 * dockCount).
     */
    static int calculateCrossesNeeded(
        const GameState& state,
        Colonize::Nation nation,
        int* outBaseCrosses = nullptr
    );

    struct RoyalPetitionOutcome {
        std::string dialogName;
        int taxDelta = 0;
    };

    /**
     * Exact DOS interval between Royal Tax checks (VICEROY.EXE 0x35F73).
     */
    static int calculateRoyalTaxInterval(
        int year,
        Colonize::Difficulty difficulty,
        bool isHuman = true
    );

    /**
     * Exact DOS Royal Tax pressure score (VICEROY.EXE 0x36002).
     */
    static int calculateRoyalTaxPressure(
        int roll1To1000,
        uint32_t gold,
        int rebelSentimentPct,
        int taxRate,
        int colonyCount,
        int turn
    );

    /**
     * Exact DOS Royal Grant (@KINGFUND) gold amount & tax increase (VICEROY.EXE 0x348CA).
     */
    static int calculateRoyalGrant(
        uint8_t grantCount,
        Colonize::Difficulty difficulty,
        bool isHuman,
        int& outTaxIncrease
    );

    /**
     * Exact DOS Crown tax petition response (@KINGLOWER / @KINGRAISE / @KINGNOTHING, 0x3496E).
     */
    static RoyalPetitionOutcome evaluateRoyalTaxPetition(
        uint8_t curTax,
        int turn,
        Colonize::Difficulty difficulty,
        int rollChance = -1,
        int rollAmount = -1
    );
};

} // namespace Viceroy
