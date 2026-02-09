#include "GameScreen.h"
#include <iostream>

namespace Viceroy {

GameScreen::GameScreen(std::unique_ptr<GameState> gameState)
    : _gameState(std::move(gameState))
{
}

void GameScreen::onEnter() {
    std::cout << "Entering game screen" << std::endl;
    
    if (_gameState) {
        std::cout << "  Turn: " << _gameState->getTurn() << std::endl;
        std::cout << "  Year: " << _gameState->getYear() << std::endl;
        std::cout << "  Season: " << (_gameState->isAutumn() ? "Autumn" : "Spring") << std::endl;
    }
    
    // Use wood tile background for now
    setBackgroundTiledSprite("WOODTILE.SS", 0);
}

void GameScreen::onExit() {
    std::cout << "Exiting game screen" << std::endl;
}

ScreenResult GameScreen::handleEvent(const SDL_Event& event) {
    if (event.type != SDL_KEYDOWN) {
        return ScreenResult::Continue;
    }
    
    switch (event.key.keysym.sym) {
        case SDLK_ESCAPE:
            // For now, just exit back to main menu
            // TODO: Show in-game menu with save/load/quit options
            return ScreenResult::PopScreen;
            
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            // Advance turn (placeholder)
            if (_gameState) {
                _gameState->advanceTurn();
                std::cout << "Advanced to turn " << _gameState->getHeader().turn 
                          << " (year " << _gameState->getHeader().year << ")" << std::endl;
            }
            break;
            
        default:
            break;
    }
    
    return ScreenResult::Continue;
}

ScreenResult GameScreen::update(float deltaTime) {
    // TODO: Game logic updates
    return ScreenResult::Continue;
}

void GameScreen::render(SDL_Renderer* renderer) {
    // Render background
    Screen::render(renderer);
    
    // TODO: Render game world, units, UI elements
    // For now, just show background with instructions via console
}

} // namespace Viceroy
