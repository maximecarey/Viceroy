#include "MainMenuScreen.h"
#include "Version.h"
#include <iostream>

namespace Viceroy {

void MainMenuScreen::onEnter() {
    setBackgroundPicture("OPENMENU.PIK");
    createMainDialog();
}

void MainMenuScreen::onExit() {
    // Assets are managed by AssetManager, no cleanup needed here
}

void MainMenuScreen::onResume() {
    // Returning from a sub-screen - recreate main dialog
    createMainDialog();
}

void MainMenuScreen::createMainDialog() {
    if (!_dialogManager) return;
    
    _mainDialog = _dialogManager->createDialog("BEGINMENU");
    if (_mainDialog) {
        // Set version placeholders
        _mainDialog->setPlaceholder("%STRING0", VERSION);
        _mainDialog->setPlaceholder("%STRING1", BUILD_DATE);
    }
}

ScreenResult MainMenuScreen::handleEvent(const SDL_Event& event) {
    if (event.type != SDL_KEYDOWN) {
        return ScreenResult::Continue;
    }
    
    SDL_Keycode key = event.key.keysym.sym;
    
    // Handle main dialog
    if (_mainDialog) {
        switch (key) {
            case SDLK_UP:
                _mainDialog->selectPrevious();
                break;
            case SDLK_DOWN:
                _mainDialog->selectNext();
                break;
            case SDLK_RETURN:
            case SDLK_KP_ENTER:
                return handleMainMenuSelection(_mainDialog->getSelectedIndex());
            case SDLK_ESCAPE:
                // Exit the program directly
                return ScreenResult::Exit;
            default:
                // Check for hotkey
                if (key >= SDLK_a && key <= SDLK_z) {
                    char c = static_cast<char>(key);
                    if (_mainDialog->handleHotkey(c)) {
                        return handleMainMenuSelection(_mainDialog->getSelectedIndex());
                    }
                }
                break;
        }
    }
    
    return ScreenResult::Continue;
}

ScreenResult MainMenuScreen::handleMainMenuSelection(int option) {
    auto menuOption = static_cast<MainMenuOption>(option);
    
    switch (menuOption) {
        case MainMenuOption::NewWorldGame:
            std::cout << "Starting New World game..." << std::endl;
            // TODO: Push game setup screen
            break;
            
        case MainMenuOption::AmericaGame:
            std::cout << "Starting America game..." << std::endl;
            // TODO: Push game setup screen with America map
            break;
            
        case MainMenuOption::CustomizeWorld:
            std::cout << "Customizing world..." << std::endl;
            // TODO: Push customize screen
            break;
            
        case MainMenuOption::LoadGame:
            std::cout << "Loading game..." << std::endl;
            // TODO: Push load game screen
            break;
            
        case MainMenuOption::HallOfFame:
            std::cout << "Viewing Hall of Fame..." << std::endl;
            // TODO: Push hall of fame screen
            break;
    }
    
    return ScreenResult::Continue;
}

ScreenResult MainMenuScreen::update(float deltaTime) {
    return ScreenResult::Continue;
}

void MainMenuScreen::render(SDL_Renderer* renderer) {
    // Render background (handled by base class)
    Screen::render(renderer);
    
    // Render main dialog
    if (_mainDialog && _dialogRenderer) {
        _dialogRenderer->renderDialog(*_mainDialog);
    }
}

} // namespace Viceroy
