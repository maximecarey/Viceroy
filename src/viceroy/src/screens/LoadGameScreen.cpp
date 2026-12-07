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

    ScreenResult result = ScreenResult::Continue;
    auto onDismiss = [&]() {
        result = ScreenResult::PopScreen;
    };
    auto onActivated = [&](int /*optionIndex*/) {
        result = consumePendingSelection();
    };

    handleModalDialog(event, *_dialog, onDismiss, onActivated);
    return result;
}

ScreenResult LoadGameScreen::update(float /*deltaTime*/) {
    return ScreenResult::Continue;
}

void LoadGameScreen::render(SDL_Renderer* renderer) {
    Screen::render(renderer);
    renderModalDialog(renderer, _dialog.get(), false);
}

} // namespace Viceroy