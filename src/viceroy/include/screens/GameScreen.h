#pragma once

#include "Dialog.h"
#include "GameAction.h"
#include "GameMenu.h"
#include "MapViewportWidget.h"
#include "SidePanelWidget.h"
#include "Screen.h"
#include "GameState.h"
#include "ExplorationSystem.h"
#include "game/NativeSystem.h"
#include "SaveGameLoader.h"
#include "game/MovementAnimationConstants.h"
#include "game/TradeRouteSystem.h"
#include "game/TurnSystem.h"
#include "game/UnitActionSystem.h"
#include "game/CombatSystem.h"
#include "game/ai/AIEventSink.h"
#include "rendering/UnitRenderer.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace Viceroy::AI {
class AITurnManager;
struct AIDiplomacyPrompt;
}

namespace Viceroy {


/**
 * Main game screen - displays the game world and handles gameplay.
 * Owns the GameState for the current game session.
 */
class GameScreen : public Screen {
public:
    enum class ActionSource {
        Menu,
        Shortcut,
    };

    struct Action {
        ActionId id = ActionId::None;
        ActionSource source = ActionSource::Menu;

        static Action fromMenu(ActionId actionId) {
            return Action{actionId, ActionSource::Menu};
        }

        static Action fromShortcut(ActionId actionId) {
            return Action{actionId, ActionSource::Shortcut};
        }
    };

    /**
     * Create a new game screen with the given game state.
     * @param gameState The game state (takes ownership).
     */
    explicit GameScreen(std::unique_ptr<GameState> gameState);
    
    ~GameScreen() override;
    
    // Screen interface
    void onEnter() override;
    void onExit() override;
    void onResume() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    ScreenResult update(float deltaTime) override;
    void render(SDL_Renderer* renderer) override;
    bool isResponsiveFullWindow() const override { return true; }
    bool wantsTextInput() const override { return _activeDialog && _activeDialog->hasFocusedTextInput(); }
    
    /**
     * Get the current game state.
     */
    GameState* getGameState() { return _gameState.get(); }
    const GameState* getGameState() const { return _gameState.get(); }

    bool hasActiveDialog() const { return _activeDialog != nullptr; }
    Dialog* getActiveDialog() { return _activeDialog.get(); }
    const Dialog* getActiveDialog() const { return _activeDialog.get(); }
    float getViewportScrollX() const { return _mapViewport.getScrollTileX(); }
    float getViewportScrollY() const { return _mapViewport.getScrollTileY(); }
    SidePanelWidget& getSidePanel() { return _sidePanel; }
    const SidePanelWidget& getSidePanel() const { return _sidePanel; }
    void openLoadGameDialog();
    void openPickMusicDialog();
    void openPickIndependenceDialog();
    void openPickMilitaryDialog();
    void openPickIndianDialog();
    void openColonyScreen(int colonyIndex, int initialViewMode = -1, std::function<void()> onClose = nullptr, int initialSelectedUnit = -1);
    void openTileUnitSelectionDialog(int tileX, int tileY, const std::vector<int>& unitIndices);
    void promptLandfallDialog(int shipUnitIndex, int targetX, int targetY);
    bool isAwaitingEndOfTurn() const { return _awaitingEndOfTurn; }
    bool isUnitMoveAnimating() const { return _moveAnim.isActive(); }
    void getEffectiveMoveDurations(float& outTranslationSec, float& outPauseSec) const;
    bool isProcessingAITurn() const { return _aiPlayback.active; }
    void endTurn();
    void executeDragMove(int targetX, int targetY, bool goToEurope = false);

    using CustomMenuActionHandler = std::function<void(const std::string& itemId)>;
    void registerCustomMenuAction(const std::string& actionName, CustomMenuActionHandler handler);
    void unregisterCustomMenuAction(const std::string& actionName);
    const GameMenu& getMenu() const { return _menu; }
    GameMenu& getMenu() { return _menu; }

private:
    void openGameOptionsDialog();
    void openColonyReportOptionsDialog();
    void openSoundOptionsDialog();
    void openSaveGameDialog();
    void openDeclareDialog();
    void openRetireDialog();
    void openExitToDosDialog();
    void openFindColonyDialog();
    void openBuildColonyDialog();
    void openSailToPortDialog();
    void openTravelPlaceDialog();
    void openTradeStartDialog();
    void openTradeSelectDialog();
    void openTradeDeleteDialog();
    void openBeginTradeRouteDialog();
    void openOverboardDialog();
    void handleLoadCargoAction();
    void handleUnloadCargoAction();
    void openTradeRouteCreateStop1Dialog(uint16_t stop0Dest, uint8_t routeType, const std::string& routeName, size_t pageStart = 0);
    void openPaginatedTradeColonyDialog(const std::string& dialogName, int number0, const std::vector<uint16_t>& dests, size_t pageStart, std::function<void(uint16_t)> onPicked);
    void enqueueStatusMessages(const std::vector<std::string>& msgs);
    void showStatusMessage(const std::string& msg);
    void openSureDisbandDialog();
    void openRuntimeToolsDialog();
    void focusAdviserUnitOrEurope(int unitIdx);
    bool tryMoveActiveUnitStep(int dx, int dy);
    bool isPersistentOptionsDialog(const Dialog& dialog) const;
    void loadPersistentDialogState(Dialog& dialog);
    void savePersistentDialogState(Dialog& dialog);
    void closeActiveDialog();
    void registerDialogCallbacks();
    void unregisterDialogCallbacks();
    void onGameOptionsDialogActivated(Dialog& dialog, int optionIndex);
    void onColonyReportOptionsDialogActivated(Dialog& dialog, int optionIndex);
    void onSoundOptionsDialogActivated(Dialog& dialog, int optionIndex);
    void onPickMusicDialogActivated(Dialog& dialog, int optionIndex);
    void onPickIndependenceDialogActivated(Dialog& dialog, int optionIndex);
    void onPickMilitaryDialogActivated(Dialog& dialog, int optionIndex);
    void onPickIndianDialogActivated(Dialog& dialog, int optionIndex);
    void onSaveGameDialogActivated(Dialog& dialog, int optionIndex);
    void onLoadGameDialogActivated(Dialog& dialog, int optionIndex);
    void onNewVsvSaveDialogActivated(Dialog& dialog, int optionIndex);
    void onOverwriteSaveDialogActivated(Dialog& dialog, int optionIndex);
    void onDeleteSaveDialogActivated(Dialog& dialog, int optionIndex);
    void openDeleteSaveDialog(const SaveSlotInfo& slot, bool returnToSaveDialog);
    void onDeclareDialogActivated(Dialog& dialog, int optionIndex);
    void executeDeclarationOfIndependence(const std::string& leaderName);
    void onRetireDialogActivated(Dialog& dialog, int optionIndex);
    void onExitToDosDialogActivated(Dialog& dialog, int optionIndex);
    void onFindColonyDialogActivated(Dialog& dialog, int optionIndex);
    void onBuildColonyDialogActivated(Dialog& dialog, int optionIndex);
    void promptIndianLandOrColonyName(int unitIndex, const UnitActionSystem::FoundColonyCheckResult& check);
    void promptColonyNameDialog(int unitIndex);
    void finalizeFoundColony(int unitIndex, const std::string& name);
    void triggerNewWorldDiscovery();
    void promptLandHoDialog();
    void promptSailHomeDialog(int unitIndex);
    void onSailToPortDialogActivated(Dialog& dialog, int optionIndex);
    void onTravelPlaceDialogActivated(Dialog& dialog, int optionIndex);
    void onTradeStartDialogActivated(Dialog& dialog, int optionIndex);
    void onTradeSelectDialogActivated(Dialog& dialog, int optionIndex);
    void onTradeDeleteDialogActivated(Dialog& dialog, int optionIndex);
    void onSureDisbandDialogActivated(Dialog& dialog, int optionIndex);
    GameState& gameState();
    const GameState& gameState() const;
    bool isLocalTurn() const;
    SDL_Point getFocusTile() const;
    void openDialogByName(const std::string& dialogName);
    void openCheatToolsMenu(ActionId id);
    void dispatch(const Action& action);
    void reduce(const Action& action);
    void dispatchCustomMenuAction(const std::string& actionName, const std::string& itemId);
    void updateMenuItemState();
    void initCursors();
    void cleanupCursors();

    struct UnitMoveAnimation {
        enum class Phase {
            None,
            Translating,
            Pausing
        };

        Phase phase = Phase::None;
        int unitIndex = -1;
        int fromX = 0;
        int fromY = 0;
        int toX = 0;
        int toY = 0;
        float elapsed = 0.0f;
        float translationDuration = kUnitMoveTranslationDurationSec;
        float pauseDuration = kUnitMoveStepPauseDurationSec;

        std::vector<SDL_Point> remainingSteps;
        bool isGoTo = false;
        bool goToEurope = false;
        bool isTradeRoute = false;
        bool tradeRouteToEurope = false;
        bool wasBlocked = false;
        int gotoTargetX = -1;
        int gotoTargetY = -1;
        bool isLandfall = false;
        int landfallTargetX = -1;
        int landfallTargetY = -1;
        RumorResolution pendingRumor;
        int pendingVillageIndex = -1;
        int villageUnitIndex = -1;
        int pendingVillagePreEntryMoves = -1;
        bool pendingSailHome = false;
        int sailHomeUnitIndex = -1;
        bool pendingAutoSailEurope = false;
        bool pendingLandfall = false;
        int landfallUnitIndex = -1;
        int pendingTreasureUnitIndex = -1;
        int pendingTreasureColonyIndex = -1;
        bool pendingBombardment = false;
        CombatResult pendingBombardResult;
        std::optional<WoodcutEvent> pendingWoodcut;
        std::vector<int> pendingNativeContacts;

        bool isActive() const { return phase != Phase::None; }

        float getProgress() const {
            if (phase == Phase::Translating && translationDuration > 0.0f) {
                return std::clamp(elapsed / translationDuration, 0.0f, 1.0f);
            }
            return 1.0f;
        }

        float getCurrentTileX() const {
            const float alpha = getProgress();
            return static_cast<float>(fromX) + alpha * static_cast<float>(toX - fromX);
        }

        float getCurrentTileY() const {
            const float alpha = getProgress();
            return static_cast<float>(fromY) + alpha * static_cast<float>(toY - fromY);
        }
    };

    struct CombatAnimationState {
        bool active = false;
        int attackerUnitIndex = -1;
        int fromX = 0;
        int fromY = 0;
        int toX = 0;
        int toY = 0;
        float elapsed = 0.0f;
        float duration = 0.30f;
        std::optional<CombatResult> pendingResult;
    };
    CombatAnimationState _combatAnim;

    void startUnitMoveAnimation(int unitIndex, int fromX, int fromY, int toX, int toY,
                                const std::vector<SDL_Point>& remainingSteps, bool isGoTo,
                                int gotoTargetX = -1, int gotoTargetY = -1,
                                bool isLandfall = false, int landfallTargetX = -1, int landfallTargetY = -1,
                                bool isTradeRoute = false, bool tradeRouteToEurope = false,
                                bool goToEurope = false);
    void updateUnitMoveAnimation(float deltaTime);
    void finishUnitMoveAnimation();
    void cancelUnitMoveAnimation();
    void processNextAutoMoveUnit();
    void presentTradeRouteAlert(const TradeRouteExecResult& res, std::function<void()> onDone, bool usePendingDialog = false);
    bool startTradeRouteUnitMove(int unitIndex, bool forceUpdateTarget, bool usePendingDialog = false);
    void startAITurnPhase();
    void advanceAITurnPhase();
    void updateAIMoveAnimation(float deltaTime);
    void applyAIPlaybackMoveUpdate(int idx, const AI::AIMoveEvent& moveEv);
    void cancelAITurnPhase();
    void skipAITurnAnimations();
    void focusNextMovableUnit();
    void advanceFocusAfterVillageAction();
    void setAwaitingEndOfTurn(bool awaiting);
    void syncEndOfTurnState();

    void processNextTurnAlert();
    void presentAIDiplomacyPrompt(
        const AI::AIDiplomacyPrompt& prompt,
        std::function<void()> onDone = nullptr
    );

    void presentRumorDialog(const RumorResolution& rumor);
    bool presentBurialDialog(const RumorResolution& rumor);
    void setActiveDialog(std::unique_ptr<Dialog> dlg);
    std::unique_ptr<Dialog> createFountainRecruitDialog(
        Colonize::Nation nation,
        int remainingCount,
        std::function<void()> onComplete = nullptr);

    void promptIndianVillageDialog(int unitIndex, int villageIndex);
    void presentNativeFirstContactQueue(std::vector<int> tribeIds, std::function<void()> onDone = nullptr);
    void handleVillageAction(int unitIndex, int villageIndex, VillageAction action);
    int _pendingVillagePreEntryMoves = -1;
    void presentChiefAudienceDialog(int unitIndex, int villageIndex);
    void presentLearnSkillDialog(int unitIndex, int villageIndex);
    void presentEstablishMissionDialog(int unitIndex, int villageIndex);
    void presentDenounceHeresyDialog(int unitIndex, int villageIndex);
    void presentTradeDialog(int unitIndex, int villageIndex);
    void presentTradeHoldDialog(int unitIndex, int villageIndex, uint8_t cargoType, int amount);
    void presentBuyFromVillageDialog(int unitIndex, int villageIndex);
    void presentDemandTributeDialog(int unitIndex, int villageIndex);
    void presentInciteIndiansDialog(int unitIndex, int villageIndex);
    void promptKingGalleonTreasureDialog(int unitIndex, int colonyIndex);

    void promptPeaceTreatyDialog(int unitIndex, int targetX, int targetY, const CombatIntent& intent);
    void promptIndianAttackDialog(int unitIndex, int targetX, int targetY, const CombatIntent& intent);
    void executeCombatEncounter(int activeUnit, int targetX, int targetY, const CombatIntent& intent);
    void promptCombatAnalysisDialog(int activeUnit, int targetX, int targetY, const CombatOdds& odds, const CombatIntent& intent);
    void promptPickCargoDialog(const CombatResult& result);
    void resolveAndAnimateCombat(int attackerUnitIndex, int targetX, int targetY, const CombatOdds& odds);
    void startCombatAnimation(int attackerUnitIndex, int fromX, int fromY, int targetX, int targetY, const CombatResult& result);
    void presentCombatResultDialog(const CombatResult& result);
    void renderCombatAnalysisDialog(SDL_Renderer* renderer, const Dialog& dialog);
    void presentEndgameScoreAndExit(bool wonIndependence, bool allowContinue);
    void triggerTutorialHint(
        int tutorialId,
        const std::unordered_map<std::string, std::string>& placeholders = {});
    void checkContextualTutorials(int activeUnitIndex);


    std::unique_ptr<GameState> _gameState;
    GameMenu _menu;
    std::unordered_map<std::string, CustomMenuActionHandler> _customMenuActions;
    std::unique_ptr<Dialog> _activeDialog;
    uint64_t _activeDialogToken = 0;
    std::shared_ptr<bool> _aliveToken = std::make_shared<bool>(true);
    std::function<void()> _activeDialogOnDismiss;
    std::unique_ptr<Dialog> _pendingDialog;
    std::vector<Colonize::FoundingFatherId> _whichFreedomCandidates;
    std::optional<CombatOdds> _activeCombatOdds;
    std::optional<CombatIntent> _activeCombatIntent;
    int _activeCombatAttackerIndex = -1;
    int _activeCombatTargetX = -1;
    int _activeCombatTargetY = -1;
    UnitRenderer _unitRenderer;
    MapViewportWidget _mapViewport;
    SidePanelWidget _sidePanel;
    std::vector<SaveSlotInfo> _saveSlots;
    SaveSlotInfo _pendingDeleteSlot;
    bool _deleteReturnToSaveDialog = false;
    std::string _pendingOverwriteSavePath;
    std::string _pendingOverwriteSaveStem;
    std::unique_ptr<GameState> _pendingLoadedGameState;

    SDL_Cursor* _dragMoveCursor = nullptr;
    SDL_Cursor* _defaultCursor = nullptr;
    bool _dragArmed = false;
    bool _dragActive = false;
    Uint32 _dragMouseDownTime = 0;
    int _dragMouseDownX = 0;
    int _dragMouseDownY = 0;
    int _dragMouseDownTileX = -1;
    int _dragMouseDownTileY = -1;

    struct AIPlaybackState {
        enum class AIFactionKind {
            NativeTribe,
            EuropeanNation,
            REF,
            MacroEvents
        };
        struct AIFactionStep {
            AIFactionKind kind = AIFactionKind::NativeTribe;
            int id = 0;
        };

        bool active = false;
        bool advancing = false;
        bool skipAnimations = false;
        std::deque<AIFactionStep> pendingFactions;
        std::vector<Colonize::UnitData> playbackUnits;
        std::deque<AI::AIMoveEvent> pendingMoves;
        std::deque<AI::AIDiplomacyPrompt> pendingPrompts;
        int movesConsumed = 0;
        bool animatingMove = false;
        AI::AIMoveEvent currentMove{};
        int hiddenPlaybackIdx = -1;
        float elapsed = 0.0f;
        float duration = kUnitMoveTranslationDurationSec;
    };

    UnitMoveAnimation _moveAnim;
    AIPlaybackState _aiPlayback;
    std::vector<TurnAlert> _turnAlerts;
    std::optional<TurnAlert> _currentTurnAlert;
    std::unique_ptr<AI::AITurnManager> _aiTurnManager;
    std::vector<WoodcutEvent> _queuedWoodcuts;
    std::deque<std::string> _statusMessageQueue;
    std::string _activeStatusMessage;
    float _statusMessageTimer = 0.0f;
    bool _processingTurnAlerts = false;
    bool _processingAutoMoves = false;
    bool _canAutoEndTurn = false;
    bool _awaitingEndOfTurn = false;
    bool _preserveActiveFocusOnResume = false;
    bool _shouldExitApp = false;
};

} // namespace Viceroy
