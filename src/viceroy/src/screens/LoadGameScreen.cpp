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
    _saveSlots = enumerateSaveSlots(
        getAssetsPath(), getGameData().get(), getLabelManager(), getEffectiveVsvSavesPath());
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

void LoadGameScreen::promptDeleteSelectedVsv() {
    if (!_dialog || !getDialogManager()) {
        return;
    }
    const int sel = _dialog->getSelectedIndex();
    if (sel < 0 || sel >= static_cast<int>(_saveSlots.size())) {
        return;
    }
    const auto& slot = _saveSlots[sel];
    if (!slot.occupied || !slot.isVsv() || slot.isCreateNewVsv()) {
        return;
    }
    _pendingDeleteSlot = slot;
    _deleteConfirmDialog = createDeleteSaveDialog(*getDialogManager(), slot);
    if (_deleteConfirmDialog) {
        _deleteConfirmDialog->setOptionActivatedCallback([this](Dialog& dlg, int option) {
            if (dlg.getOptionId(option) == "confirm_delete") {
                deleteVsvSaveFile(_pendingDeleteSlot.filePath);
            }
            _pendingDeleteSlot = SaveSlotInfo{};
            _deleteConfirmDialog.reset();
            refreshSaveSlots();
            createLoadDialog();
        });
    }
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
    if (_deleteConfirmDialog) {
        auto onDismiss = [this]() {
            _pendingDeleteSlot = SaveSlotInfo{};
            _deleteConfirmDialog.reset();
        };
        handleModalDialog(event, *_deleteConfirmDialog, onDismiss, {});
        return ScreenResult::Continue;
    }

    if (!_dialog) {
        return ScreenResult::Continue;
    }

    if (event.type == SDL_KEYDOWN &&
        (event.key.keysym.sym == SDLK_DELETE || event.key.keysym.sym == SDLK_BACKSPACE)) {
        promptDeleteSelectedVsv();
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
    if (_deleteConfirmDialog) {
        renderModalDialog(renderer, _deleteConfirmDialog.get(), true);
    } else {
        renderModalDialog(renderer, _dialog.get(), false);
    }
}

} // namespace Viceroy