#include "screens/GameScreen.h"
#include "managers/SoundManager.h"
#include "UnitActionSystem.h"
#include "game/MovementSystem.h"
#include "game/UnitSelectionDialog.h"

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
    const int active = gameState().getActiveUnitIndex();
    if (active < 0) {
        return;
    }
    const auto* u = gameState().getUnit(active);
    if (!u || u->type == 0xFF) {
        return;
    }

    const auto check = UnitActionSystem::checkColonyFoundingEligibility(gameState(), active, getGameData().get());
    switch (check.status) {
        case UnitActionSystem::FoundColonyStatus::NotAColonist:
            openDialogByName("ONLYCOL");
            return;
        case UnitActionSystem::FoundColonyStatus::AtSea:
            openDialogByName("SEACOLONY");
            return;
        case UnitActionSystem::FoundColonyStatus::OnMountain:
            openDialogByName("TOOMOUNTAIN");
            return;
        case UnitActionSystem::FoundColonyStatus::TooNearColony: {
            auto dlg = getDialogManager() ? getDialogManager()->createDialog("TOONEAR") : nullptr;
            if (dlg) {
                dlg->setPlaceholder("%STRING0", check.nearestColonyName);
                _activeDialog = std::move(dlg);
            }
            return;
        }
        case UnitActionSystem::FoundColonyStatus::MaxColoniesReached:
            openDialogByName("TOOMANYCOLONIES");
            return;
        case UnitActionSystem::FoundColonyStatus::Ok:
            break;
    }

    // Inland warning if no ocean access
    if (!check.isCoastal) {
        auto dlg = getDialogManager() ? getDialogManager()->createDialog("NOPORT") : nullptr;
        if (dlg) {
            dlg->setOptionActivatedCallback([this, active, check](Dialog&, int optionIndex) {
                if (optionIndex == 1) { // "And that is exactly what I had in mind."
                    promptIndianLandOrColonyName(active, check);
                }
            });
            _activeDialog = std::move(dlg);
            return;
        }
    }

    promptIndianLandOrColonyName(active, check);
}

void GameScreen::promptIndianLandOrColonyName(int unitIndex, const UnitActionSystem::FoundColonyCheckResult& check) {
    const auto* u = gameState().getUnit(unitIndex);
    if (!u) return;

    if (check.isOnIndianLand) {
        // Peter Minuit: Indians demand no payment for land
        const bool hasPeterMinuit = gameState().hasFoundingFather(u->owner, Colonize::FoundingFatherId::PeterMinuit);
        if (!hasPeterMinuit) {
            auto dlg = getDialogManager() ? getDialogManager()->createDialog("INDIANLAND") : nullptr;
            if (dlg) {
                std::string tribeName = "Indian";
                if (getGameData() && check.indianTribeId >= 0 &&
                    check.indianTribeId < static_cast<int>(getGameData()->getTribes().size())) {
                    tribeName = getGameData()->getTribes()[check.indianTribeId].singularName;
                }
                dlg->setPlaceholder("%STRING0", tribeName);
                const int compensation = 100;
                dlg->setPlaceholder("%NUMBER1", std::to_string(compensation));

                dlg->setOptionActivatedCallback([this, unitIndex, compensation](Dialog&, int optionIndex) {
                    if (optionIndex == 0) {
                        // "Very well, we shall respect your wishes." -> cancels
                        return;
                    } else if (optionIndex == 1) {
                        // "We offer you %NUMBER1$ for this land."
                        const auto* unit = gameState().getUnit(unitIndex);
                        if (!unit) return;
                        auto nation = static_cast<Colonize::Nation>(unit->owner);
                        uint32_t gold = gameState().getGold(nation);
                        if (gold >= static_cast<uint32_t>(compensation)) {
                            gameState().setGold(nation, gold - compensation);
                            promptColonyNameDialog(unitIndex);
                        }
                    } else if (optionIndex == 2) {
                        // "You are mistaken; this is OUR land now!" -> raises tension
                        promptColonyNameDialog(unitIndex);
                    }
                });
                _activeDialog = std::move(dlg);
                return;
            }
        }
    }

    promptColonyNameDialog(unitIndex);
}

void GameScreen::promptColonyNameDialog(int unitIndex) {
    const auto* u = gameState().getUnit(unitIndex);
    if (!u) return;

    auto nation = static_cast<Colonize::Nation>(u->owner);
    std::vector<std::string> existingNames;
    for (const auto& col : gameState().getColonies()) {
        existingNames.push_back(col.name);
    }

    std::string suggestedName = "Colony";
    if (getGameData()) {
        suggestedName = getGameData()->getSuggestedColonyName(existingNames, nation);
    }

    auto dlg = getDialogManager() ? getDialogManager()->createDialog("COLONY") : nullptr;
    if (dlg) {
        dlg->setInputText(suggestedName);
        dlg->setOptionActivatedCallback([this, unitIndex, suggestedName](Dialog& dialog, int /*optionIndex*/) {
            std::string chosen = dialog.getInputText();
            if (chosen.empty()) {
                chosen = suggestedName;
            }
            finalizeFoundColony(unitIndex, chosen);
        });
        _activeDialog = std::move(dlg);
    }
}

void GameScreen::finalizeFoundColony(int unitIndex, const std::string& name) {
    const bool isFirstColony = !gameState().getHeader().events.buildingAColony;
    const int newColonyIndex = UnitActionSystem::executeFoundColony(gameState(), unitIndex, name, getGameData().get());
    if (newColonyIndex < 0) {
        return;
    }

    if (isFirstColony) {
        gameState().getHeader().events.buildingAColony = 1;
        pushScreen(std::make_unique<WoodcutScreen>(WoodcutEvent::BuildingAColony));
    }

    const auto& col = gameState().getColonies()[newColonyIndex];
    _mapViewport.setSelectedTile(col.x, col.y);
    _mapViewport.centerOnSelectedTile();
    _mapViewport.markMapDirty();
    updateMenuItemState();

    openColonyScreen(newColonyIndex);
}

void GameScreen::triggerNewWorldDiscovery() {
    gameState().setPendingNewWorldDiscovery(false);
    gameState().getEventFlags().discoveryOfTheNewWorld = 1;

    pushScreen(std::make_unique<WoodcutScreen>(
        WoodcutEvent::DiscoveryOfNewWorld,
        "", "",
        [this]() {
            promptLandHoDialog();
        }
    ));
}

void GameScreen::promptLandHoDialog() {
    auto dlg = getDialogManager() ? getDialogManager()->createDialog("LANDHO") : nullptr;
    if (dlg) {
        if (dlg->getInputText().empty()) {
            dlg->setInputText("America");
        }
        dlg->setOptionActivatedCallback([this](Dialog& dialog, int /*optionIndex*/) {
            std::string chosen = dialog.getInputText();
            if (chosen.empty()) {
                chosen = "America";
            }
            const int humanNation = gameState().getHumanPlayerIndex();
            if (humanNation >= 0 && humanNation < Colonize::NUM_NATIONS) {
                gameState().setNewWorldName(humanNation, chosen);
            }
            closeActiveDialog();
        });
        _activeDialog = std::move(dlg);
        _mapViewport.markMapDirty();
    }
}

void GameScreen::promptSailHomeDialog(int unitIndex) {
    if (!getGameData()) return;
    auto dlg = getDialogManager() ? getDialogManager()->createDialog("SAILHOME") : nullptr;
    if (!dlg) {
        DialogSpec spec;
        spec.name = "SAILHOME";
        spec.width = 190;
        spec.lines = {
            "We have reached the {high seas}, Your",
            "Excellency.  Shall we sail for",
            "Europe?"
        };
        DialogSpec::Option opt0;
        opt0.text = "Yes, steady as she goes.";
        spec.options.push_back(opt0);
        DialogSpec::Option opt1;
        opt1.text = "No, let us remain in these waters.";
        spec.options.push_back(opt1);
        dlg = getDialogManager() ? getDialogManager()->createDialog(spec) : nullptr;
        if (!dlg) {
            dlg = std::make_unique<Dialog>(spec);
        }
    }

    dlg->useSmallFont(false);
    dlg->setOptionActivatedCallback([this, unitIndex](Dialog&, int optionIndex) {
        if (optionIndex == 0) { // "Yes, steady as she goes."
            MovementSystem::sendShipToEurope(gameState(), *getGameData(), unitIndex);
            closeActiveDialog();
            focusNextMovableUnit();
            _mapViewport.markMapDirty();
        } else { // "No, let us remain in these waters."
            closeActiveDialog();
            const auto* u = gameState().getUnit(unitIndex);
            if (!u || !MovementSystem::hasMovesRemaining(*getGameData(), *u)) {
                focusNextMovableUnit();
            }
        }
    });
    _activeDialog = std::move(dlg);
    _mapViewport.markMapDirty();
}

void GameScreen::promptLandfallDialog(int shipUnitIndex, int targetX, int targetY) {
    if (!getGameData()) return;

    const bool hasRiver = MovementSystem::hasRiverAt(gameState(), targetX, targetY);
    const bool useLandfall2 = hasRiver && !gameState().isRiverNavigationAllowed();
    const std::string dialogName = useLandfall2 ? "LANDFALL2" : "LANDFALL";

    auto dlg = getDialogManager() ? getDialogManager()->createDialog(dialogName) : nullptr;
    if (!dlg) {
        DialogSpec spec;
        spec.name = dialogName;
        spec.width = 190;
        spec.defaultOption = 1;
        if (useLandfall2) {
            spec.lines = {
                "Our ships cannot navigate up this river,",
                "Excellency.  Shall we make landfall",
                "and leave the ships behind?"
            };
        } else {
            spec.lines = {
                "Shall we make landfall, Your Excellency,",
                "and leave the ships behind?"
            };
        }
        DialogSpec::Option opt0;
        opt0.text = "Stay With Ships";
        spec.options.push_back(opt0);
        DialogSpec::Option opt1;
        opt1.text = "Make Landfall";
        spec.options.push_back(opt1);
        dlg = getDialogManager() ? getDialogManager()->createDialog(spec) : nullptr;
        if (!dlg) {
            dlg = std::make_unique<Dialog>(spec);
        }
    }

    dlg->useSmallFont(false);
    dlg->setOptionActivatedCallback([this, shipUnitIndex, targetX, targetY](Dialog&, int optionIndex) {
        if (optionIndex == 1) { // "Make Landfall"
            // 1. Clear sentry orders from all units inside the boat
            auto contained = MovementSystem::getContainedUnits(gameState(), *getGameData(), shipUnitIndex);
            for (int cargoIdx : contained) {
                if (auto* u = gameState().getUnit(cargoIdx)) {
                    u->order = UnitActionSystem::kOrderNone;
                }
            }

            // 2. The first unit on the boat becomes active and moves ashore onto targetX, targetY
            if (!contained.empty()) {
                const int firstUnit = contained.front();
                gameState().setActiveUnitIndex(firstUnit);
                if (const auto* ship = gameState().getUnit(shipUnitIndex)) {
                    gameState().setActiveUnitMapPosition(ship->x, ship->y);
                    _mapViewport.setSelectedTile(ship->x, ship->y);
                    _mapViewport.centerOnSelectedTile();

                    startUnitMoveAnimation(firstUnit, ship->x, ship->y, targetX, targetY, {}, false);
                }
            }
            closeActiveDialog();
            _mapViewport.markMapDirty();
        } else { // "Stay With Ships" (option 0)
            closeActiveDialog();
            _mapViewport.markMapDirty();
        }
    });

    _activeDialog = std::move(dlg);
    _mapViewport.markMapDirty();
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
            if (_gameState && getGameData()) {
                _gameState->setGameData(getGameData().get());
            }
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
        if (_pendingLoadedGameState && getGameData()) {
            _pendingLoadedGameState->setGameData(getGameData().get());
        }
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
    if (optionIndex == 0) {
        const int active = gameState().getActiveUnitIndex();
        if (active >= 0) {
            UnitActionSystem::disbandUnit(gameState(), active);
            focusNextMovableUnit();
        }
    }
}

void GameScreen::presentRumorDialog(const RumorResolution& rumor) {
    if (!getDialogManager()) {
        return;
    }

    auto dialog = getDialogManager()->createDialog(rumor.dialogName);
    if (!dialog) {
        return;
    }

    dialog->useSmallFont(false);
    dialog->setPortraitAsset(rumor.advisorAsset);

    const std::string goldStr = std::to_string(rumor.goldAmount);
    dialog->setPlaceholder("%NUMBER0$", goldStr);
    dialog->setPlaceholder("%NUMBER0", goldStr);
    dialog->setPlaceholder("%NUMBER1$", goldStr);
    dialog->setPlaceholder("%NUMBER1", goldStr);

    if (!rumor.tribeName.empty()) {
        dialog->setPlaceholder("%STRING0", rumor.tribeName);
        dialog->setPlaceholder("%STRING1", rumor.tribeName);
    }
    if (!rumor.nationName.empty()) {
        dialog->setPlaceholder("%STRING0", rumor.nationName);
        dialog->setPlaceholder("%STRING1", rumor.nationName);
    }

    if (rumor.soundEffectId > 0 && getSoundManager()) {
        getSoundManager()->playMusic(static_cast<Colonize::MusicId>(rumor.soundEffectId), false);
    }

    if (rumor.type == RumorOutcomeType::FountainOfYouth) {
        if (!gameState().getHeader().events.theFountainOfYouth) {
            gameState().getHeader().events.theFountainOfYouth = 1;
            pushScreen(std::make_unique<WoodcutScreen>(WoodcutEvent::FountainOfYouth));
        }
        _pendingDialog = createFountainRecruitDialog(static_cast<Colonize::Nation>(rumor.nation), rumor.immigrantsRecruited);
    }

    if (rumor.type == RumorOutcomeType::BurialMounds) {
        dialog->setOptionActivatedCallback([this, rumor](Dialog&, int optionIndex) {
            if (optionIndex == 0) {
                // "Let us search for treasure!"
                ExplorationSystem::escalateIndianAlarm(gameState(), rumor.nation, 30, rumor.tileX, rumor.tileY);
                RumorResolution mutatedRumor = rumor;
                ExplorationSystem::applyBurialOutcome(gameState(), *getGameData(), mutatedRumor);
                presentBurialDialog(mutatedRumor);
            } else {
                // "Stay clear of those!"
                closeActiveDialog();
            }
        });
    } else if (rumor.type == RumorOutcomeType::SacredBurialAmbush) {
        // Pre-create secondary burial dialog and queue as _pendingDialog
        auto secondaryDlg = getDialogManager()->createDialog(rumor.secondaryDialogName);
        if (secondaryDlg) {
            secondaryDlg->useSmallFont(false);
            secondaryDlg->setPortraitAsset(rumor.advisorAsset);
            const std::string secGoldStr = std::to_string(rumor.secondaryGoldAmount);
            secondaryDlg->setPlaceholder("%NUMBER0$", secGoldStr);
            secondaryDlg->setPlaceholder("%NUMBER0", secGoldStr);
            secondaryDlg->setPlaceholder("%NUMBER1$", secGoldStr);
            secondaryDlg->setPlaceholder("%NUMBER1", secGoldStr);
            _pendingDialog = std::move(secondaryDlg);
        }
    }

    _activeDialog = std::move(dialog);
}

void GameScreen::presentBurialDialog(const RumorResolution& rumor) {
    if (!getDialogManager() || rumor.secondaryDialogName.empty()) {
        return;
    }

    auto dialog = getDialogManager()->createDialog(rumor.secondaryDialogName);
    if (!dialog) {
        return;
    }

    dialog->useSmallFont(false);
    dialog->setPortraitAsset(rumor.advisorAsset);

    const std::string goldStr = std::to_string(rumor.secondaryGoldAmount);
    dialog->setPlaceholder("%NUMBER0$", goldStr);
    dialog->setPlaceholder("%NUMBER0", goldStr);
    dialog->setPlaceholder("%NUMBER1$", goldStr);
    dialog->setPlaceholder("%NUMBER1", goldStr);

    _activeDialog = std::move(dialog);
}

void GameScreen::openTileUnitSelectionDialog(int tileX, int tileY, const std::vector<int>& unitIndices) {
    if (!getDialogManager() || unitIndices.empty()) {
        return;
    }

    const auto* font = getFontManager() ? getFontManager()->getNormalFont() : nullptr;
    const auto* gd = getGameData() ? getGameData().get() : nullptr;
    auto dialog = createTileUnitSelectionDialog(
        *getDialogManager(),
        gameState(),
        gd,
        unitIndices,
        gameState().getActiveUnitIndex(),
        font
    );
    if (!dialog) {
        return;
    }

    const auto sortedIndices = sortUnitsForTileSelection(gameState(), gd, unitIndices);
    dialog->setOptionActivatedCallback([this, sortedIndices, tileX, tileY](Dialog& dlg, int selectedOption) {
        if (selectedOption >= 0 && selectedOption < static_cast<int>(sortedIndices.size())) {
            const int chosenUnit = sortedIndices[selectedOption];
            auto* u = gameState().getUnit(chosenUnit);
            if (u && u->order != UnitActionSystem::kOrderNone) {
                // Clear the active order and keep the dialog open
                u->order = UnitActionSystem::kOrderNone;
                u->turnsWorked = 0;
                u->moves = 0;
                if (selectedOption < static_cast<int>(dlg.getOptions().size())) {
                    if (dlg.getOptions()[selectedOption].unitIcon.has_value()) {
                        dlg.getOptions()[selectedOption].unitIcon->order = UnitActionSystem::kOrderNone;
                    }
                }
                dlg.keepOpen();
                updateMenuItemState();
                return;
            }

            // Unit has no active order: activate it and close dialog
            gameState().setActiveUnitIndex(chosenUnit);
            _canAutoEndTurn = true;
            _mapViewport.setSelectedTile(tileX, tileY);
            updateMenuItemState();
        }
    });

    _activeDialog = std::move(dialog);
}

std::unique_ptr<Dialog> GameScreen::createFountainRecruitDialog(Colonize::Nation nation, int remainingCount) {
    if (!getDialogManager() || !getGameData() || remainingCount <= 0) {
        return nullptr;
    }

    auto dialog = getDialogManager()->createDialog("LOSTCITY0");
    if (!dialog) {
        return nullptr;
    }

    dialog->useSmallFont(false);

    // Populate options with current 3 recruit slots
    std::vector<DialogOption> options;
    const auto& professions = getGameData()->getProfessions();
    for (int slot = 0; slot < 3; ++slot) {
        uint8_t profIdx = gameState().getRecruit(nation, slot);
        std::string title;
        if (profIdx < professions.size()) {
            title = professions[profIdx].expertTitle.empty() ? professions[profIdx].name : professions[profIdx].expertTitle;
        } else {
            title = "Colonist";
        }
        DialogOption opt;
        opt.text = title;
        opt.enabled = true;
        options.push_back(std::move(opt));
    }
    dialog->setOptions(std::move(options));

    dialog->setOptionActivatedCallback([this, nation, remainingCount](Dialog&, int selectedSlot) {
        if (selectedSlot < 0 || selectedSlot >= 3) {
            selectedSlot = 0;
        }

        // 1. Spawn unit on European harbor dock with Sentry order
        uint8_t chosenProf = gameState().getRecruit(nation, selectedSlot);
        Colonize::UnitData unit{};
        unit.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
        unit.owner = static_cast<uint8_t>(nation);
        unit.profession = chosenProf;
        unit.moves = 0;
        unit.order = UnitActionSystem::kOrderSentry;
        unit.setEuropeTransitState(Colonize::EuropeTransitState::Docks, static_cast<uint8_t>(nation));
        unit.transportChain.prevUnitIdx = -1;
        unit.transportChain.nextUnitIdx = -1;
        gameState().addUnit(unit);

        // 2. Roll a new replacement recruit using authentic game odds
        uint8_t replacement = ExplorationSystem::rollRecruitProfession(gameState(), *getGameData(), nation);
        gameState().setRecruit(nation, selectedSlot, replacement);

        // 3. Decrement remaining wave count and present next prompt if needed
        int nextRemaining = remainingCount - 1;
        if (nextRemaining > 0) {
            _pendingDialog = createFountainRecruitDialog(nation, nextRemaining);
        } else {
            _pendingDialog.reset();
        }
    });

    return dialog;
}

} // namespace Viceroy