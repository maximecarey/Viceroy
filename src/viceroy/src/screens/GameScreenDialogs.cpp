#include "screens/GameScreen.h"
#include "managers/SoundManager.h"

#include <array>
#include <cstdlib>
#include <iostream>

namespace Viceroy {

namespace {

constexpr char kGameOptionsDialog[] = "GAMEOPTIONS";
constexpr char kColonyOptionsDialog[] = "COLONYOPTIONS";
constexpr char kSoundOptionsDialog[] = "SOUNDOPTIONS";
constexpr char kPickMusicDialog[] = "PICKMUSIC";
constexpr char kPickIndependenceDialog[] = "PICKINDEPENDENCE";
constexpr char kPickMilitaryDialog[] = "PICKMILITARY";
constexpr char kPickIndianDialog[] = "PICKINDIAN";
constexpr char kSaveGameDialog[] = "SAVEGAME";
constexpr char kLoadGameDialog[] = "LOADGAME";
constexpr char kDeclareDialog[] = "DECLARE";
constexpr char kRetireDialog[] = "RETIRE";
constexpr char kExitToDosDialog[] = "DOS";
constexpr char kFindCityDialog[] = "FINDCITY";
constexpr char kColonyDialog[] = "COLONY";
constexpr char kSailPortDialog[] = "SAILPORT";
constexpr char kTravelPlaceDialog[] = "TRAVELPLACE";
constexpr char kTradeStartDialog[] = "TRADESTART";
constexpr char kTradeSelectDialog[] = "TRADESELECT";
constexpr char kTradeDeleteDialog[] = "TRADEDELETE";
constexpr char kSureDisbandDialog[] = "SUREDISBAND";

struct DialogCallbackBinding {
    const char* name;
    void (GameScreen::*handler)(Dialog&, int);
};

void logDialogActivation(const char* dialogName, int optionIndex) {
    std::cout << "Dialog " << dialogName << " activated option " << optionIndex << std::endl;
}

void setCheckedState(Dialog& dialog, size_t index, bool checked) {
    auto& options = dialog.getOptions();
    if (index < options.size()) {
        options[index].checked = checked;
    }
}

} // namespace

void GameScreen::openGameOptionsDialog() {
    openDialogByName(kGameOptionsDialog);
}

void GameScreen::openColonyReportOptionsDialog() {
    openDialogByName(kColonyOptionsDialog);
}

void GameScreen::openSoundOptionsDialog() {
    openDialogByName(kSoundOptionsDialog);
}

void GameScreen::openPickMusicDialog() {
    openDialogByName(kPickMusicDialog);
    Dialog* dlg = _activeDialog ? _activeDialog.get() : _pendingDialog.get();
    if (dlg && getSoundManager()) {
        auto cur = getSoundManager()->getCurrentMusicId();
        for (size_t i = 0; i < Colonize::kGeneralMusicTracks.size(); ++i) {
            if (Colonize::kGeneralMusicTracks[i] == cur) {
                dlg->setSelectedIndex(static_cast<int>(i));
                break;
            }
        }
        for (size_t i = 0; i < Colonize::kIndependenceMusicTracks.size(); ++i) {
            if (Colonize::kIndependenceMusicTracks[i] == cur) {
                dlg->setSelectedIndex(12);
                break;
            }
        }
        for (size_t i = 0; i < Colonize::kMilitaryMusicTracks.size(); ++i) {
            if (Colonize::kMilitaryMusicTracks[i] == cur) {
                dlg->setSelectedIndex(13);
                break;
            }
        }
        for (size_t i = 0; i < Colonize::kIndianMusicTracks.size(); ++i) {
            if (Colonize::kIndianMusicTracks[i] == cur) {
                dlg->setSelectedIndex(14);
                break;
            }
        }
    }
}

void GameScreen::openPickIndependenceDialog() {
    if (!getDialogManager()) {
        return;
    }
    auto dialog = getDialogManager()->createDialog(kPickIndependenceDialog);
    if (dialog) {
        dialog->useSmallFont(false);
        if (getSoundManager()) {
            auto cur = getSoundManager()->getCurrentMusicId();
            for (size_t i = 0; i < Colonize::kIndependenceMusicTracks.size(); ++i) {
                if (Colonize::kIndependenceMusicTracks[i] == cur) {
                    dialog->setSelectedIndex(static_cast<int>(i));
                    break;
                }
            }
        }
        if (_activeDialog) {
            _pendingDialog = std::move(dialog);
        } else {
            _activeDialog = std::move(dialog);
        }
    }
}

void GameScreen::openPickMilitaryDialog() {
    if (!getDialogManager()) {
        return;
    }
    auto dialog = getDialogManager()->createDialog(kPickMilitaryDialog);
    if (dialog) {
        dialog->useSmallFont(false);
        if (getSoundManager()) {
            auto cur = getSoundManager()->getCurrentMusicId();
            for (size_t i = 0; i < Colonize::kMilitaryMusicTracks.size(); ++i) {
                if (Colonize::kMilitaryMusicTracks[i] == cur) {
                    dialog->setSelectedIndex(static_cast<int>(i));
                    break;
                }
            }
        }
        if (_activeDialog) {
            _pendingDialog = std::move(dialog);
        } else {
            _activeDialog = std::move(dialog);
        }
    }
}

void GameScreen::openPickIndianDialog() {
    if (!getDialogManager()) {
        return;
    }
    auto dialog = getDialogManager()->createDialog(kPickIndianDialog);
    if (dialog) {
        dialog->useSmallFont(false);
        if (getSoundManager()) {
            auto cur = getSoundManager()->getCurrentMusicId();
            for (size_t i = 0; i < Colonize::kIndianMusicTracks.size(); ++i) {
                if (Colonize::kIndianMusicTracks[i] == cur) {
                    dialog->setSelectedIndex(static_cast<int>(i));
                    break;
                }
            }
        }
        if (_activeDialog) {
            _pendingDialog = std::move(dialog);
        } else {
            _activeDialog = std::move(dialog);
        }
    }
}

void GameScreen::openSaveGameDialog() {
    openDialogByName(kSaveGameDialog);
}

void GameScreen::openLoadGameDialog() {
    if (!getDialogManager()) {
        return;
    }

    _saveSlots = enumerateSaveSlots(getAssetsPath(), getGameData().get(), getLabelManager());
    _activeDialog = createLoadGameDialog(*getDialogManager(), _saveSlots);
}


void GameScreen::openDeclareDialog() {
    openDialogByName(kDeclareDialog);
}

void GameScreen::openRetireDialog() {
    openDialogByName(kRetireDialog);
}

void GameScreen::openExitToDosDialog() {
    openDialogByName(kExitToDosDialog);
}

void GameScreen::openFindColonyDialog() {
    openDialogByName(kFindCityDialog);
}

void GameScreen::openBuildColonyDialog() {
    openDialogByName(kColonyDialog);
}

void GameScreen::openSailToPortDialog() {
    openDialogByName(kSailPortDialog);
}

void GameScreen::openTravelPlaceDialog() {
    openDialogByName(kTravelPlaceDialog);
}

void GameScreen::openTradeStartDialog() {
    openDialogByName(kTradeStartDialog);
}

void GameScreen::openTradeSelectDialog() {
    openDialogByName(kTradeSelectDialog);
}

void GameScreen::openTradeDeleteDialog() {
    openDialogByName(kTradeDeleteDialog);
}

void GameScreen::openSureDisbandDialog() {
    openDialogByName(kSureDisbandDialog);
}

bool GameScreen::isPersistentOptionsDialog(const Dialog& dialog) const {
    const std::string& dialogName = dialog.getName();
    return dialogName == kGameOptionsDialog ||
           dialogName == kColonyOptionsDialog ||
           dialogName == kSoundOptionsDialog;
}

void GameScreen::openDialogByName(const std::string& dialogName) {
    if (!getDialogManager()) {
        return;
    }

    _activeDialog = getDialogManager()->createDialog(dialogName);
    if (_activeDialog) {
        _activeDialog->useSmallFont(false);
        loadPersistentDialogState(*_activeDialog);
    }
}

void GameScreen::loadPersistentDialogState(Dialog& dialog) {
    if (!isPersistentOptionsDialog(dialog)) {
        return;
    }

    auto& state = gameState();
    const std::string& dialogName = dialog.getName();

    if (dialogName == kGameOptionsDialog) {
        setCheckedState(dialog, 0, state.isShowIndianMovesEnabled());
        setCheckedState(dialog, 1, state.isShowForeignMovesEnabled());
        setCheckedState(dialog, 2, state.isFastPieceSlideEnabled());
        setCheckedState(dialog, 3, state.isEndOfTurnEnabled());
        setCheckedState(dialog, 4, state.isAutosaveEnabled());
        setCheckedState(dialog, 5, state.isCombatAnalysisEnabled());
        setCheckedState(dialog, 6, state.isWaterColorCyclingEnabled());
        setCheckedState(dialog, 7, state.isTutorialHintsEnabled());
        return;
    }

    if (dialogName == kColonyOptionsDialog) {
        setCheckedState(dialog, 0, state.isColonyLabelsOnBuildingsEnabled());
        setCheckedState(dialog, 1, state.isColonyLabelsOnCargoAndTerrainEnabled());
        setCheckedState(dialog, 2, state.isReportWhenColonistsTrainedEnabled());
        setCheckedState(dialog, 3, state.isReportFoodShortagesEnabled());
        setCheckedState(dialog, 4, state.isReportRawMaterialsShortagesEnabled());
        setCheckedState(dialog, 5, state.isReportToolsNeededForProductionEnabled());
        setCheckedState(dialog, 6, state.isReportInefficientGovernmentEnabled());
        setCheckedState(dialog, 7, state.isReportNewCargosAvailableEnabled());
        setCheckedState(dialog, 8, state.isReportSonsOfLibertyMembershipEnabled());
        setCheckedState(dialog, 9, state.isReportRebelMajoritiesEnabled());
        return;
    }

    if (dialogName == kSoundOptionsDialog) {
        setCheckedState(dialog, 0, state.isBackgroundMusicEnabled());
        setCheckedState(dialog, 1, state.isEventMusicEnabled());
        setCheckedState(dialog, 2, state.isSoundEffectsEnabled());
    }
}

void GameScreen::savePersistentDialogState(const Dialog& dialog) {
    if (!isPersistentOptionsDialog(dialog)) {
        return;
    }

    const auto& options = dialog.getOptions();
    auto checked = [&](size_t index) {
        return index < options.size() && options[index].checked;
    };

    auto& state = gameState();
    const std::string& dialogName = dialog.getName();

    if (dialogName == kGameOptionsDialog) {
        state.setShowIndianMovesEnabled(checked(0));
        state.setShowForeignMovesEnabled(checked(1));
        state.setFastPieceSlideEnabled(checked(2));
        state.setEndOfTurnEnabled(checked(3));
        state.setAutosaveEnabled(checked(4));
        state.setCombatAnalysisEnabled(checked(5));
        state.setWaterColorCyclingEnabled(checked(6));
        state.setTutorialHintsEnabled(checked(7));
        return;
    }

    if (dialogName == kColonyOptionsDialog) {
        state.setColonyLabelsOnBuildingsEnabled(checked(0));
        state.setColonyLabelsOnCargoAndTerrainEnabled(checked(1));
        state.setReportWhenColonistsTrainedEnabled(checked(2));
        state.setReportFoodShortagesEnabled(checked(3));
        state.setReportRawMaterialsShortagesEnabled(checked(4));
        state.setReportToolsNeededForProductionEnabled(checked(5));
        state.setReportInefficientGovernmentEnabled(checked(6));
        state.setReportNewCargosAvailableEnabled(checked(7));
        state.setReportSonsOfLibertyMembershipEnabled(checked(8));
        state.setReportRebelMajoritiesEnabled(checked(9));
        return;
    }

    if (dialogName == kSoundOptionsDialog) {
        state.setBackgroundMusicEnabled(checked(0));
        state.setEventMusicEnabled(checked(1));
        state.setSoundEffectsEnabled(checked(2));
    }
}

void GameScreen::closeActiveDialog() {
    if (_activeDialog) {
        savePersistentDialogState(*_activeDialog);

        if (_pendingLoadedGameState) {
            _gameState = std::move(_pendingLoadedGameState);
            _pendingLoadedGameState.reset();
            _mapViewport.bindGameState(*_gameState);
            _mapViewport.clearTextureCaches();
            _mapViewport.initialize();
            _sidePanel.bindGameState(*_gameState);
            _sidePanel.clearTextureCaches();
            _sidePanel.getMiniMap().cancelDrag();
            updateMenuItemState();
        }

        _activeDialog.reset();
    }
    _pendingLoadedGameState.reset();
}

void GameScreen::registerDialogCallbacks() {
    if (!getDialogManager()) {
        return;
    }

    constexpr std::array<DialogCallbackBinding, 20> dialogCallbackBindings{{
        {kGameOptionsDialog, &GameScreen::onGameOptionsDialogActivated},
        {kColonyOptionsDialog, &GameScreen::onColonyReportOptionsDialogActivated},
        {kSoundOptionsDialog, &GameScreen::onSoundOptionsDialogActivated},
        {kPickMusicDialog, &GameScreen::onPickMusicDialogActivated},
        {kPickIndependenceDialog, &GameScreen::onPickIndependenceDialogActivated},
        {kPickMilitaryDialog, &GameScreen::onPickMilitaryDialogActivated},
        {kPickIndianDialog, &GameScreen::onPickIndianDialogActivated},
        {kSaveGameDialog, &GameScreen::onSaveGameDialogActivated},
        {kLoadGameDialog, &GameScreen::onLoadGameDialogActivated},
        {kDeclareDialog, &GameScreen::onDeclareDialogActivated},
        {kRetireDialog, &GameScreen::onRetireDialogActivated},
        {kExitToDosDialog, &GameScreen::onExitToDosDialogActivated},
        {kFindCityDialog, &GameScreen::onFindColonyDialogActivated},
        {kColonyDialog, &GameScreen::onBuildColonyDialogActivated},
        {kSailPortDialog, &GameScreen::onSailToPortDialogActivated},
        {kTravelPlaceDialog, &GameScreen::onTravelPlaceDialogActivated},
        {kTradeStartDialog, &GameScreen::onTradeStartDialogActivated},
        {kTradeSelectDialog, &GameScreen::onTradeSelectDialogActivated},
        {kTradeDeleteDialog, &GameScreen::onTradeDeleteDialogActivated},
        {kSureDisbandDialog, &GameScreen::onSureDisbandDialogActivated},
    }};

    for (const auto& binding : dialogCallbackBindings) {
        getDialogManager()->registerOptionActivatedCallback(binding.name, [this, handler = binding.handler](Dialog& dialog, int optionIndex) {
            (this->*handler)(dialog, optionIndex);
        });
    }
}

void GameScreen::unregisterDialogCallbacks() {
    if (!getDialogManager()) {
        return;
    }

    constexpr std::array<const char*, 20> dialogNames{{
        kGameOptionsDialog,
        kColonyOptionsDialog,
        kSoundOptionsDialog,
        kPickMusicDialog,
        kPickIndependenceDialog,
        kPickMilitaryDialog,
        kPickIndianDialog,
        kSaveGameDialog,
        kLoadGameDialog,
        kDeclareDialog,
        kRetireDialog,
        kExitToDosDialog,
        kFindCityDialog,
        kColonyDialog,
        kSailPortDialog,
        kTravelPlaceDialog,
        kTradeStartDialog,
        kTradeSelectDialog,
        kTradeDeleteDialog,
        kSureDisbandDialog,
    }};

    for (const char* dialogName : dialogNames) {
        getDialogManager()->registerOptionActivatedCallback(dialogName, {});
    }
}

void GameScreen::onGameOptionsDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
}

void GameScreen::onColonyReportOptionsDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
}

void GameScreen::onSoundOptionsDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
}

void GameScreen::onPickMusicDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);

    if (optionIndex < 0) {
        closeActiveDialog();
        return;
    }

    if (optionIndex == 12) {
        openPickIndependenceDialog();
        return;
    }

    if (optionIndex == 13) {
        openPickMilitaryDialog();
        return;
    }

    if (optionIndex == 14) {
        openPickIndianDialog();
        return;
    }

    if (optionIndex >= 0 && optionIndex < static_cast<int>(Colonize::kGeneralMusicTracks.size())) {
        playMusic(Colonize::kGeneralMusicTracks[optionIndex]);
    }
}

void GameScreen::onPickIndependenceDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);

    if (optionIndex < 0) {
        closeActiveDialog();
        return;
    }

    if (optionIndex >= 0 && optionIndex < static_cast<int>(Colonize::kIndependenceMusicTracks.size())) {
        playMusic(Colonize::kIndependenceMusicTracks[optionIndex]);
    }
}

void GameScreen::onPickMilitaryDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);

    if (optionIndex < 0) {
        closeActiveDialog();
        return;
    }

    if (optionIndex >= 0 && optionIndex < static_cast<int>(Colonize::kMilitaryMusicTracks.size())) {
        playMusic(Colonize::kMilitaryMusicTracks[optionIndex]);
    }
}

void GameScreen::onPickIndianDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);

    if (optionIndex < 0) {
        closeActiveDialog();
        return;
    }

    if (optionIndex >= 0 && optionIndex < static_cast<int>(Colonize::kIndianMusicTracks.size())) {
        playMusic(Colonize::kIndianMusicTracks[optionIndex]);
    }
}

void GameScreen::onSaveGameDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
}

void GameScreen::onLoadGameDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);

    if (optionIndex < 0 || optionIndex >= static_cast<int>(_saveSlots.size())) {
        closeActiveDialog();
        return;
    }

    const auto& slot = _saveSlots[optionIndex];
    auto loadResult = loadSaveGameFromFile(slot.filePath);

    if (loadResult.status == LoadSaveGameStatus::Success) {
        _pendingLoadedGameState = std::move(loadResult.gameState);
    } else {
        _pendingLoadedGameState.reset();
    }

    if (getDialogManager()) {
        const std::string filename = slot.filename.empty()
            ? (std::string("COLONY") + (slot.slotNumber < 10 ? "0" : "") + std::to_string(slot.slotNumber) + ".SAV")
            : slot.filename;

        _pendingDialog = createLoadConfirmationDialog(
            *getDialogManager(),
            loadResult.status,
            filename
        );
    } else {
        if (_pendingLoadedGameState) {
            closeActiveDialog();
        }
    }
}

void GameScreen::onDeclareDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
}

void GameScreen::onRetireDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
}

void GameScreen::onExitToDosDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
    if (optionIndex == 0) {
        std::exit(0);
    }
}

void GameScreen::onFindColonyDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
}

void GameScreen::onBuildColonyDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
}

void GameScreen::onSailToPortDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
}

void GameScreen::onTravelPlaceDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
}

void GameScreen::onTradeStartDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
}

void GameScreen::onTradeSelectDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
}

void GameScreen::onTradeDeleteDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
}

void GameScreen::onSureDisbandDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
}

} // namespace Viceroy