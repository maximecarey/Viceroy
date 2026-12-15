#pragma once

#include "colonize/SaveGame.h"
#include "screens/WoodcutScreen.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Viceroy::AI {

/**
 * Classification of user-facing dialogs, alerts, and interactive audiences
 * emitted by the European, Native, King, REF, and Diplomacy AI subsystems.
 */
enum class AIDiplomacyPromptKind {
    EuropeanFirstContact,
    EuropeanAudience,
    EuropeanTradeVisit,
    NativeFirstContact,
    NativeChiefAudience,
    NativeGiftOffer,
    NativeRaidAlert,
    KingForeignWarDecree,
    SpanishSuccession,
    RivalIndependenceEvent,
    VictoryDefeatNotification
};

/**
 * Payload bridging AI decisions/diplomacy encounters with either the SDL
 * Dialog system (via TurnAlert / GameScreen) or headless unit test collectors.
 */
struct AIDiplomacyPrompt {
    AIDiplomacyPromptKind kind = AIDiplomacyPromptKind::EuropeanAudience;
    std::string dialogName;     ///< GAME.TXT @SECTION key (e.g. "OFFERPEACE", "CHIEFWELCOME")
    int actorNation = -1;       ///< Acting European nation (0-3) or REF (4), -1 if Native
    int targetNation = 0;       ///< Receiving European nation (usually human nation)
    int tribeId = -1;           ///< Native tribe ID (0-7), -1 if European
    int villageIndex = -1;      ///< Relevant village index in GameState::getTribes()
    int colonyIndex = -1;       ///< Relevant colony index in GameState::getColonies()
    int unitIndex = -1;         ///< Acting/target unit index in GameState::getUnits()
    int afterMoveIndex = -1;    ///< Number of moves in AITurnReport::visibleMoves preceding this prompt (-1 = after all moves)
    int goldAmount = 0;         ///< Offered gift, tribute, demand, or plunder amount
    int cargoType = -1;         ///< Cargo type index (-1 if none)
    int cargoAmount = 0;        ///< Tonnage of gift/trade/plunder
    int skillProfession = -1;   ///< Skill profession taught at Native village (-1 if none)
    std::string advisorAsset;   ///< Optional portrait override (e.g. "MCH0.SS", "KING.SS")
    int dismissOptionIndex = 0; ///< Option index equivalent to ESC/dismissal
    std::vector<std::string> stringTokens; ///< %STRING0..%STRINGN substitutions
    std::vector<int> numberTokens;         ///< %NUMBER0..%NUMBERN substitutions
    std::function<void(int optionIndex)> onResponse; ///< Optional interactive resolution hook
};

/**
 * Recorded AI unit movement step (consumed for visible move animation or telemetry).
 */
struct AIMoveEvent {
    uint8_t owner = 0;
    int unitIndex = -1;
    int fromX = -1;
    int fromY = -1;
    int toX = -1;
    int toY = -1;
    uint8_t aiOrder = 0;
    Colonize::UnitData unitSnapshot{};
    bool isCombat = false;
    bool visibleToHuman = false;
};

/**
 * Aggregated per-turn telemetry and UI prompt summary produced by AITurnManager.
 */
struct AITurnReport {
    int turnNumber = 0;
    int activeNationsProcessed = 0;
    int nativeTribesProcessed = 0;
    int coloniesFounded = 0;
    int unitsMoved = 0;
    int battlesInitiated = 0;
    int shipsDispatched = 0;
    int raidsExecuted = 0;
    std::vector<AIMoveEvent> visibleMoves;
    std::vector<AIDiplomacyPrompt> prompts;
    std::vector<WoodcutEvent> woodcutEvents;
};

/**
 * Observer interface decoupling AI decision engines from SDL/GameScreen UI.
 */
class IAIEventSink {
public:
    virtual ~IAIEventSink() = default;

    virtual void onAIMove(const AIMoveEvent& move) = 0;
    virtual void onDiplomacyPrompt(const AIDiplomacyPrompt& prompt) = 0;
};

/**
 * No-op event sink for silent background execution.
 */
class NullAIEventSink final : public IAIEventSink {
public:
    void onAIMove(const AIMoveEvent&) override {}
    void onDiplomacyPrompt(const AIDiplomacyPrompt&) override {}
};

/**
 * In-memory collector sink used by TurnSystem and CTest harnesses.
 */
class CollectingAIEventSink final : public IAIEventSink {
public:
    void onAIMove(const AIMoveEvent& move) override {
        moves_.push_back(move);
    }

    void onDiplomacyPrompt(const AIDiplomacyPrompt& prompt) override {
        prompts_.push_back(prompt);
    }

    void clear() {
        moves_.clear();
        prompts_.clear();
    }

    const std::vector<AIMoveEvent>& getMoves() const { return moves_; }
    const std::vector<AIDiplomacyPrompt>& getPrompts() const { return prompts_; }

private:
    std::vector<AIMoveEvent> moves_;
    std::vector<AIDiplomacyPrompt> prompts_;
};

} // namespace Viceroy::AI
