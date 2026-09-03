#include "screens/MainMenuScreen.h"
#include "screens/LoadGameScreen.h"
#include "screens/NewGameScreen.h"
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
    if (!_mainDialog) {
        DialogSpec spec;
        spec.name = "BEGINMENU";
        spec.label = "Main Menu";
        spec.x = 106;
        spec.y = 28;
        spec.width = 110;
        spec.smallFont = false;
        spec.options = {
            {"~N New World", "", std::nullopt, false, true, false},
            {"~A America", "", std::nullopt, false, true, false},
            {"~C Customize", "", std::nullopt, false, true, false},
            {"~L Load Game", "", std::nullopt, false, true, false},
            {"~H Hall of Fame", "", std::nullopt, false, true, false},
        };
        _mainDialog = _dialogManager->createDialog(spec);
    }

    if (_mainDialog) {
        _mainDialog->setOptionActivatedCallback([this](Dialog&, int option) {
            queueMainMenuSelection(option);
        });

        // Set version placeholders
        _mainDialog->setPlaceholder("%STRING0", VERSION);
        _mainDialog->setPlaceholder("%STRING1", BUILD_DATE);
    }
}

void MainMenuScreen::queueMainMenuSelection(int option) {
    _pendingSelection = option;
}

ScreenResult MainMenuScreen::consumePendingMainMenuAction() {
    if (_pendingSelection < 0) {
        return ScreenResult::Continue;
    }

    int option = _pendingSelection;
    _pendingSelection = -1;
    return handleMainMenuSelection(option);
}

ScreenResult MainMenuScreen::handleEvent(const SDL_Event& event) {
    if (!_mainDialog) {
        return ScreenResult::Continue;
    }

    if (!_dialogRenderer) {
        return ScreenResult::Continue;
    }

    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        auto optionIndex = _dialogRenderer->getOptionIndexAtPoint(
            *_mainDialog, event.button.x, event.button.y);
        if (optionIndex.has_value()) {
            _mainDialog->setSelectedIndex(*optionIndex);
        } else {
            _mainDialog->setSelectedIndex(-1); // Deselect if clicking outside options
        }

        return ScreenResult::Continue;
    }
    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) { 
        auto optionIndex = _dialogRenderer->getOptionIndexAtPoint(
            *_mainDialog, event.button.x, event.button.y);
        if (optionIndex.has_value() && _mainDialog->activateOption(*optionIndex)) {
            return consumePendingMainMenuAction();
        }

        return ScreenResult::Continue;
    }

    if (event.type != SDL_KEYDOWN) {
        return ScreenResult::Continue;
    }
    
    SDL_Keycode key = event.key.keysym.sym;
    
    switch (key) {
        case SDLK_UP:
            _mainDialog->selectPrevious();
            break;
        case SDLK_DOWN:
            _mainDialog->selectNext();
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            if (_mainDialog->activateSelectedOption()) {
                return consumePendingMainMenuAction();
            }
            break;
        case SDLK_ESCAPE:
            return ScreenResult::Exit;
        default:
            if (key >= SDLK_a && key <= SDLK_z) {
                char c = static_cast<char>(key);
                if (_mainDialog->handleHotkey(c) && _mainDialog->activateSelectedOption()) {
                    return consumePendingMainMenuAction();
                }
            }
            break;
    }
    
    return ScreenResult::Continue;
}

ScreenResult MainMenuScreen::handleMainMenuSelection(int option) {
    playSound(Colonize::SoundId::SmallCannonClose);
    auto menuOption = static_cast<MainMenuOption>(option);
    
    switch (menuOption) {
        case MainMenuOption::NewWorldGame:
            pushScreen(std::make_unique<NewGameScreen>(NewGameType::NewWorld));
            break;
            
        case MainMenuOption::AmericaGame:
            pushScreen(std::make_unique<NewGameScreen>(NewGameType::America));
            break;
            
        case MainMenuOption::CustomizeWorld:
            pushScreen(std::make_unique<NewGameScreen>(NewGameType::CustomWorld));
            break;
            
        case MainMenuOption::LoadGame:
            pushScreen(std::make_unique<LoadGameScreen>());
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
