#pragma once

#include "Dialog.h"
#include "GameAction.h"
#include "GameMenu.h"
#include "Screen.h"
#include "GameState.h"

#include <memory>
#include <optional>

namespace Viceroy {

/**
 * Main game screen - displays the game world and handles gameplay.
 * Owns the GameState for the current game session.
 */
class GameScreen : public Screen {
public:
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

private:
    bool isLocalTurn() const;
    SDL_Point getFocusTile() const;
    void openDialogByName(const std::string& dialogName);
    void pushStubScreen(const std::string& title);
    void dispatchAction(ActionId action);
    void updateMenuItemState();

    std::unique_ptr<GameState> _gameState;
    GameMenu _menu;
    std::unique_ptr<Dialog> _activeDialog;
    int _selectedTileX = 0;
    int _selectedTileY = 0;
    bool _showHiddenTerrain = false;
};

} // namespace Viceroy
