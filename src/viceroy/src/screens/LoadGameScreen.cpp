#include "screens/LoadGameScreen.h"
#include "SaveGameLoader.h"
#include "colonize/GameData.h"

#include <cstdio>
#include <iostream>

namespace {

std::string seasonName(bool autumn) {
    return autumn ? "Autumn" : "Spring";
}

} // namespace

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
    _saveSlots.clear();
    auto gameData = getGameData();

    for (int slot = 0; slot < 10; slot++) {
        char filename[32];
        std::snprintf(filename, sizeof(filename), "COLONY%02d.SAV", slot);

        const std::string fullPath = getAssetsPath() + filename;
        SaveSlotSummary summary;
        if (!readSaveSlotSummary(fullPath, summary)) {
            continue;
        }

        SaveSlotInfo info;
        info.slotNumber = slot;
        info.displayName = std::string("COLONY") + (slot < 10 ? "0" : "") + std::to_string(slot);
        info.filePath = summary.filePath;
        info.year = summary.year;
        info.autumn = summary.autumn;
        info.leaderName = summary.leaderName;

        if (gameData) {
            if (const auto* difficulty = gameData->getDifficultyLevel(summary.difficultyIndex)) {
                info.difficultyName = difficulty->name;
            }
            if (const auto* country = gameData->getCountryByIndex(summary.humanPlayer)) {
                info.nationName = country->nationality;
            }
        }

        if (info.leaderName.empty()) {
            info.leaderName = "Unknown Leader";
        }
        if (info.nationName.empty()) {
            info.nationName = "Unknown Nation";
        }
        if (info.difficultyName.empty()) {
            info.difficultyName = "Unknown Difficulty";
        }

        _saveSlots.push_back(std::move(info));
    }
}

void LoadGameScreen::createLoadDialog() {
    if (!getDialogManager()) {
        return;
    }

    _dialog = getDialogManager()->createDialog("LOADGAME");
    if (!_dialog) {
        DialogSpec spec;
        spec.name = "LOADGAME";
        spec.x = 16;
        spec.y = 10;
        spec.width = 286;
        spec.smallFont = true;
        _dialog = getDialogManager()->createDialog(spec);
        if (!_dialog) {
            return;
        }
    }
    _dialog->useSmallFont(true);

    std::vector<DialogOption> options;
    if (_saveSlots.empty()) {
        DialogOption option;
        option.text = "No valid save games found";
        option.enabled = false;
        options.push_back(std::move(option));
    } else {
        options.reserve(_saveSlots.size());
        const auto ofThe = getLabelManager()->getMiscLabel(19);

        for (const auto& slot : _saveSlots) {
            DialogOption option;
            option.text = slot.difficultyName + " "  + 
            slot.leaderName + "  " + ofThe + " " + slot.nationName + ", " + 
            _gameData->getSeasonName(static_cast<int>(slot.autumn)) + " " + std::to_string(slot.year);
            options.push_back(std::move(option));
        }
    }

    _dialog->setOptions(std::move(options));
    _dialog->setOptionActivatedCallback([this](Dialog&, int option) {
        queueSelection(option);
    });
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

    if (auto* screenManager = getScreenManager()) {
        screenManager->replaceScreen(std::move(gameScreen));
    }

    return ScreenResult::Continue;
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