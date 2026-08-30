#include "screens/LoadGameScreen.h"
#include "SaveGameLoader.h"
#include "colonize/GameData.h"

#include <cstdio>
#include <iostream>

namespace Viceroy {

void LoadGameScreen::onEnter() {
    setBackgroundPicture("WOODPANL.PIK");
    refreshSaveSlots();
    createLoadDialog();
}

void LoadGameScreen::onResume() {
    refreshSaveSlots();
    createLoadDialog();
}

void LoadGameScreen::refreshSaveSlots() {
    _saveSlots = enumerateSaveSlots(getAssetsPath(), getGameData().get(), getLabelManager());
}

void LoadGameScreen::createLoadDialog() {
    if (!getDialogManager()) {
        return;
    }

    _dialog = createLoadGameDialog(*getDialogManager(), _saveSlots);
    if (_dialog) {
        _dialog->setOptionActivatedCallback([this](Dialog&, int option) {
            queueSelection(option);
        });
    }
    _pendingSelection = -1;
}


void LoadGameScreen::queueSelection(int option) {
    _pendingSelection = option;
}

ScreenResult LoadGameScreen::consumePendingSelection() {
    if (_pendingSelection < 0) {
        return ScreenResult::Continue;
    }

    const int option = _pendingSelection;
    _pendingSelection = -1;
    return loadSelectedSlot(option);
}

ScreenResult LoadGameScreen::loadSelectedSlot(int option) {
    if (option < 0 || option >= static_cast<int>(_saveSlots.size())) {
        return ScreenResult::Continue;
    }

    auto gameScreen = createGameScreenFromSaveFile(_saveSlots[option].filePath);
    if (!gameScreen) {
        std::cerr << "Failed to load save slot: " << _saveSlots[option].filePath << std::endl;
        refreshSaveSlots();
        createLoadDialog();
        return ScreenResult::Continue;
    }

    setRootScreen(std::move(gameScreen));
    return ScreenResult::SetRootScreen;
}


ScreenResult LoadGameScreen::handleEvent(const SDL_Event& event) {
    if (!_dialog) {
        return ScreenResult::Continue;
    }

    if (!getDialogRenderer()) {
        return ScreenResult::Continue;
    }

    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        auto optionIndex = getDialogRenderer()->getOptionIndexAtPoint(
            *_dialog, event.button.x, event.button.y);
        if (optionIndex.has_value()) {
            _dialog->setSelectedIndex(*optionIndex);
        } else {
            _dialog->setSelectedIndex(-1);
        }

        return ScreenResult::Continue;
    }

    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
        auto optionIndex = getDialogRenderer()->getOptionIndexAtPoint(
            *_dialog, event.button.x, event.button.y);
        if (optionIndex.has_value() && _dialog->activateOption(*optionIndex)) {
            return consumePendingSelection();
        }

        return ScreenResult::Continue;
    }

    if (event.type != SDL_KEYDOWN) {
        return ScreenResult::Continue;
    }

    switch (event.key.keysym.sym) {
        case SDLK_UP:
            _dialog->selectPrevious();
            break;
        case SDLK_DOWN:
            _dialog->selectNext();
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            if (_dialog->activateSelectedOption()) {
                return consumePendingSelection();
            }
            break;
        case SDLK_ESCAPE:
            return ScreenResult::PopScreen;
        default:
            break;
    }

    return ScreenResult::Continue;
}

ScreenResult LoadGameScreen::update(float deltaTime) {
    return ScreenResult::Continue;
}

void LoadGameScreen::render(SDL_Renderer* renderer) {
    Screen::render(renderer);

    if (_dialog && getDialogRenderer()) {
        getDialogRenderer()->renderDialog(*_dialog, false);
    }
}

} // namespace Viceroy