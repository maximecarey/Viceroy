#pragma once

#include "Screen.h"
#include "GameState.h"
#include <memory>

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
    std::unique_ptr<GameState> _gameState;
};

} // namespace Viceroy
