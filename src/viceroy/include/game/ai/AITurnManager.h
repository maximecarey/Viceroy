#pragma once

#include "AIBlackboard.h"
#include "AIEventSink.h"
#include "AIPersonality.h"
#include "AIRandom.h"
#include "AIStrategies.h"
#include <array>
#include <memory>
#include <string>

namespace Viceroy::AI {

/**
 * Public Facade coordinating European, Native American, and REF AI execution
 * plus interactive diplomacy & colony-visit resolution. All personalities and
 * sub-strategies are swappable at runtime.
 */
class AITurnManager {
public:
    AITurnManager();
    ~AITurnManager();

    AITurnManager(const AITurnManager&) = delete;
    AITurnManager& operator=(const AITurnManager&) = delete;

    /**
     * Initialize classic leader/tribal personalities from GameData and rebuild
     * continental map partitions cleanly for a newly started or loaded game.
     */
    void initializeDefaults(const GameState& state, const Colonize::GameData& gameData);

    // --- Swappable Personalities & Registry ---
    AIPersonalityRegistry& getRegistry() { return registry_; }
    const AIPersonalityRegistry& getRegistry() const { return registry_; }

    void setEuropeanPersonality(int nation, std::shared_ptr<IEuropeanPersonality> personality);
    bool setEuropeanPersonalityById(
        int nation,
        const std::string& id,
        const Colonize::GameData& gameData,
        Colonize::Difficulty difficulty = Colonize::Difficulty::Explorer
    );
    std::shared_ptr<IEuropeanPersonality> getEuropeanPersonality(int nation) const;

    void setNativePersonality(int tribe, std::shared_ptr<INativePersonality> personality);
    bool setNativePersonalityById(
        int tribe,
        const std::string& id,
        const Colonize::GameData& gameData,
        Colonize::Difficulty difficulty = Colonize::Difficulty::Explorer
    );
    std::shared_ptr<INativePersonality> getNativePersonality(int tribe) const;

    // --- Dependency Injection for Pluggable Strategies & RNG ---
    void setSiteEvaluator(std::unique_ptr<ISiteEvaluator> evaluator);
    void setColonyGovernor(std::unique_ptr<IColonyGovernor> governor);
    void setEuropeLogistics(std::unique_ptr<IEuropeLogisticsStrategy> logistics);
    void setUnitTactics(std::unique_ptr<IUnitTacticsStrategy> tactics);
    void setDiplomacyStrategy(std::unique_ptr<IEuropeanDiplomacyStrategy> diplomacy);
    void setNativeController(std::unique_ptr<INativeTribeController> nativeController);
    void setNativeDiplomacy(std::unique_ptr<INativeDiplomacyStrategy> nativeDiplomacy);
    void setEuropeanController(std::unique_ptr<IEuropeanNationController> europeanController);
    void setRandomSource(std::unique_ptr<IAIRandomSource> rng);

    // --- Visibility Rules (MS-DOS VICEROY.EXE 0x03f15a..0x03f2aa) ---
    /**
     * Determine whether an AI unit move/combat step from (fromX, fromY) to (toX, toY)
     * is visible to the human player according to MS-DOS Colonization rules:
     * - Cheat reveal map makes all moves observed.
     * - Otherwise either endpoint must be within Chebyshev distance <= 1 of an
     *   on-map non-REF human unit or human colony (classic MS-DOS rule), or
     *   within the configurable GameState::getForeignMoveSightRadius() when at least
     *   one endpoint is explored under Fog of War.
     * - Combat encounters bypass showIndianMoves / showForeignMoves toggles.
     * - Non-combat moves respect showIndianMoves (owner >= 4) and showForeignMoves (owner < 4).
     */
    static bool isForeignMoveVisibleToPlayer(
        const GameState& state,
        uint8_t movingOwner,
        int fromX, int fromY,
        int toX, int toY,
        bool isCombat = false,
        bool cheatReveal = false
    );

    // --- Turn Execution ---
    /**
     * Run a full autonomous turn for all active AI European nations (0..3),
     * all Native tribes (0..7), REF forces (if Revolution active), and macro events.
     */
    AITurnReport executeAITurn(
        GameState& state,
        const Colonize::GameData& gameData,
        IAIEventSink* sink = nullptr,
        bool cheatMapRevealed = false
    );

    AITurnReport executeNativeTribeTurn(
        GameState& state,
        const Colonize::GameData& gameData,
        int tribeId,
        IAIEventSink* sink = nullptr,
        bool cheatMapRevealed = false
    );

    AITurnReport executeEuropeanNationTurn(
        GameState& state,
        const Colonize::GameData& gameData,
        int nation,
        IAIEventSink* sink = nullptr,
        bool cheatMapRevealed = false
    );

    AITurnReport executeREFTurn(
        GameState& state,
        const Colonize::GameData& gameData,
        IAIEventSink* sink = nullptr,
        bool cheatMapRevealed = false
    );

    AITurnReport executeMacroEvents(
        GameState& state,
        const Colonize::GameData& gameData,
        IAIEventSink* sink = nullptr,
        bool cheatMapRevealed = false
    );

    // --- Interactive Diplomatic & Visit Entry Points ---
    AITurnReport openEuropeanAudience(
        GameState& state,
        const Colonize::GameData& gameData,
        int aiNation,
        int humanNation,
        IAIEventSink* sink = nullptr
    );

    /**
     * Evaluate MS-DOS OVL15 land-to-land adjacency diplomacy after a human unit move.
     * Fires @HELLOFIRST/@PEACEMANLY (on first land contact) only when the moving
     * human unit is a non-naval unit on a land tile adjacent (Chebyshev <= 1)
     * to another European power's land unit or colony.
     */
    AITurnReport handleEuropeanLandEncounter(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        IAIEventSink* sink = nullptr
    );

    AITurnReport handleScoutColonyEntry(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        int colonyIndex,
        IAIEventSink* sink = nullptr
    );

    AITurnReport handleMerchantColonyEntry(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        int colonyIndex,
        IAIEventSink* sink = nullptr
    );

    AITurnReport handleChiefAudience(
        GameState& state,
        const Colonize::GameData& gameData,
        int unitIndex,
        int villageIndex,
        IAIEventSink* sink = nullptr
    );

    // --- Blackboard Inspection ---
    AIBlackboard& getBlackboard() { return blackboard_; }
    const AIBlackboard& getBlackboard() const { return blackboard_; }

private:
    AIBlackboard blackboard_;
    AIPersonalityRegistry registry_;

    std::array<std::shared_ptr<IEuropeanPersonality>, 4> europeanPersonalities_{};
    std::array<std::shared_ptr<INativePersonality>, 8> nativePersonalities_{};

    std::unique_ptr<IAIRandomSource> rng_;
    std::unique_ptr<ISiteEvaluator> siteEvaluator_;
    std::unique_ptr<IColonyGovernor> colonyGovernor_;
    std::unique_ptr<IEuropeLogisticsStrategy> europeLogistics_;
    std::unique_ptr<IUnitTacticsStrategy> unitTactics_;
    std::unique_ptr<IEuropeanDiplomacyStrategy> diplomacyStrategy_;
    std::unique_ptr<INativeTribeController> nativeController_;
    INativeDiplomacyStrategy* nativeDiplomacyPtr_ = nullptr;
    std::unique_ptr<INativeDiplomacyStrategy> ownedNativeDiplomacy_;
    std::unique_ptr<IEuropeanNationController> europeanController_;

    bool defaultsInitialized_ = false;

    void ensureInitialized(const GameState& state, const Colonize::GameData& gameData);
    void rewireEuropeanController();
};

} // namespace Viceroy::AI
