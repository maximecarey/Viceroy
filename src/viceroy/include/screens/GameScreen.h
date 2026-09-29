#pragma once

#include "Dialog.h"
#include "GameAction.h"
#include "GameMenu.h"
#include "MapViewportWidget.h"
#include "SidePanelWidget.h"
#include "Screen.h"
#include "GameState.h"
#include "SaveGameLoader.h"

#include <memory>
#include <optional>
#include <vector>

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
    
    ~GameScreen() override = default;
    
    // Screen interface
    void onEnter() override;
    void onExit() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    ScreenResult update(float deltaTime) override;
    void render(SDL_Renderer* renderer) override;
    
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
    void openColonyScreen(int colonyIndex);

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
    void openSureDisbandDialog();
    void openRuntimeToolsDialog();
    bool isPersistentOptionsDialog(const Dialog& dialog) const;
    void loadPersistentDialogState(Dialog& dialog);
    void savePersistentDialogState(const Dialog& dialog);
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
    void onDeclareDialogActivated(Dialog& dialog, int optionIndex);
    void onRetireDialogActivated(Dialog& dialog, int optionIndex);
    void onExitToDosDialogActivated(Dialog& dialog, int optionIndex);
    void onFindColonyDialogActivated(Dialog& dialog, int optionIndex);
    void onBuildColonyDialogActivated(Dialog& dialog, int optionIndex);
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
    void pushStubScreen(const std::string& title);
    void dispatch(const Action& action);
    void reduce(const Action& action);
    void updateMenuItemState();

    std::unique_ptr<GameState> _gameState;
    GameMenu _menu;
    std::unique_ptr<Dialog> _activeDialog;
    std::unique_ptr<Dialog> _pendingDialog;
    MapViewportWidget _mapViewport;
    SidePanelWidget _sidePanel;
    std::vector<SaveSlotInfo> _saveSlots;
    std::unique_ptr<GameState> _pendingLoadedGameState;
};

} // namespace Viceroy
