#include "screens/GameScreen.h"
#include "screens/ClosingCelebrationScreen.h"
#include "screens/DeclarationSignatureScreen.h"
#include "screens/EditTradeRouteScreen.h"
#include "screens/KingAudienceScreen.h"
#include "screens/OpeningCinematicScreen.h"
#include "managers/SoundManager.h"
#include "UnitActionSystem.h"
#include "game/FogOfWarSystem.h"
#include "game/MovementSystem.h"
#include "game/OptionRegistry.h"
#include "game/ClientConfig.h"
#include "game/TradeRouteSystem.h"
#include "game/UnitSelectionDialog.h"
#include "game/ai/AITurnManager.h"
#include "models/Colony.h"
#include "rendering/LabelManager.h"
#include "rendering/RenderUtils.h"
#include "rendering/WindowFrameRenderer.h"
#include "rendering/TileRenderer.h"
#include "PaletteConstants.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <filesystem>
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
constexpr char kNewVsvSaveDialog[] = "VICEROY_NEWSAVE";
constexpr char kOverwriteSaveDialog[] = "VICEROY_OVERWRITESAVE";
constexpr char kDeleteSaveDialog[] = "VICEROY_DELETESAVE";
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
    if (dlg) {
        dlg->useSmallFont(false);
    }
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
            setActiveDialog(std::move(dialog));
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
            setActiveDialog(std::move(dialog));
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
            setActiveDialog(std::move(dialog));
        }
    }
}

void GameScreen::openSaveGameDialog() {
    if (!getDialogManager()) {
        return;
    }

    const bool requiresVsv = gameState().requiresNativeSaveFormat();
    _saveSlots = enumerateAllSaveSlots(
        getAssetsPath(), getGameData().get(), getLabelManager(),
        /*includeNewVsvAction=*/true, getEffectiveVsvSavesPath());
    setActiveDialog(createSaveGameDialog(*getDialogManager(), _saveSlots, requiresVsv));
}

void GameScreen::openLoadGameDialog() {
    if (!getDialogManager()) {
        return;
    }

    _saveSlots = enumerateSaveSlots(
        getAssetsPath(), getGameData().get(), getLabelManager(),
        getEffectiveVsvSavesPath());
    setActiveDialog(createLoadGameDialog(*getDialogManager(), _saveSlots));
}

void GameScreen::openDeleteSaveDialog(const SaveSlotInfo& slot, bool returnToSaveDialog) {
    if (!getDialogManager() || !slot.occupied || !slot.isVsv() || slot.isCreateNewVsv()) {
        return;
    }
    _pendingDeleteSlot = slot;
    _deleteReturnToSaveDialog = returnToSaveDialog;
    _activeDialogOnDismiss = [this]() {
        _pendingDeleteSlot = SaveSlotInfo{};
        if (_deleteReturnToSaveDialog) {
            openSaveGameDialog();
        } else {
            openLoadGameDialog();
        }
    };
    setActiveDialog(createDeleteSaveDialog(*getDialogManager(), slot));
}


void GameScreen::openDeclareDialog() {
    auto& state = gameState();
    if (state.isRevolution()) {
        openDialogByName("ALREADYREVOLUTION");
        return;
    }

    const auto humanNation = state.getHumanNation();
    int solPct = state.calculateRebelSentiment(humanNation);
    if (solPct < 50) {
        // @TOOTORY: Only {%NUMBER0%%} of the colonists support the independence movement...
        if (!getDialogManager()) return;
        auto dlg = getDialogManager()->createDialog("TOOTORY");
        if (dlg) {
            dlg->setPlaceholder("%NUMBER0%", std::to_string(solPct) + "%");
            dlg->setPlaceholder("%NUMBER0", std::to_string(solPct));
            setActiveDialog(std::move(dlg));
            _mapViewport.markMapDirty();
        }
        return;
    }

    // @DECLARE: Shall we declare our independence from {%STRING0}, Your Excellency?
    if (!getDialogManager()) return;
    auto dlg = getDialogManager()->createDialog(kDeclareDialog);
    if (dlg) {
        std::string countryName = "England";
        if (getGameData()) {
            if (const auto* country = getGameData()->getCountryByIndex(static_cast<int>(humanNation))) {
                countryName = country->name;
            }
        }
        dlg->setPlaceholder("%STRING0", countryName);
        setActiveDialog(std::move(dlg));
        _mapViewport.markMapDirty();
    }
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
    if (!u || u->type == 0xFF || u->isInEuropeOrTransit()) {
        return;
    }

    // Pressing 'B' while standing on a friendly colony joins it
    auto& cols = gameState().getColonies();
    for (size_t i = 0; i < cols.size(); ++i) {
        if (cols[i].x == u->x && cols[i].y == u->y && cols[i].nation == u->owner) {
            if (Colony::canAddUnitToColony(cols[i], active, gameState())) {
                const int cx = cols[i].x;
                const int cy = cols[i].y;
                if (Colony::addUnitToColony(cols[i], gameState(), active) >= 0) {
                    gameState().updateUnitLayer1Bit(cx, cy);
                    _mapViewport.markMapDirty();
                    focusNextMovableUnit();
                }
            }
            return;
        }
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
                setActiveDialog(std::move(dlg));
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
            setActiveDialog(std::move(dlg));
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
                constexpr int compensation = 100;
                dlg->setPlaceholder("%NUMBER1", std::to_string(compensation));

                dlg->setOptionActivatedCallback([this, unitIndex](Dialog&, int optionIndex) {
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
                setActiveDialog(std::move(dlg));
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
        setActiveDialog(std::move(dlg));
    }
}

void GameScreen::finalizeFoundColony(int unitIndex, const std::string& name) {
    const bool isFirstColony = !gameState().getHeader().events.buildingAColony;
    const int newColonyIndex = UnitActionSystem::executeFoundColony(gameState(), unitIndex, name, getGameData().get());
    if (newColonyIndex < 0) {
        return;
    }

    playSound(Colonize::SoundId::ColonyFounded);

    const auto& col = gameState().getColonies()[newColonyIndex];
    _mapViewport.setSelectedTile(col.x, col.y);
    _mapViewport.centerOnSelectedTile();
    _mapViewport.markMapDirty();
    updateMenuItemState();

    if (isFirstColony) {
        gameState().getHeader().events.buildingAColony = 1;
        pushScreen(std::make_unique<WoodcutScreen>(
            WoodcutEvent::BuildingAColony,
            "", "",
            [this, newColonyIndex]() {
                openColonyScreen(newColonyIndex);
            }
        ));
    } else {
        openColonyScreen(newColonyIndex);
    }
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
    auto advanceAfterLandHo = [this]() {
        const int active = gameState().getActiveUnitIndex();
        const auto* u = (active >= 0) ? gameState().getUnit(active) : nullptr;
        if (!u || !getGameData() ||
            !MovementSystem::hasMovesRemaining(*getGameData(), *u, gameState())) {
            focusNextMovableUnit();
        }
    };
    auto dlg = getDialogManager() ? getDialogManager()->createDialog("LANDHO") : nullptr;
    if (dlg) {
        if (dlg->getInputText().empty()) {
            dlg->setInputText("America");
        }
        _activeDialogOnDismiss = advanceAfterLandHo;
        dlg->setOptionActivatedCallback([this, advanceAfterLandHo](Dialog& dialog, int /*optionIndex*/) {
            std::string chosen = dialog.getInputText();
            if (chosen.empty()) {
                chosen = "America";
            }
            const int humanNation = gameState().getHumanPlayerIndex();
            if (humanNation >= 0 && humanNation < Colonize::NUM_NATIONS) {
                gameState().setNewWorldName(humanNation, chosen);
            }
            closeActiveDialog();
            triggerTutorialHint(2);
            if (_activeDialog) {
                _activeDialogOnDismiss = advanceAfterLandHo;
                _activeDialog->setOptionActivatedCallback([this, advanceAfterLandHo](Dialog&, int) {
                    closeActiveDialog();
                    advanceAfterLandHo();
                });
            } else {
                advanceAfterLandHo();
            }
        });
        setActiveDialog(std::move(dlg));
        _mapViewport.markMapDirty();
    } else {
        advanceAfterLandHo();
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

    auto focusIfNoMoves = [this, unitIndex]() {
        const auto* u = gameState().getUnit(unitIndex);
        if (!u || !getGameData() ||
            !MovementSystem::hasMovesRemaining(*getGameData(), *u, gameState())) {
            focusNextMovableUnit();
        }
    };
    dlg->useSmallFont(false);
    _activeDialogOnDismiss = focusIfNoMoves;
    dlg->setOptionActivatedCallback([this, unitIndex, focusIfNoMoves](Dialog&, int optionIndex) {
        if (optionIndex == 0) { // "Yes, steady as she goes."
            MovementSystem::sendShipToEurope(gameState(), *getGameData(), unitIndex);
            closeActiveDialog();
            focusNextMovableUnit();
            _mapViewport.markMapDirty();
        } else { // "No, let us remain in these waters."
            closeActiveDialog();
            focusIfNoMoves();
        }
    });
    setActiveDialog(std::move(dlg));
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

    auto focusIfShipExhausted = [this, shipUnitIndex]() {
        const auto* ship = gameState().getUnit(shipUnitIndex);
        if (!ship || !getGameData() ||
            !MovementSystem::hasMovesRemaining(*getGameData(), *ship, gameState())) {
            focusNextMovableUnit();
        }
    };
    dlg->useSmallFont(false);
    _activeDialogOnDismiss = focusIfShipExhausted;
    dlg->setOptionActivatedCallback([this, shipUnitIndex, targetX, targetY, focusIfShipExhausted](Dialog&, int optionIndex) {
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
                syncEndOfTurnState();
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
            focusIfShipExhausted();
            _mapViewport.markMapDirty();
        }
    });

    setActiveDialog(std::move(dlg));
    _mapViewport.markMapDirty();
}

void GameScreen::openSailToPortDialog() {
    const int active = gameState().getActiveUnitIndex();
    if (active < 0 || !getGameData()) return;
    const auto* u = gameState().getUnit(active);
    if (!u || u->type == 0xFF || !MovementSystem::isNavalUnit(*getGameData(), u->type)) {
        return;
    }

    const int humanNation = gameState().getHumanPlayerIndex();
    if (humanNation < 0) return;

    std::vector<uint16_t> dests;
    dests.push_back(Colonize::TRADE_ROUTE_DEST_EUROPE);
    const auto& cols = gameState().getColonies();
    for (size_t i = 0; i < cols.size(); ++i) {
        if (cols[i].nation == static_cast<uint8_t>(humanNation) &&
            (Colony::isCoastal(cols[i], gameState()) ||
             UnitActionSystem::isCoastalTile(gameState(), cols[i].x, cols[i].y))) {
            dests.push_back(static_cast<uint16_t>(i));
        }
    }

    openPaginatedTradeColonyDialog(
        kSailPortDialog, 0, dests, 0,
        [this, active](uint16_t dest) {
            closeActiveDialog();
            auto* unit = gameState().getUnit(active);
            if (!unit || !getGameData()) return;
            if (dest == Colonize::TRADE_ROUTE_DEST_EUROPE) {
                if (gameState().isRevolution()) {
                    if (getDialogManager()) {
                        if (auto dlg = getDialogManager()->createDialog("EUROPENOTLEAVE")) {
                            setActiveDialog(std::move(dlg));
                            _mapViewport.markMapDirty();
                        }
                    }
                    return;
                }
                if (MovementSystem::isSeaLane(gameState(), unit->x, unit->y)) {
                    unit->setGoToEurope(false);
                    MovementSystem::sendShipToEurope(gameState(), *getGameData(), active);
                    _mapViewport.markMapDirty();
                    focusNextMovableUnit();
                    return;
                }
                const SDL_Point seaLane = MovementSystem::findBestSeaLaneForEurope(
                    gameState(), *getGameData(), *unit);
                if (seaLane.x >= 0 && MovementSystem::isSeaLane(gameState(), seaLane.x, seaLane.y)) {
                    executeDragMove(seaLane.x, seaLane.y, true);
                }
            } else if (dest < gameState().getColonies().size()) {
                const auto& col = gameState().getColonies()[dest];
                executeDragMove(col.x, col.y);
            }
        });
}

void GameScreen::openTravelPlaceDialog() {
    const int active = gameState().getActiveUnitIndex();
    if (active < 0 || !getGameData()) return;
    const auto* u = gameState().getUnit(active);
    if (!u || u->type == 0xFF || MovementSystem::isNavalUnit(*getGameData(), u->type)) {
        return;
    }

    const int humanNation = gameState().getHumanPlayerIndex();
    if (humanNation < 0) return;

    std::vector<uint16_t> dests;
    const auto& cols = gameState().getColonies();
    for (size_t i = 0; i < cols.size(); ++i) {
        if (cols[i].nation == static_cast<uint8_t>(humanNation)) {
            dests.push_back(static_cast<uint16_t>(i));
        }
    }
    if (dests.empty()) return;

    openPaginatedTradeColonyDialog(
        kTravelPlaceDialog, 0, dests, 0,
        [this](uint16_t dest) {
            closeActiveDialog();
            if (dest < gameState().getColonies().size()) {
                const auto& col = gameState().getColonies()[dest];
                executeDragMove(col.x, col.y);
            }
        });
}

void GameScreen::enqueueStatusMessages(const std::vector<std::string>& msgs) {
    for (const auto& msg : msgs) {
        if (!msg.empty()) {
            _statusMessageQueue.push_back(msg);
        }
    }
    if (_activeStatusMessage.empty() && !_statusMessageQueue.empty()) {
        _activeStatusMessage = std::move(_statusMessageQueue.front());
        _statusMessageQueue.pop_front();
        _statusMessageTimer = 2.5f;
    }
}

void GameScreen::showStatusMessage(const std::string& msg) {
    if (msg.empty()) return;
    _activeStatusMessage = msg;
    _statusMessageTimer = 2.5f;
}

void GameScreen::openPaginatedTradeColonyDialog(
    const std::string& dialogName,
    int number0,
    const std::vector<uint16_t>& dests,
    size_t pageStart,
    std::function<void(uint16_t)> onPicked
) {
    if (!getDialogManager() || dests.empty()) return;

    DialogSpec spec;
    spec.name = dialogName;
    spec.width = 190;
    spec.smallFont = true;
    spec.compactOptionSpacing = true;
    if (const auto* entry = getDialogManager()->getEntry(dialogName)) {
        for (const auto& line : entry->lines) {
            spec.lines.push_back(line.getFormattedText());
        }
        if (entry->ui.width.has_value()) {
            spec.width = entry->ui.width;
        }
    }

    constexpr size_t kPageSize = 10;
    const size_t total = dests.size();
    const size_t safeStart = (pageStart < total) ? pageStart : 0;
    const size_t endIdx = std::min(total, safeStart + kPageSize);
    const int humanNation = std::max(0, gameState().getHumanPlayerIndex());
    const Colonize::GameData emptyGd;
    const Colonize::GameData& refGd = getGameData() ? *getGameData() : emptyGd;

    std::vector<uint16_t> optDests;
    for (size_t i = safeStart; i < endIdx; ++i) {
        DialogSpec::Option opt;
        opt.text = TradeRouteSystem::formatDestinationName(
            gameState(), refGd, static_cast<uint8_t>(humanNation), dests[i]);
        opt.enabled = true;
        spec.options.push_back(std::move(opt));
        optDests.push_back(dests[i]);
    }

    bool hasMore = false;
    size_t nextStart = 0;
    if (total > kPageSize) {
        hasMore = true;
        nextStart = (endIdx < total) ? endIdx : 0;
        std::string moreLabel = "+ More +";
        if (getLabelManager()) {
            std::string s = getLabelManager()->getLabel("MISC", 105);
            if (!s.empty()) moreLabel = s;
        } else if (getGameData()) {
            const auto lines = getGameData()->getLabelSectionLines("MISC");
            if (105 < lines.size() && !lines[105].empty()) moreLabel = lines[105];
        }
        DialogSpec::Option moreOpt;
        moreOpt.text = moreLabel;
        moreOpt.enabled = true;
        spec.options.push_back(std::move(moreOpt));
    }

    spec.optionActivatedCallback = [this, dialogName, number0, dests, optDests, hasMore, nextStart, onPicked](Dialog&, int optIdx) {
        if (optIdx < 0) return;
        if (optIdx < static_cast<int>(optDests.size())) {
            onPicked(optDests[static_cast<size_t>(optIdx)]);
        } else if (hasMore && optIdx == static_cast<int>(optDests.size())) {
            openPaginatedTradeColonyDialog(dialogName, number0, dests, nextStart, onPicked);
        }
    };

    auto dlg = getDialogManager()->createDialog(spec);
    if (!dlg) return;
    if (number0 > 0) {
        dlg->setPlaceholder("%NUMBER0", std::to_string(number0));
    }
    if (_activeDialog) {
        _pendingDialog = std::move(dlg);
    } else {
        setActiveDialog(std::move(dlg));
    }
    _mapViewport.markMapDirty();
}

void GameScreen::openTradeRouteCreateStop1Dialog(
    uint16_t stop0Dest,
    uint8_t routeType,
    const std::string& routeName,
    size_t /*pageStart*/
) {
    const int human = std::max(0, gameState().getHumanPlayerIndex());
    auto validDests = TradeRouteSystem::getValidDestinations(
        gameState(), static_cast<uint8_t>(human), routeType, static_cast<int>(stop0Dest));
    if (validDests.empty()) {
        return;
    }

    openPaginatedTradeColonyDialog(
        kTradeStartDialog,
        2,
        validDests,
        0,
        [this, stop0Dest, routeType, routeName](uint16_t stop1Dest) {
            const int newIdx = TradeRouteSystem::createTradeRoute(
                gameState(), routeName, routeType, stop0Dest, stop1Dest);
            if (newIdx >= 0) {
                pushScreen(std::make_unique<EditTradeRouteScreen>(
                    gameState(), getGameData().get(), newIdx));
            }
        }
    );
}

void GameScreen::openTradeStartDialog() {
    if (!getDialogManager()) return;

    if (gameState().getTradeRouteCount() >= Colonize::MAX_TRADE_ROUTES) {
        auto dlg = getDialogManager()->createDialog("TRADEMANY");
        if (dlg) {
            dlg->setPlaceholder("%NUMBER0", std::to_string(Colonize::MAX_TRADE_ROUTES));
            dlg->setOptionActivatedCallback([this](Dialog&, int) {
                closeActiveDialog();
            });
            setActiveDialog(std::move(dlg));
            _mapViewport.markMapDirty();
        }
        return;
    }

    const int humanNation = std::max(0, gameState().getHumanPlayerIndex());
    std::vector<uint16_t> colonies;
    for (size_t i = 0; i < gameState().getColonies().size(); ++i) {
        if (gameState().getColonies()[i].nation == static_cast<uint8_t>(humanNation)) {
            colonies.push_back(static_cast<uint16_t>(i));
        }
    }
    if (colonies.empty()) {
        auto dlg = getDialogManager()->createDialog("TRADENONE");
        if (dlg) {
            dlg->setOptionActivatedCallback([this](Dialog&, int) { closeActiveDialog(); });
            setActiveDialog(std::move(dlg));
            _mapViewport.markMapDirty();
        }
        return;
    }

    openPaginatedTradeColonyDialog(
        kTradeStartDialog,
        1,
        colonies,
        0,
        [this](uint16_t stop0Dest) {
            auto promptRouteName = [this, stop0Dest](uint8_t routeType) {
                const Colonize::GameData emptyGd;
                const Colonize::GameData& refGd = getGameData() ? *getGameData() : emptyGd;
                const std::string suggestedName = TradeRouteSystem::generateDefaultRouteName(
                    gameState(), refGd, stop0Dest);
                auto nameDlg = getDialogManager()->createDialog("TRADENAME");
                if (!nameDlg) return;
                nameDlg->setInputText(suggestedName);
                nameDlg->setOptionActivatedCallback([this, stop0Dest, routeType, suggestedName](Dialog& d, int) {
                    std::string chosen = d.getInputText();
                    while (!chosen.empty() && chosen.back() == ' ') chosen.pop_back();
                    if (chosen.empty()) chosen = suggestedName;
                    openTradeRouteCreateStop1Dialog(stop0Dest, routeType, chosen, 0);
                });
                _pendingDialog = std::move(nameDlg);
            };

            if (TradeRouteSystem::isColonyCoastal(gameState(), static_cast<int>(stop0Dest))) {
                auto typeDlg = getDialogManager()->createDialog("TRADETYPE");
                if (typeDlg) {
                    typeDlg->setOptionActivatedCallback([promptRouteName](Dialog&, int opt) {
                        const uint8_t rType = (opt == 0) ? 1 : 0; // 0 = Sea route, 1 = Land route
                        promptRouteName(rType);
                    });
                    _pendingDialog = std::move(typeDlg);
                    return;
                }
            }
            promptRouteName(0);
        }
    );
}

void GameScreen::openTradeSelectDialog() {
    if (!getDialogManager()) return;
    const uint16_t count = gameState().getTradeRouteCount();
    if (count == 0) {
        auto dlg = getDialogManager()->createDialog("TRADENONE");
        if (dlg) {
            dlg->setOptionActivatedCallback([this](Dialog&, int) { closeActiveDialog(); });
            setActiveDialog(std::move(dlg));
            _mapViewport.markMapDirty();
        }
        return;
    }

    DialogSpec spec;
    spec.name = kTradeSelectDialog;
    spec.width = 190;
    spec.smallFont = true;
    spec.compactOptionSpacing = true;
    if (const auto* entry = getDialogManager()->getEntry(kTradeSelectDialog)) {
        for (const auto& line : entry->lines) {
            spec.lines.push_back(line.getFormattedText());
        }
        if (entry->ui.width.has_value()) spec.width = entry->ui.width;
    }
    for (uint16_t i = 0; i < count; ++i) {
        if (const auto* r = gameState().getTradeRoute(i)) {
            DialogSpec::Option opt;
            opt.text = r->name;
            opt.enabled = true;
            spec.options.push_back(std::move(opt));
        }
    }
    spec.optionActivatedCallback = [this](Dialog&, int opt) {
        if (opt >= 0 && opt < static_cast<int>(gameState().getTradeRouteCount())) {
            pushScreen(std::make_unique<EditTradeRouteScreen>(
                gameState(), getGameData().get(), opt));
        }
    };
    setActiveDialog(getDialogManager()->createDialog(spec));
    _mapViewport.markMapDirty();
}

void GameScreen::openTradeDeleteDialog() {
    if (!getDialogManager()) return;
    const uint16_t count = gameState().getTradeRouteCount();
    if (count == 0) {
        auto dlg = getDialogManager()->createDialog("TRADENONE");
        if (dlg) {
            dlg->setOptionActivatedCallback([this](Dialog&, int) { closeActiveDialog(); });
            setActiveDialog(std::move(dlg));
            _mapViewport.markMapDirty();
        }
        return;
    }

    DialogSpec spec;
    spec.name = kTradeDeleteDialog;
    spec.width = 190;
    spec.smallFont = true;
    spec.compactOptionSpacing = true;
    if (const auto* entry = getDialogManager()->getEntry(kTradeDeleteDialog)) {
        for (const auto& line : entry->lines) {
            spec.lines.push_back(line.getFormattedText());
        }
        if (entry->ui.width.has_value()) spec.width = entry->ui.width;
    }
    for (uint16_t i = 0; i < count; ++i) {
        if (const auto* r = gameState().getTradeRoute(i)) {
            DialogSpec::Option opt;
            opt.text = r->name;
            opt.enabled = true;
            spec.options.push_back(std::move(opt));
        }
    }
    spec.optionActivatedCallback = [this](Dialog&, int routeIdx) {
        const auto* route = gameState().getTradeRoute(routeIdx);
        if (!route) return;
        auto sureDlg = getDialogManager()->createDialog("SUREDELETE");
        if (!sureDlg) return;
        sureDlg->setPlaceholder("%STRING0", route->name);
        sureDlg->setOptionActivatedCallback([this, routeIdx](Dialog&, int confirmOpt) {
            if (confirmOpt == 0) {
                const Colonize::GameData emptyGd;
                const Colonize::GameData& refGd = getGameData() ? *getGameData() : emptyGd;
                TradeRouteSystem::deleteTradeRoute(gameState(), refGd, routeIdx);
                _mapViewport.markMapDirty();
            }
        });
        _pendingDialog = std::move(sureDlg);
    };
    setActiveDialog(getDialogManager()->createDialog(spec));
    _mapViewport.markMapDirty();
}

void GameScreen::openBeginTradeRouteDialog() {
    if (!getDialogManager() || !getGameData()) return;
    const int active = gameState().getActiveUnitIndex();
    const auto* u = (active >= 0) ? gameState().getUnit(active) : nullptr;
    if (!u || !TradeRouteSystem::canAssignUnitToTradeRoute(*getGameData(), *u)) {
        return;
    }

    const uint16_t count = gameState().getTradeRouteCount();
    if (count == 0) {
        auto dlg = getDialogManager()->createDialog("TRADENONE");
        if (dlg) {
            dlg->setOptionActivatedCallback([this](Dialog&, int) { closeActiveDialog(); });
            setActiveDialog(std::move(dlg));
            _mapViewport.markMapDirty();
        }
        return;
    }

    const uint8_t wantType = TradeRouteSystem::isSeaUnit(*getGameData(), u->type) ? 1 : 0;
    std::vector<int> matchingIndices;
    for (uint16_t i = 0; i < count; ++i) {
        if (const auto* r = gameState().getTradeRoute(i)) {
            if (r->type == wantType) {
                matchingIndices.push_back(static_cast<int>(i));
            }
        }
    }

    if (matchingIndices.empty()) {
        auto dlg = getDialogManager()->createDialog("TRADENONE2");
        if (dlg) {
            std::string typeWord = wantType ? "sea" : "land";
            const size_t labelIdx = wantType ? 3 : 4;
            if (getLabelManager()) {
                std::string s = getLabelManager()->getLabel("ROUTE", labelIdx);
                if (!s.empty()) typeWord = s;
            } else {
                const auto lines = getGameData()->getLabelSectionLines("ROUTE");
                if (labelIdx < lines.size() && !lines[labelIdx].empty()) typeWord = lines[labelIdx];
            }
            std::transform(typeWord.begin(), typeWord.end(), typeWord.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            dlg->setPlaceholder("%STRING0", typeWord);
            dlg->setOptionActivatedCallback([this](Dialog&, int) { closeActiveDialog(); });
            setActiveDialog(std::move(dlg));
            _mapViewport.markMapDirty();
        }
        return;
    }

    DialogSpec spec;
    spec.name = kTradeSelectDialog;
    spec.width = 190;
    spec.smallFont = true;
    spec.compactOptionSpacing = true;
    if (const auto* entry = getDialogManager()->getEntry(kTradeSelectDialog)) {
        for (const auto& line : entry->lines) {
            spec.lines.push_back(line.getFormattedText());
        }
        if (entry->ui.width.has_value()) spec.width = entry->ui.width;
    }
    for (int rIdx : matchingIndices) {
        if (const auto* r = gameState().getTradeRoute(rIdx)) {
            DialogSpec::Option opt;
            opt.text = r->name;
            opt.enabled = true;
            spec.options.push_back(std::move(opt));
        }
    }

    spec.optionActivatedCallback = [this, active, wantType, matchingIndices](Dialog&, int opt) {
        if (opt < 0 || opt >= static_cast<int>(matchingIndices.size())) return;
        const int chosenRouteIdx = matchingIndices[static_cast<size_t>(opt)];
        const auto* route = gameState().getTradeRoute(chosenRouteIdx);
        if (!route || route->entries == 0) return;

        const std::string stopDlgName = wantType ? kSailPortDialog : kTravelPlaceDialog;
        DialogSpec stopSpec;
        stopSpec.name = stopDlgName;
        stopSpec.width = 190;
        if (const auto* entry = getDialogManager()->getEntry(stopDlgName)) {
            for (const auto& line : entry->lines) {
                stopSpec.lines.push_back(line.getFormattedText());
            }
            if (entry->ui.width.has_value()) stopSpec.width = entry->ui.width;
        }
        const uint8_t nation = gameState().getUnit(active) ? gameState().getUnit(active)->owner : 0;
        for (uint8_t s = 0; s < route->entries; ++s) {
            DialogSpec::Option sOpt;
            sOpt.text = TradeRouteSystem::formatDestinationName(
                gameState(), *getGameData(), nation, route->entry[s].destination);
            sOpt.enabled = true;
            stopSpec.options.push_back(std::move(sOpt));
        }
        stopSpec.optionActivatedCallback = [this, active, chosenRouteIdx](Dialog&, int stopIdx) {
            if (!getGameData()) return;
            if (!TradeRouteSystem::assignUnitToTradeRoute(gameState(), active, chosenRouteIdx, stopIdx)) {
                return;
            }
            if (!startTradeRouteUnitMove(active, true, /*usePendingDialog=*/true)) {
                focusNextMovableUnit();
                _mapViewport.markMapDirty();
            }
        };
        _pendingDialog = getDialogManager()->createDialog(stopSpec);
    };

    setActiveDialog(getDialogManager()->createDialog(spec));
    _mapViewport.markMapDirty();
}

void GameScreen::openOverboardDialog() {
    if (!getDialogManager() || !getGameData()) return;
    const int active = gameState().getActiveUnitIndex();
    const auto* u = (active >= 0) ? gameState().getUnit(active) : nullptr;
    if (!u || !TradeRouteSystem::canAssignUnitToTradeRoute(*getGameData(), *u)) return;

    std::vector<int> holdSlots;
    DialogSpec spec;
    spec.name = "OVERBOARD";
    spec.width = 190;
    if (const auto* entry = getDialogManager()->getEntry("OVERBOARD")) {
        for (const auto& line : entry->lines) {
            spec.lines.push_back(line.getFormattedText());
        }
        if (entry->ui.width.has_value()) spec.width = entry->ui.width;
    }

    const int activeHolds = u->getActiveCommodityHoldCount();
    for (int s = 0; s < activeHolds; ++s) {
        if (u->cargoHold[s] == 0) continue;
        const uint8_t cargoIdx = u->getCargoItem(s);
        std::string cName = (cargoIdx < getGameData()->getCargos().size())
            ? getGameData()->getCargos()[cargoIdx].name : "";
        DialogSpec::Option opt;
        opt.text = std::to_string(u->cargoHold[s]) + " " + cName;
        opt.enabled = true;
        spec.options.push_back(std::move(opt));
        holdSlots.push_back(s);
    }

    if (holdSlots.empty()) return;

    spec.optionActivatedCallback = [this, active, holdSlots](Dialog&, int optIdx) {
        if (!getGameData() || optIdx < 0 || optIdx >= static_cast<int>(holdSlots.size())) return;
        TradeRouteSystem::dumpCargoHoldOverboard(
            gameState(), *getGameData(), active, holdSlots[static_cast<size_t>(optIdx)]);
        _mapViewport.markMapDirty();
    };
    setActiveDialog(getDialogManager()->createDialog(spec));
    _mapViewport.markMapDirty();
}

void GameScreen::handleLoadCargoAction() {
    if (!getGameData()) return;
    const int active = gameState().getActiveUnitIndex();
    const auto* u = (active >= 0) ? gameState().getUnit(active) : nullptr;
    if (!u || u->isInEuropeOrTransit() || !TradeRouteSystem::canAssignUnitToTradeRoute(*getGameData(), *u)) return;

    int colIdx = -1;
    const auto& colonies = gameState().getColonies();
    for (int i = 0; i < static_cast<int>(colonies.size()); ++i) {
        if (colonies[i].x == u->x && colonies[i].y == u->y && colonies[i].nation == u->owner) {
            colIdx = i;
            break;
        }
    }
    if (colIdx < 0) return;

    const int loaded = TradeRouteSystem::autoLoadBestCargoAtColony(gameState(), *getGameData(), active, colIdx);
    if (loaded < 0) {
        std::string msg = "No cargo ready for transport!";
        if (getLabelManager()) {
            std::string s = getLabelManager()->getLabel("MISC", 20);
            if (!s.empty()) msg = s;
        } else {
            const auto lines = getGameData()->getLabelSectionLines("MISC");
            if (20 < lines.size() && !lines[20].empty()) msg = lines[20];
        }
        showStatusMessage(msg);
    }
    _mapViewport.markMapDirty();
}

void GameScreen::handleUnloadCargoAction() {
    if (!getGameData()) return;
    const int active = gameState().getActiveUnitIndex();
    const auto* u = (active >= 0) ? gameState().getUnit(active) : nullptr;
    if (!u || u->isInEuropeOrTransit() || !TradeRouteSystem::canAssignUnitToTradeRoute(*getGameData(), *u)) return;

    int colIdx = -1;
    const auto& colonies = gameState().getColonies();
    for (int i = 0; i < static_cast<int>(colonies.size()); ++i) {
        if (colonies[i].x == u->x && colonies[i].y == u->y && colonies[i].nation == u->owner) {
            colIdx = i;
            break;
        }
    }
    if (colIdx < 0) return;

    const int bestSlot = TradeRouteSystem::findBestHoldToUnloadAtColony(gameState(), *getGameData(), active);
    if (bestSlot < 0 || bestSlot >= 6) return;

    auto* col = gameState().getColony(colIdx);
    if (!col) return;

    const uint8_t cargoIdx = u->getCargoItem(bestSlot);
    const uint8_t qty = u->cargoHold[bestSlot];
    const int cap = Colony::getWarehouseCapacity(*col);

    if (cargoIdx != 0 && col->stock[cargoIdx] + qty > cap && col->buildings.customHouse == 0 && getDialogManager()) {
        auto dlg = getDialogManager()->createDialog("WAREHOUSEFULL");
        if (dlg) {
            const std::string cName = (cargoIdx < getGameData()->getCargos().size())
                ? getGameData()->getCargos()[cargoIdx].name : "";
            dlg->setPortraitAsset(getAdvisorAsset(AdvisorType::Colony));
            dlg->setPlaceholder("%STRING0", std::string(col->name));
            dlg->setPlaceholder("%NUMBER0", std::to_string(col->stock[cargoIdx]));
            dlg->setPlaceholder("%STRING1", cName);
            dlg->setPlaceholder("%NUMBER1", std::to_string(cap));
            dlg->setPlaceholder("%NUMBER2", std::to_string(qty));
            dlg->setOptionActivatedCallback([this, colIdx, active, bestSlot](Dialog&, int optIdx) {
                if (optIdx == 1 && getGameData()) {
                    if (auto* targetCol = gameState().getColony(colIdx)) {
                        Colony::unloadCargoFromCarrier(*targetCol, gameState(), active, bestSlot, getGameData().get());
                        _mapViewport.markMapDirty();
                    }
                }
            });
            setActiveDialog(std::move(dlg));
            _mapViewport.markMapDirty();
            return;
        }
    }

    Colony::unloadCargoFromCarrier(*col, gameState(), active, bestSlot, getGameData().get());
    _mapViewport.markMapDirty();
}

void GameScreen::openSureDisbandDialog() {
    openDialogByName(kSureDisbandDialog);
    if (_activeDialog && getGameData()) {
        const auto* unit = gameState().getUnit(gameState().getActiveUnitIndex());
        std::string unitName;
        if (unit) {
            if (const auto* uInfo = getGameData()->getUnitByIndex(unit->type)) {
                unitName = uInfo->name;
            }
        }
        _activeDialog->setPlaceholder("%STRING0", unitName);
    }
}

bool GameScreen::isPersistentOptionsDialog(const Dialog& dialog) const {
    const std::string& dialogName = dialog.getName();
    if (dialogName == kGameOptionsDialog ||
        dialogName == kColonyOptionsDialog ||
        dialogName == kSoundOptionsDialog) {
        return true;
    }
    return getOptionRegistry() && getOptionRegistry()->hasRegisteredOptions(dialog);
}

void GameScreen::openDialogByName(const std::string& dialogName) {
    if (!getDialogManager()) {
        return;
    }

    setActiveDialog(getDialogManager()->createDialog(dialogName));
    if (_activeDialog) {
        loadPersistentDialogState(*_activeDialog);
        if (dialogName == "VICEROY_SEQUENCES") {
            _activeDialog->setOptionActivatedCallback([this](Dialog& dlg, int optIdx) {
                const std::string_view optId = dlg.getOptionId(optIdx);
                closeActiveDialog();
                if (optId == "seq_king_audience") {
                    const auto nation = gameState().getHumanNation();
                    const int curTax = static_cast<int>(gameState().getTaxRate(nation));
                    const int delta = 5;
                    const int newTax = std::min(100, curTax + delta);
                    std::string cargoName;
                    if (getGameData() && !getGameData()->getCargos().empty()) {
                        const size_t idx = getGameData()->getCargos().size() > 1 ? 1 : 0;
                        cargoName = getGameData()->getCargos()[idx].name;
                    }
                    std::unordered_map<std::string, std::string> placeholders = {
                        {"%NUMBER0%", std::to_string(delta) + "%"},
                        {"%NUMBER0%%", std::to_string(delta) + "%"},
                        {"%NUMBER0", std::to_string(delta)},
                        {"%NUMBER1%", std::to_string(newTax) + "%"},
                        {"%NUMBER1%%", std::to_string(newTax) + "%"},
                        {"%NUMBER1", std::to_string(newTax)},
                        {"%STRING3", cargoName},
                    };
                    std::vector<std::string> taxOptions;
                    if (getDialogManager()) {
                        if (const auto* optEntry = getDialogManager()->getEntry("TAXOPTIONS")) {
                            for (const auto& line : optEntry->lines) {
                                std::string optText = line.getFormattedText();
                                size_t pos = 0;
                                while ((pos = optText.find("%STRING3", pos)) != std::string::npos) {
                                    optText.replace(pos, 8, cargoName);
                                    pos += cargoName.length();
                                }
                                if (!optText.empty()) {
                                    taxOptions.push_back(std::move(optText));
                                }
                            }
                        }
                    }
                    pushScreen(std::make_unique<KingAudienceScreen>(
                        KingAudienceType::TaxDemand, "KINGTAX",
                        std::move(placeholders), std::move(taxOptions), nullptr));
                } else if (optId == "seq_opening_cinematic") {
                    pushScreen(std::make_unique<OpeningCinematicScreen>());
                } else if (optId == "seq_declaration") {
                    const int nat = static_cast<int>(gameState().getHumanNation());
                    std::string leaderName = gameState().getPlayer(nat).name;
                    std::string countryName = gameState().getPlayer(nat).country;
                    pushScreen(std::make_unique<DeclarationSignatureScreen>(
                        std::move(leaderName), std::move(countryName)));
                } else if (optId == "seq_closing_celebration") {
                    pushScreen(std::make_unique<ClosingCelebrationScreen>());
                }
            });
        }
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
    } else if (dialogName == kColonyOptionsDialog) {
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
    } else if (dialogName == kSoundOptionsDialog) {
        setCheckedState(dialog, 0, state.isBackgroundMusicEnabled());
        setCheckedState(dialog, 1, state.isEventMusicEnabled());
        setCheckedState(dialog, 2, state.isSoundEffectsEnabled());
    }

    if (auto* registry = getOptionRegistry()) {
        const auto* sm = getScreenManager();
        OptionContext ctx{
            &state,
            getClientConfig(),
            [this]() {
                if (auto* mgr = getScreenManager()) {
                    mgr->applyDisplayConfig();
                }
            },
            sm ? sm->getDisplayMetrics().windowWidth : 0,
            sm ? sm->getDisplayMetrics().windowHeight : 0,
            [this]() {
                if (auto* audio = getSoundManager(); audio && getClientConfig()) {
                    audio->syncFromClientConfig(*getClientConfig());
                }
            },
            getAssetsPath(),
            getEffectiveVsvSavesPath(),
            {}
        };
        registry->loadDialogStates(dialog, ctx);
    }
}

void GameScreen::savePersistentDialogState(Dialog& dialog) {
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
        if (auto* assetManager = getAssetManager()) {
            assetManager->updateWaterColorCycle(0.0f, state.isWaterColorCyclingEnabled());
        }
    } else if (dialogName == kColonyOptionsDialog) {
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
    } else if (dialogName == kSoundOptionsDialog) {
        state.setBackgroundMusicEnabled(checked(0));
        state.setEventMusicEnabled(checked(1));
        state.setSoundEffectsEnabled(checked(2));
        if (auto* sm = getSoundManager()) {
            sm->syncFromGameState(state);
        }
    }

    if (auto* registry = getOptionRegistry()) {
        const auto* sm = getScreenManager();
        OptionContext ctx{
            &state,
            getClientConfig(),
            [this]() {
                if (auto* mgr = getScreenManager()) {
                    mgr->applyDisplayConfig();
                }
            },
            sm ? sm->getDisplayMetrics().windowWidth : 0,
            sm ? sm->getDisplayMetrics().windowHeight : 0,
            [this]() {
                if (auto* audio = getSoundManager(); audio && getClientConfig()) {
                    audio->syncFromClientConfig(*getClientConfig());
                }
            },
            getAssetsPath(),
            getEffectiveVsvSavesPath(),
            [this](const std::string& path) {
                if (auto* mgr = getScreenManager()) {
                    mgr->setVsvSavesPath(path);
                }
                setVsvSavesPath(path);
            }
        };
        bool globalConfigChanged = false;
        registry->saveDialogStates(dialog, ctx, &globalConfigChanged);
        registry->refreshDialogEnabledStates(dialog, ctx);
        if (globalConfigChanged && getClientConfig()) {
            getClientConfig()->save();
        }
    }
}

void GameScreen::setActiveDialog(std::unique_ptr<Dialog> dlg) {
    _activeDialog = std::move(dlg);
    ++_activeDialogToken;
}

void GameScreen::advanceFocusAfterVillageAction() {
    if (_processingAutoMoves) {
        processNextAutoMoveUnit();
    } else if (!_aiPlayback.active) {
        const int active = gameState().getActiveUnitIndex();
        const auto* u = (active >= 0) ? gameState().getUnit(active) : nullptr;
        if (!u || !getGameData() ||
            !MovementSystem::hasMovesRemaining(*getGameData(), *u, gameState())) {
            focusNextMovableUnit();
        }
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
            if (auto* assetManager = getAssetManager()) {
                assetManager->updateWaterColorCycle(0.0f, _gameState->isWaterColorCyclingEnabled());
            }
            _sidePanel.bindGameState(*_gameState);
            _sidePanel.clearTextureCaches();
            _sidePanel.getMiniMap().cancelDrag();
            const int loadedActive = _gameState->getActiveUnitIndex();
            const auto* loadedUnit = (loadedActive >= 0) ? _gameState->getUnit(loadedActive) : nullptr;
            if (!loadedUnit || loadedUnit->type == 0xFF || loadedUnit->isInEuropeOrTransit()) {
                UnitActionSystem::focusNextMovableUnit(*_gameState);
            }
            if (_aiTurnManager && _gameState && getGameData()) {
                _aiTurnManager->initializeDefaults(*_gameState, *getGameData());
            }
            if (auto* sm = getSoundManager()) {
                sm->syncFromGameState(*_gameState);
            }
            _turnAlerts.clear();
            _currentTurnAlert.reset();
            _queuedWoodcuts.clear();
            _processingTurnAlerts = false;
            _processingAutoMoves = false;
            cancelAITurnPhase();
            cancelUnitMoveAnimation();
            _canAutoEndTurn = false;
            syncEndOfTurnState();
            updateMenuItemState();
        }

        _whichFreedomCandidates.clear();
        _activeDialogOnDismiss = nullptr;
        _activeDialog.reset();
        ++_activeDialogToken;
    }
    _pendingLoadedGameState.reset();
}

void GameScreen::registerDialogCallbacks() {
    if (!getDialogManager()) {
        return;
    }

    constexpr std::array<DialogCallbackBinding, 23> dialogCallbackBindings{{
        {kGameOptionsDialog, &GameScreen::onGameOptionsDialogActivated},
        {kColonyOptionsDialog, &GameScreen::onColonyReportOptionsDialogActivated},
        {kSoundOptionsDialog, &GameScreen::onSoundOptionsDialogActivated},
        {kPickMusicDialog, &GameScreen::onPickMusicDialogActivated},
        {kPickIndependenceDialog, &GameScreen::onPickIndependenceDialogActivated},
        {kPickMilitaryDialog, &GameScreen::onPickMilitaryDialogActivated},
        {kPickIndianDialog, &GameScreen::onPickIndianDialogActivated},
        {kSaveGameDialog, &GameScreen::onSaveGameDialogActivated},
        {kLoadGameDialog, &GameScreen::onLoadGameDialogActivated},
        {kNewVsvSaveDialog, &GameScreen::onNewVsvSaveDialogActivated},
        {kOverwriteSaveDialog, &GameScreen::onOverwriteSaveDialogActivated},
        {kDeleteSaveDialog, &GameScreen::onDeleteSaveDialogActivated},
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

    constexpr std::array<const char*, 23> dialogNames{{
        kGameOptionsDialog,
        kColonyOptionsDialog,
        kSoundOptionsDialog,
        kPickMusicDialog,
        kPickIndependenceDialog,
        kPickMilitaryDialog,
        kPickIndianDialog,
        kSaveGameDialog,
        kLoadGameDialog,
        kNewVsvSaveDialog,
        kOverwriteSaveDialog,
        kDeleteSaveDialog,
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
    savePersistentDialogState(dialog);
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
        if (auto* sm = getSoundManager()) {
            sm->playManualTrack(Colonize::kGeneralMusicTracks[optionIndex]);
        }
    }
}

void GameScreen::onPickIndependenceDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);

    if (optionIndex < 0) {
        closeActiveDialog();
        return;
    }

    if (optionIndex >= 0 && optionIndex < static_cast<int>(Colonize::kIndependenceMusicTracks.size())) {
        if (auto* sm = getSoundManager()) {
            sm->playManualTrack(Colonize::kIndependenceMusicTracks[optionIndex]);
        }
    }
}

void GameScreen::onPickMilitaryDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);

    if (optionIndex < 0) {
        closeActiveDialog();
        return;
    }

    if (optionIndex >= 0 && optionIndex < static_cast<int>(Colonize::kMilitaryMusicTracks.size())) {
        if (auto* sm = getSoundManager()) {
            sm->playManualTrack(Colonize::kMilitaryMusicTracks[optionIndex]);
        }
    }
}

void GameScreen::onPickIndianDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);

    if (optionIndex < 0) {
        closeActiveDialog();
        return;
    }

    if (optionIndex >= 0 && optionIndex < static_cast<int>(Colonize::kIndianMusicTracks.size())) {
        if (auto* sm = getSoundManager()) {
            sm->playManualTrack(Colonize::kIndianMusicTracks[optionIndex]);
        }
    }
}

void GameScreen::onSaveGameDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);

    if (optionIndex < 0 || optionIndex >= static_cast<int>(_saveSlots.size())) {
        closeActiveDialog();
        return;
    }

    const auto& slot = _saveSlots[optionIndex];
    if (slot.isCreateNewVsv()) {
        if (getDialogManager()) {
            _activeDialogOnDismiss = [this]() {
                openSaveGameDialog();
            };
            _pendingDialog = createNewVsvSaveDialog(
                *getDialogManager(), buildDefaultVsvSaveStem(gameState()));
        } else {
            closeActiveDialog();
        }
        return;
    }
    if (gameState().requiresNativeSaveFormat() && !slot.isVsv()) {
        return;
    }
    auto saveResult = saveGameToFile(gameState(), slot.filePath, getGameData().get(), getLabelManager());

    if (getDialogManager()) {
        const std::string filename = saveResult.filename.empty() ? slot.filename : saveResult.filename;
        _pendingDialog = createSaveConfirmationDialog(
            *getDialogManager(),
            saveResult.status,
            filename,
            saveResult.description
        );
    } else {
        closeActiveDialog();
    }
}

void GameScreen::onNewVsvSaveDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
    _activeDialogOnDismiss = nullptr;

    const std::string_view optionId = dialog.getOptionId(optionIndex);
    if (optionId == "cancel_save" || optionIndex < 0) {
        if (getDialogManager()) {
            const bool requiresVsv = gameState().requiresNativeSaveFormat();
            _saveSlots = enumerateAllSaveSlots(
                getAssetsPath(), getGameData().get(), getLabelManager(),
                /*includeNewVsvAction=*/true, getEffectiveVsvSavesPath());
            _pendingDialog = createSaveGameDialog(*getDialogManager(), _saveSlots, requiresVsv);
            if (!_pendingDialog) {
                closeActiveDialog();
            }
        } else {
            closeActiveDialog();
        }
        return;
    }

    std::string stem = sanitizeVsvSaveStem(dialog.getOptionInputTextById("save_name"));
    if (stem.empty()) {
        stem = buildDefaultVsvSaveStem(gameState());
    }
    const std::string savesDir = getEffectiveVsvSavesPath();
    if (auto existingPath = findExistingVsvSavePath(savesDir, stem);
        existingPath.has_value() && getDialogManager()) {
        _pendingOverwriteSavePath = *existingPath;
        _pendingOverwriteSaveStem = stem;
        _activeDialogOnDismiss = [this, stem]() {
            _pendingOverwriteSavePath.clear();
            _pendingOverwriteSaveStem.clear();
            if (getDialogManager()) {
                _activeDialogOnDismiss = [this]() {
                    openSaveGameDialog();
                };
                setActiveDialog(createNewVsvSaveDialog(*getDialogManager(), stem));
            }
        };
        _pendingDialog = createOverwriteSaveDialog(
            *getDialogManager(),
            std::filesystem::path(*existingPath).filename().string());
        if (!_pendingDialog) {
            _pendingOverwriteSavePath.clear();
            _pendingOverwriteSaveStem.clear();
            _activeDialogOnDismiss = nullptr;
            closeActiveDialog();
        }
        return;
    }

    const std::filesystem::path savePath =
        std::filesystem::path(savesDir) / (stem + ".VSV");
    auto saveResult = saveGameToFile(
        gameState(), savePath.string(), getGameData().get(), getLabelManager());

    if (getDialogManager()) {
        _pendingDialog = createSaveConfirmationDialog(
            *getDialogManager(),
            saveResult.status,
            saveResult.filename,
            saveResult.description
        );
    } else {
        closeActiveDialog();
    }
}

void GameScreen::onOverwriteSaveDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
    _activeDialogOnDismiss = nullptr;

    const std::string targetPath = std::move(_pendingOverwriteSavePath);
    const std::string stem = std::move(_pendingOverwriteSaveStem);
    _pendingOverwriteSavePath.clear();
    _pendingOverwriteSaveStem.clear();

    if (dialog.getOptionId(optionIndex) == "confirm_overwrite" && !targetPath.empty()) {
        auto saveResult = saveGameToFile(
            gameState(), targetPath, getGameData().get(), getLabelManager());
        if (getDialogManager()) {
            _pendingDialog = createSaveConfirmationDialog(
                *getDialogManager(),
                saveResult.status,
                saveResult.filename,
                saveResult.description
            );
        } else {
            closeActiveDialog();
        }
        return;
    }

    if (getDialogManager()) {
        _activeDialogOnDismiss = [this]() {
            openSaveGameDialog();
        };
        _pendingDialog = createNewVsvSaveDialog(*getDialogManager(), stem);
        if (!_pendingDialog) {
            _activeDialogOnDismiss = nullptr;
            closeActiveDialog();
        }
    } else {
        closeActiveDialog();
    }
}

void GameScreen::onDeleteSaveDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
    _activeDialogOnDismiss = nullptr;

    if (dialog.getOptionId(optionIndex) == "confirm_delete") {
        deleteVsvSaveFile(_pendingDeleteSlot.filePath);
    }
    _pendingDeleteSlot = SaveSlotInfo{};

    if (!getDialogManager()) {
        closeActiveDialog();
        return;
    }

    if (_deleteReturnToSaveDialog) {
        const bool requiresVsv = gameState().requiresNativeSaveFormat();
        _saveSlots = enumerateAllSaveSlots(
            getAssetsPath(), getGameData().get(), getLabelManager(),
            /*includeNewVsvAction=*/true, getEffectiveVsvSavesPath());
        _pendingDialog = createSaveGameDialog(*getDialogManager(), _saveSlots, requiresVsv);
    } else {
        _saveSlots = enumerateSaveSlots(
            getAssetsPath(), getGameData().get(), getLabelManager(),
            getEffectiveVsvSavesPath());
        _pendingDialog = createLoadGameDialog(*getDialogManager(), _saveSlots);
    }
    if (!_pendingDialog) {
        closeActiveDialog();
    }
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
    closeActiveDialog();

    if (optionIndex == 1) { // "Yes! Give me liberty or give me death!"
        auto& state = gameState();
        const auto humanNation = state.getHumanNation();
        const int nationIdx = static_cast<int>(humanNation);
        std::string leaderName = state.getPlayer(nationIdx).name;
        std::string countryName = state.getPlayer(nationIdx).country;
        if (leaderName.empty()) {
            leaderName = "Washington";
        }
        if (countryName.empty()) {
            countryName = "United States of America";
        }

        pushScreen(std::make_unique<DeclarationSignatureScreen>(
            leaderName, countryName,
            [this, leaderName]() {
                executeDeclarationOfIndependence(leaderName);
            }
        ));
    }
}

void GameScreen::executeDeclarationOfIndependence(const std::string& leaderName) {
    auto& state = gameState();
    state.setRevolution(true);
    state.setIndependenceSigned(true);

    const auto humanNation = state.getHumanNation();
    const uint8_t nationIdx = static_cast<uint8_t>(humanNation);
    if (state.getHeader().kingRefNation < 0) {
        int pickedRef = -1;
        for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
            if (n != static_cast<int>(nationIdx) &&
                state.getPlayerControl(n) == Colonize::PlayerControl::Withdrawn) {
                pickedRef = n;
                break;
            }
        }
        if (pickedRef < 0) {
            for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
                if (n != static_cast<int>(nationIdx)) {
                    pickedRef = n;
                    break;
                }
            }
        }
        if (pickedRef >= 0) {
            state.getHeader().kingRefNation = static_cast<int16_t>(pickedRef);
        }
    }

    // 1. Continental Army muster from Veteran Soldiers & Dragoons across colonies
    for (const auto& col : state.getColonies()) {
        if (col.nation != nationIdx) continue;
        int solPct = Colony::getSonsOfLibertyPercent(col, state);
        if (solPct < 50) continue;

        std::vector<int> vetIndices;
        for (size_t uIdx = 0; uIdx < state.getUnits().size(); ++uIdx) {
            auto& u = state.getUnits()[uIdx];
            if (u.type == 0xFF || u.isInEuropeOrTransit() || u.owner != nationIdx) continue;
            if (u.x == col.x && u.y == col.y) {
                const auto uType = static_cast<Colonize::UnitType>(u.type);
                if (uType == Colonize::UnitType::Dragoon || uType == Colonize::UnitType::Soldier ||
                    u.profession == static_cast<uint8_t>(Colonize::Profession::VeteranDragoon) ||
                    u.profession == static_cast<uint8_t>(Colonize::Profession::VeteranSoldier)) {
                    vetIndices.push_back(static_cast<int>(uIdx));
                }
            }
        }

        if (vetIndices.empty()) continue;

        int numToPromote = std::max(1, static_cast<int>((vetIndices.size() * solPct + 50) / 100));
        numToPromote = std::min(numToPromote, static_cast<int>(vetIndices.size()));

        std::string lastPromotedType = "Soldiers";
        for (int i = 0; i < numToPromote; ++i) {
            auto& u = state.getUnits()[vetIndices[i]];
            const auto uType = static_cast<Colonize::UnitType>(u.type);
            if (uType == Colonize::UnitType::Dragoon || u.profession == static_cast<uint8_t>(Colonize::Profession::VeteranDragoon)) {
                u.type = static_cast<uint8_t>(Colonize::UnitType::ContinentalCavalry);
                lastPromotedType = "Dragoons";
            } else {
                u.type = static_cast<uint8_t>(Colonize::UnitType::ContinentalArmy);
                lastPromotedType = "Soldiers";
            }
        }

        TurnAlert alert;
        alert.kind = TurnAlertKind::RevolutionMobilize;
        alert.dialogName = (numToPromote == 1) ? "MOBILIZE" : "MOBILIZE2";
        alert.placeholderString0 = col.name;
        alert.placeholderString1 = lastPromotedType;
        alert.placeholderNumber0 = static_cast<uint32_t>(numToPromote);
        alert.tileX = col.x;
        alert.tileY = col.y;
        _turnAlerts.push_back(alert);
    }

    // 2. Seize player ships / units stranded in European ports or sailing to/from Europe
    std::vector<int> seizedIndices;
    for (size_t uIdx = 0; uIdx < state.getUnits().size(); ++uIdx) {
        auto& u = state.getUnits()[uIdx];
        if (u.owner != nationIdx) continue;
        if (u.getEuropeTransitState() != Colonize::EuropeTransitState::None) {
            seizedIndices.push_back(static_cast<int>(uIdx));
            const bool isNaval = getGameData() ? MovementSystem::isNavalUnit(*getGameData(), u.type) : false;
            std::string unitTypeName = "Ship";
            if (getGameData()) {
                if (const auto* ut = getGameData()->getUnitByIndex(u.type)) {
                    unitTypeName = ut->name;
                }
            }

            TurnAlert alert;
            alert.kind = TurnAlertKind::RevolutionSeizure;
            alert.dialogName = isNaval ? "SEIZURESEA" : "SEIZURELAND";
            alert.placeholderString0 = unitTypeName;
            _turnAlerts.push_back(alert);
        }
    }
    // Remove seized units in reverse index order
    for (auto it = seizedIndices.rbegin(); it != seizedIndices.rend(); ++it) {
        state.removeUnit(*it);
    }

    // 3. Ambush tactics hint dialog
    TurnAlert ambushAlert;
    ambushAlert.kind = TurnAlertKind::RevolutionAmbushHint;
    ambushAlert.dialogName = "AMBUSHHINT";
    _turnAlerts.push_back(ambushAlert);

    // 4. Show @INDEPENDENCE proclamation dialog
    auto startIndependenceAlerts = [this]() {
        _processingTurnAlerts = true;
        processNextTurnAlert();
    };
    if (getDialogManager()) {
        auto dlg = getDialogManager()->createDialog("INDEPENDENCE");
        if (dlg) {
            dlg->setPlaceholder("%STRING0", leaderName);
            _activeDialogOnDismiss = startIndependenceAlerts;
            dlg->setOptionActivatedCallback([this, startIndependenceAlerts](Dialog&, int) {
                closeActiveDialog();
                startIndependenceAlerts();
            });
            setActiveDialog(std::move(dlg));
            _mapViewport.markMapDirty();
        } else {
            startIndependenceAlerts();
        }
    } else {
        startIndependenceAlerts();
    }
}

void GameScreen::onRetireDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
    closeActiveDialog();
    if (optionIndex == 0) {
        presentEndgameScoreAndExit(false, false);
    }
}

void GameScreen::onExitToDosDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
    closeActiveDialog();
    if (optionIndex == 0) {
        _shouldExitApp = true;
    }
}

void GameScreen::onFindColonyDialogActivated(Dialog& dialog, int optionIndex) {
    logDialogActivation(dialog.getName().c_str(), optionIndex);
    std::string query = dialog.getInputText();
    const auto trim = [](std::string s) {
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
        return s;
    };
    query = trim(query);
    closeActiveDialog();
    if (query.empty()) {
        return;
    }

    auto toLower = [](std::string s) {
        for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return s;
    };
    const std::string qLower = toLower(query);
    const int humanNation = gameState().getHumanPlayerIndex();
    int foundIdx = -1;
    int bestRank = 99;
    const auto& cols = gameState().getColonies();
    for (size_t i = 0; i < cols.size(); ++i) {
        const auto& col = cols[i];
        const bool visible = (static_cast<int>(col.nation) == humanNation) ||
                             (humanNation >= 0 && FogOfWarSystem::isTileVisible(gameState(), humanNation, col.x, col.y));
        if (!visible) continue;
        const std::string cLower = toLower(col.name);
        int rank = 99;
        if (cLower == qLower) rank = 0;
        else if (cLower.rfind(qLower, 0) == 0) rank = 1;
        else if (cLower.find(qLower) != std::string::npos) rank = 2;
        if (rank < bestRank) {
            bestRank = rank;
            foundIdx = static_cast<int>(i);
        }
    }

    if (foundIdx >= 0) {
        const auto& col = cols[foundIdx];
        gameState().getHeader().viewMode = 1;
        gameState().setActiveUnitIndex(-1);
        _mapViewport.setSelectedTile(col.x, col.y);
        _mapViewport.centerOnSelectedTile();
        _mapViewport.markMapDirty();
    } else if (getDialogManager()) {
        auto noDlg = getDialogManager()->createDialog("NOCITY");
        if (noDlg) {
            noDlg->setPlaceholder("%STRING0", query);
            noDlg->setOptionActivatedCallback([this](Dialog&, int) {
                closeActiveDialog();
            });
            setActiveDialog(std::move(noDlg));
            _mapViewport.markMapDirty();
        }
    }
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

    if (rumor.type == RumorOutcomeType::ColonySurvivors) {
        if (!rumor.nationName.empty()) {
            dialog->setPlaceholder("%STRING0", rumor.nationName);
            dialog->setPlaceholder("%STRING1", rumor.nationName);
        }
    } else if (!rumor.tribeName.empty()) {
        dialog->setPlaceholder("%STRING0", rumor.tribeName);
        dialog->setPlaceholder("%STRING1", rumor.tribeName);
    } else if (!rumor.nationName.empty()) {
        dialog->setPlaceholder("%STRING0", rumor.nationName);
        dialog->setPlaceholder("%STRING1", rumor.nationName);
    }

    if (rumor.soundEffectId > 0 && getSoundManager()) {
        getSoundManager()->playEventMusic(static_cast<Colonize::MusicId>(rumor.soundEffectId));
    }

    auto advanceFocusAfterRumor = [this]() {
        if (_processingAutoMoves) {
            processNextAutoMoveUnit();
        } else if (!_aiPlayback.active) {
            const int active = gameState().getActiveUnitIndex();
            if (active < 0 || !UnitActionSystem::isUnitMovable(gameState(), active)) {
                focusNextMovableUnit();
            }
        }
    };

    if (rumor.type == RumorOutcomeType::FountainOfYouth) {
        if (!gameState().getHeader().events.theFountainOfYouth) {
            gameState().getHeader().events.theFountainOfYouth = 1;
            _preserveActiveFocusOnResume = true;
            pushScreen(std::make_unique<WoodcutScreen>(WoodcutEvent::FountainOfYouth));
        }
        _pendingDialog = createFountainRecruitDialog(
            static_cast<Colonize::Nation>(rumor.nation),
            rumor.immigrantsRecruited,
            advanceFocusAfterRumor);
    }

    if (rumor.type == RumorOutcomeType::BurialMounds) {
        dialog->setOptionActivatedCallback([this, rumor, advanceFocusAfterRumor](Dialog&, int optionIndex) {
            if (optionIndex == 0 && getGameData()) {
                // "Let us search for treasure!"
                ExplorationSystem::escalateIndianAlarm(gameState(), rumor.nation, 30, rumor.tileX, rumor.tileY);
                RumorResolution mutatedRumor = rumor;
                ExplorationSystem::applyBurialOutcome(gameState(), *getGameData(), mutatedRumor);
                if (presentBurialDialog(mutatedRumor)) {
                    _activeDialogOnDismiss = advanceFocusAfterRumor;
                } else {
                    closeActiveDialog();
                    advanceFocusAfterRumor();
                }
            } else {
                // "Stay clear of those!"
                closeActiveDialog();
                advanceFocusAfterRumor();
            }
        });
    }

    _activeDialogOnDismiss = advanceFocusAfterRumor;
    setActiveDialog(std::move(dialog));
}

bool GameScreen::presentBurialDialog(const RumorResolution& rumor) {
    if (!getDialogManager() || rumor.secondaryDialogName.empty()) {
        return false;
    }

    auto dialog = getDialogManager()->createDialog(rumor.secondaryDialogName);
    if (!dialog) {
        return false;
    }

    dialog->useSmallFont(false);
    dialog->setPortraitAsset(rumor.advisorAsset);

    const std::string goldStr = std::to_string(rumor.secondaryGoldAmount);
    dialog->setPlaceholder("%NUMBER0$", goldStr);
    dialog->setPlaceholder("%NUMBER0", goldStr);
    dialog->setPlaceholder("%NUMBER1$", goldStr);
    dialog->setPlaceholder("%NUMBER1", goldStr);

    setActiveDialog(std::move(dialog));
    return true;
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
                u->setGotoTarget(0, 0);
                u->setGoToEurope(false);
                u->turnsWorked = 0;
                if (selectedOption < static_cast<int>(dlg.getOptions().size())) {
                    if (dlg.getOptions()[selectedOption].unitIcon.has_value()) {
                        dlg.getOptions()[selectedOption].unitIcon->order = UnitActionSystem::kOrderNone;
                    }
                }
                dlg.keepOpen();
                syncEndOfTurnState();
                updateMenuItemState();
                return;
            }

            // Unit has no active order: activate it and close dialog
            gameState().setActiveUnitIndex(chosenUnit);
            _canAutoEndTurn = true;
            syncEndOfTurnState();
            _mapViewport.setSelectedTile(tileX, tileY);
            updateMenuItemState();
        }
    });

    setActiveDialog(std::move(dialog));
}

std::unique_ptr<Dialog> GameScreen::createFountainRecruitDialog(
    Colonize::Nation nation,
    int remainingCount,
    std::function<void()> onComplete
) {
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

    dialog->setOptionActivatedCallback([this, nation, remainingCount, onComplete](Dialog&, int selectedSlot) {
        if (selectedSlot < 0 || selectedSlot >= 3) {
            selectedSlot = 0;
        }

        // 1. Spawn unit on European harbor dock with Sentry order
        uint8_t chosenProf = gameState().getRecruit(nation, selectedSlot);
        Colonize::UnitData unit{};
        unit.owner = static_cast<uint8_t>(nation);
        UnitActionSystem::configureEuropeDockUnitType(unit, chosenProf);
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
            _pendingDialog = createFountainRecruitDialog(nation, nextRemaining, onComplete);
        } else {
            _pendingDialog.reset();
            closeActiveDialog();
            if (onComplete) {
                onComplete();
            }
        }
    });

    return dialog;
}

void GameScreen::presentNativeFirstContactQueue(
    std::vector<int> tribeIds,
    std::function<void()> onDone
) {
    if (tribeIds.empty()) {
        if (onDone) {
            onDone();
        }
        return;
    }

    const int tribeId = tribeIds.front();
    tribeIds.erase(tribeIds.begin());

    auto finishQueue = [this, remaining = std::move(tribeIds), onDone]() mutable {
        if (!remaining.empty()) {
            presentNativeFirstContactQueue(std::move(remaining), std::move(onDone));
        } else if (onDone) {
            onDone();
        }
    };

    const int humanNation = gameState().getHumanPlayerIndex();
    if (!getDialogManager() || !getGameData() || humanNation < 0 ||
        tribeId < 0 || tribeId >= Colonize::NUM_INDIAN_NATIONS) {
        finishQueue();
        return;
    }

    auto welcomeDlg = getDialogManager()->createDialog("INDIANWELCOME");
    if (!welcomeDlg) {
        finishQueue();
        return;
    }

    auto toLowerCopy = [](std::string s) {
        for (char& ch : s) {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        return s;
    };

    const auto* tribeInfo = getGameData()->getTribeByIndex(tribeId);
    const std::string tribeSing = tribeInfo ? tribeInfo->singularName : "Indian";
    const std::string tribePlural = tribeInfo ? tribeInfo->pluralName : "Indians";

    int villageCount = 0;
    for (const auto& tr : gameState().getTribes()) {
        if (tr.population > 0 &&
            static_cast<int>(NativeSystem::getNormalizedNation(tr.nation)) == tribeId) {
            ++villageCount;
        }
    }
    villageCount = std::max(1, villageCount);

    const auto* rel = gameState().getIndianRelations(tribeId);
    const int civLevelIdx = rel ? static_cast<int>(rel->level) : (tribeInfo ? tribeInfo->techLevel : 1);
    std::string settlementPlural = "villages";
    if (!getGameData()->getCivLevels().empty()) {
        const auto& levels = getGameData()->getCivLevels();
        const int clampedIdx = std::clamp(civLevelIdx, 0, static_cast<int>(levels.size()) - 1);
        if (!levels[clampedIdx].settlementPlural.empty()) {
            settlementPlural = toLowerCopy(levels[clampedIdx].settlementPlural);
        }
    }

    const auto* country = getGameData()->getCountryByIndex(humanNation);
    const std::string nationality = country ? country->nationality : "European";

    welcomeDlg->setPortraitAsset(NativeSystem::getPortraitAssetForTribe(
        gameState(), static_cast<uint8_t>(tribeId), static_cast<uint8_t>(humanNation)));
    welcomeDlg->setPlaceholder("%STRING0", tribeSing);
    welcomeDlg->setPlaceholder("%NUMBER0", std::to_string(villageCount));
    welcomeDlg->setPlaceholder("%STRING1", settlementPlural);

    auto handleChoice = [this, tribeId, humanNation, tribeSing, tribePlural, nationality, finishQueue](int optIdx) mutable {
        auto* mutRel = gameState().getIndianRelations(tribeId);
        if (optIdx == 1) {
            if (mutRel) {
                mutRel->aggr[humanNation].aggr = static_cast<uint8_t>(
                    std::min<int>(255, static_cast<int>(mutRel->aggr[humanNation].aggr) + 100));
            }
            if (auto shunDlg = getDialogManager() ? getDialogManager()->createDialog("INDIANSHUN") : nullptr) {
                shunDlg->setPortraitAsset(NativeSystem::getPortraitAssetForTribe(
                    gameState(), static_cast<uint8_t>(tribeId), static_cast<uint8_t>(humanNation)));
                shunDlg->setPlaceholder("%STRING0", tribePlural);
                _activeDialogOnDismiss = [finishQueue]() mutable {
                    finishQueue();
                };
                setActiveDialog(std::move(shunDlg));
                _mapViewport.markMapDirty();
                return;
            }
            finishQueue();
            return;
        }

        int postAggr = 0;
        if (mutRel) {
            mutRel->aggr[humanNation].aggr = static_cast<uint8_t>(
                std::max<int>(0, static_cast<int>(mutRel->aggr[humanNation].aggr) - 10));
            postAggr = static_cast<int>(mutRel->aggr[humanNation].aggr);
        }
        const std::string portrait = NativeSystem::getPortraitAssetForTribe(
            gameState(), static_cast<uint8_t>(tribeId), static_cast<uint8_t>(humanNation));

        auto showComeOrFinish = [this, portrait, tribeSing, postAggr, finishQueue]() mutable {
            if (postAggr < 25 && getDialogManager()) {
                if (auto comeDlg = getDialogManager()->createDialog("INDIANCOME")) {
                    comeDlg->setPortraitAsset(portrait);
                    comeDlg->setPlaceholder("%STRING0", tribeSing);
                    _activeDialogOnDismiss = [finishQueue]() mutable {
                        finishQueue();
                    };
                    setActiveDialog(std::move(comeDlg));
                    _mapViewport.markMapDirty();
                    return;
                }
            }
            finishQueue();
        };

        if (auto peaceDlg = getDialogManager() ? getDialogManager()->createDialog("INDIANPEACE") : nullptr) {
            peaceDlg->setPortraitAsset(portrait);
            peaceDlg->setPlaceholder("%STRING0", tribePlural);
            peaceDlg->setPlaceholder("%STRING1", nationality);
            _activeDialogOnDismiss = showComeOrFinish;
            setActiveDialog(std::move(peaceDlg));
            _mapViewport.markMapDirty();
            return;
        }
        showComeOrFinish();
    };

    Dialog* welcomePtr = welcomeDlg.get();
    _activeDialogOnDismiss = [handleChoice]() mutable {
        handleChoice(0);
    };
    welcomeDlg->setOptionActivatedCallback([this, welcomePtr, handleChoice](Dialog&, int optIdx) mutable {
        _activeDialogOnDismiss = nullptr;
        if (_activeDialog.get() == welcomePtr) {
            closeActiveDialog();
        }
        handleChoice(optIdx);
    });
    setActiveDialog(std::move(welcomeDlg));
    _mapViewport.markMapDirty();
}

void GameScreen::promptIndianVillageDialog(int unitIndex, int villageIndex) {
    if (!getDialogManager()) return;

    const auto* unit = gameState().getUnit(unitIndex);
    if (!unit) return;

    const auto& tribes = gameState().getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) return;

    if (!gameState().getHeader().events.enteringIndianVillage) {
        gameState().getHeader().events.enteringIndianVillage = 1;
        if (getScreenManager()) {
            _preserveActiveFocusOnResume = true;
            pushScreen(std::make_unique<WoodcutScreen>(
                WoodcutEvent::EnteringIndianVillage, "", "",
                [this, unitIndex, villageIndex]() {
                    promptIndianVillageDialog(unitIndex, villageIndex);
                }));
            return;
        }
    }

    const auto& v = tribes[villageIndex];
    uint8_t indNorm = NativeSystem::getNormalizedNation(v.nation);
    TribalAttitude att = NativeSystem::getAttitude(gameState(), indNorm, unit->owner);

    std::string dlgName = "VILLAGEHAPPY";
    if (att == TribalAttitude::Uneasy) dlgName = "VILLAGEMEDIUM";
    else if (att == TribalAttitude::Restless || att == TribalAttitude::Angry) dlgName = "VILLAGEBAD";
    else if (att == TribalAttitude::War) dlgName = "VILLAGEWAR";

    auto dialog = getDialogManager()->createDialog(dlgName);
    if (!dialog) return;

    // Village entry choice has no advisor portrait
    dialog->setPortraitAsset("");

    auto toLowerCopy = [](std::string s) {
        for (char& ch : s) {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        return s;
    };
    std::string habitation = "village";
    const auto* rel = gameState().getIndianRelations(indNorm);
    const auto* tribeInfo = getGameData() ? getGameData()->getTribeByIndex(indNorm) : nullptr;
    const int civLevelIdx = rel ? static_cast<int>(rel->level) : (tribeInfo ? tribeInfo->techLevel : 1);
    if (getGameData() && !getGameData()->getCivLevels().empty()) {
        const auto& levels = getGameData()->getCivLevels();
        const int clampedIdx = std::clamp(civLevelIdx, 0, static_cast<int>(levels.size()) - 1);
        if (!levels[clampedIdx].settlementName.empty()) {
            habitation = toLowerCopy(levels[clampedIdx].settlementName);
        }
    }

    std::string tribeName = "Indian";
    if (tribeInfo) {
        tribeName = tribeInfo->pluralName;
    }

    dialog->setPlaceholder("%STRING0", habitation);
    dialog->setPlaceholder("%STRING1", tribeName);

    // Populate options from NAMES.TXT @ACTIONS
    auto actions = NativeSystem::getAvailableActions(gameState(), *getGameData(), *unit, villageIndex);
    std::vector<DialogOption> dlgOptions;
    for (const auto& a : actions) {
        DialogOption dOpt;
        dOpt.text = a.label;
        dOpt.enabled = a.enabled;
        dlgOptions.push_back(std::move(dOpt));
    }
    dialog->setOptions(std::move(dlgOptions));

    dialog->setOptionActivatedCallback([this, unitIndex, villageIndex, actions](Dialog&, int optIdx) {
        if (optIdx >= 0 && optIdx < static_cast<int>(actions.size())) {
            handleVillageAction(unitIndex, villageIndex, actions[optIdx].action);
        } else {
            closeActiveDialog();
        }
    });

    _activeDialogOnDismiss = [this, unitIndex]() {
        if (_processingAutoMoves) {
            processNextAutoMoveUnit();
        } else if (!_aiPlayback.active) {
            const auto* u = gameState().getUnit(unitIndex);
            if (!u || !getGameData() ||
                !MovementSystem::hasMovesRemaining(*getGameData(), *u, gameState())) {
                focusNextMovableUnit();
            }
        }
    };
    setActiveDialog(std::move(dialog));
}

void GameScreen::handleVillageAction(int unitIndex, int villageIndex, VillageAction action) {
    const int savedPreEntryMoves = _pendingVillagePreEntryMoves;
    _pendingVillagePreEntryMoves = -1;
    closeActiveDialog();
    switch (action) {
        case VillageAction::AskToSpeakWithChief:
            presentChiefAudienceDialog(unitIndex, villageIndex);
            break;
        case VillageAction::LiveAmongNatives:
            presentLearnSkillDialog(unitIndex, villageIndex);
            break;
        case VillageAction::EstablishMission:
            presentEstablishMissionDialog(unitIndex, villageIndex);
            break;
        case VillageAction::DenounceHeresy:
            presentDenounceHeresyDialog(unitIndex, villageIndex);
            break;
        case VillageAction::TradeWithVillage:
            presentTradeDialog(unitIndex, villageIndex);
            break;
        case VillageAction::DemandTribute:
            presentDemandTributeDialog(unitIndex, villageIndex);
            break;
        case VillageAction::InciteIndians:
            presentInciteIndiansDialog(unitIndex, villageIndex);
            break;
        case VillageAction::AttackVillage:
        case VillageAction::EnterHostileVillage: {
            if (savedPreEntryMoves >= 0) {
                if (auto* au = gameState().getUnit(unitIndex)) {
                    au->moves = static_cast<uint8_t>(savedPreEntryMoves);
                }
            }
            const auto& tribes = gameState().getTribes();
            if (villageIndex >= 0 && villageIndex < static_cast<int>(tribes.size()) && getGameData()) {
                const auto& v = tribes[villageIndex];
                CombatIntent intent = CombatSystem::checkCombatIntent(gameState(), *getGameData(), unitIndex, v.x, v.y);
                if (intent.status == CombatIntentStatus::PeaceTreatyPrompt) {
                    promptPeaceTreatyDialog(unitIndex, v.x, v.y, intent);
                } else if (intent.status == CombatIntentStatus::IndianAttackPrompt) {
                    promptIndianAttackDialog(unitIndex, v.x, v.y, intent);
                } else if (intent.status == CombatIntentStatus::AttackHostileUnit ||
                           intent.status == CombatIntentStatus::AttackHostileColony ||
                           intent.status == CombatIntentStatus::AttackHostileVillage) {
                    executeCombatEncounter(unitIndex, v.x, v.y, intent);
                } else if (intent.status == CombatIntentStatus::CannotAttack) {
                    advanceFocusAfterVillageAction();
                } else {
                    CombatSystem::setWar(gameState(), static_cast<uint8_t>(gameState().getHumanNation()), v.nation, true);
                    intent.status = CombatIntentStatus::AttackHostileVillage;
                    intent.targetNation = v.nation;
                    intent.targetVillageIndex = villageIndex;
                    executeCombatEncounter(unitIndex, v.x, v.y, intent);
                }
            }
            break;
        }
        case VillageAction::CancelAction:
        default: {
            if (_processingAutoMoves) {
                processNextAutoMoveUnit();
            } else if (!_aiPlayback.active) {
                const auto* u = gameState().getUnit(unitIndex);
                if (!u || !getGameData() ||
                    !MovementSystem::hasMovesRemaining(*getGameData(), *u, gameState())) {
                    focusNextMovableUnit();
                }
            }
            break;
        }
    }
}

void GameScreen::presentChiefAudienceDialog(int unitIndex, int villageIndex) {
    auto res = NativeSystem::resolveChiefAudience(gameState(), *getGameData(), unitIndex, villageIndex);
    auto dialog = getDialogManager()->createDialog(res.dialogName);
    if (!dialog) return;

    dialog->setPortraitAsset(res.advisorAsset); // Native leader portrait "IND%dA%d.SS"
    const auto& tribes = gameState().getTribes();
    if (villageIndex >= 0 && villageIndex < static_cast<int>(tribes.size())) {
        const auto& v = tribes[villageIndex];
        uint8_t indNorm = NativeSystem::getNormalizedNation(v.nation);
        std::string tribeName = "Indian";
        if (getGameData() && indNorm < getGameData()->getTribes().size()) {
            tribeName = getGameData()->getTribes()[indNorm].pluralName;
        }
        std::string playerNation = "Dutch";
        const auto* unit = gameState().getUnit(unitIndex);
        if (unit && getGameData() && unit->owner < getGameData()->getCountries().size()) {
            playerNation = getGameData()->getCountries()[unit->owner].nationality;
        }

        if (res.outcome == ChiefAudienceOutcome::Howdy) {
            dialog->setPlaceholder("%STRING0", res.skillName);
            static const char* kCargoNames[] = {
                "Food", "Sugar", "Tobacco", "Cotton", "Furs", "Lumber", "Ore", "Silver",
                "Horses", "Rum", "Cigars", "Cloth", "Coats", "Trade Goods", "Tools", "Muskets"
            };
            auto getCargoStr = [&](int c) {
                if (getGameData() && c >= 0 && c < static_cast<int>(getGameData()->getCargos().size())) {
                    return getGameData()->getCargos()[c].name;
                }
                return (c >= 0 && c < 16) ? std::string(kCargoNames[c]) : std::string("Goods");
            };
            dialog->setPlaceholder("%STRING1", getCargoStr(res.demandedCargos[0]));
            dialog->setPlaceholder("%STRING2", getCargoStr(res.demandedCargos[1]));
            dialog->setPlaceholder("%STRING3", getCargoStr(res.demandedCargos[2]));
        } else if (res.outcome == ChiefAudienceOutcome::Gift) {
            dialog->setPlaceholder("%STRING0", tribeName);
            dialog->setPlaceholder("%STRING1", playerNation);
            dialog->setPlaceholder("%NUMBER0$", std::to_string(res.goldGift));
            dialog->setPlaceholder("%NUMBER0", std::to_string(res.goldGift));
        } else if (res.outcome == ChiefAudienceOutcome::Guides) {
            dialog->setPlaceholder("%STRING0", tribeName);
            dialog->setPlaceholder("%STRING1", "village");
        } else if (res.outcome == ChiefAudienceOutcome::Tales) {
            dialog->setPlaceholder("%STRING0", tribeName);
            _mapViewport.centerOnTile(v.x, v.y);
            _mapViewport.markMapDirty();
        } else if (res.outcome == ChiefAudienceOutcome::Bored) {
            dialog->setPlaceholder("%STRING0", tribeName);
            dialog->setPlaceholder("%STRING1", playerNation);
        } else if (res.outcome == ChiefAudienceOutcome::Kill) {
            dialog->setPlaceholder("%STRING0", tribeName);
        }
    }

    auto advanceAfterVillage = [this]() { advanceFocusAfterVillageAction(); };
    auto continueAfterChief = [this, res, advanceAfterVillage]() {
        if (res.scoutPromoted) {
            auto wellSeasonedDlg = getDialogManager()->createDialog("WELLSEASONED");
            if (wellSeasonedDlg) {
                _activeDialogOnDismiss = advanceAfterVillage;
                wellSeasonedDlg->setOptionActivatedCallback([this, advanceAfterVillage](Dialog&, int) {
                    closeActiveDialog();
                    advanceAfterVillage();
                });
                setActiveDialog(std::move(wellSeasonedDlg));
                return;
            }
        }
        advanceAfterVillage();
    };
    _activeDialogOnDismiss = continueAfterChief;
    dialog->setOptionActivatedCallback([this, continueAfterChief](Dialog&, int) {
        closeActiveDialog();
        continueAfterChief();
    });

    setActiveDialog(std::move(dialog));
}

void GameScreen::presentLearnSkillDialog(int unitIndex, int villageIndex) {
    const auto* unit = gameState().getUnit(unitIndex);
    if (!unit) return;

    auto res = NativeSystem::checkSkillLearning(gameState(), *getGameData(), *unit, villageIndex);
    auto dialog = getDialogManager()->createDialog(res.dialogName);
    if (!dialog) return;

    dialog->setPortraitAsset(res.advisorAsset); // Native leader portrait "IND%dA%d.SS"
    std::string tribeName = "Indian";
    const auto& tribes = gameState().getTribes();
    if (villageIndex >= 0 && villageIndex < static_cast<int>(tribes.size())) {
        const auto& v = tribes[villageIndex];
        uint8_t indNorm = NativeSystem::getNormalizedNation(v.nation);
        if (getGameData() && indNorm < getGameData()->getTribes().size()) {
            tribeName = getGameData()->getTribes()[indNorm].pluralName;
        }
        dialog->setPlaceholder("%STRING0", tribeName);
        dialog->setPlaceholder("%STRING1", res.skillName);
    }

    auto advanceAfterVillage = [this]() { advanceFocusAfterVillageAction(); };
    _activeDialogOnDismiss = advanceAfterVillage;

    if (res.status == SkillLearningStatus::CanLearn) {
        dialog->setOptionActivatedCallback([this, unitIndex, villageIndex, res, tribeName, advanceAfterVillage](Dialog&, int optIdx) {
            if (optIdx == 0) {
                // "Then I shall become a master %STRING1."
                NativeSystem::executeLearnSkill(gameState(), *getGameData(), unitIndex, villageIndex);
                closeActiveDialog();
                auto doneDlg = getDialogManager()->createDialog("LEARNDONE");
                if (doneDlg) {
                    doneDlg->setPortraitAsset(res.advisorAsset);
                    doneDlg->setPlaceholder("%STRING0", tribeName);
                    doneDlg->setPlaceholder("%STRING1", res.skillName);
                    _activeDialogOnDismiss = advanceAfterVillage;
                    doneDlg->setOptionActivatedCallback([this, advanceAfterVillage](Dialog&, int) {
                        closeActiveDialog();
                        advanceAfterVillage();
                    });
                    setActiveDialog(std::move(doneDlg));
                } else {
                    advanceAfterVillage();
                }
            } else {
                // "Not right now, thanks."
                closeActiveDialog();
                advanceAfterVillage();
            }
        });
    } else {
        dialog->setOptionActivatedCallback([this, advanceAfterVillage](Dialog&, int) {
            closeActiveDialog();
            advanceAfterVillage();
        });
    }

    setActiveDialog(std::move(dialog));
}

void GameScreen::presentEstablishMissionDialog(int unitIndex, int villageIndex) {
    auto res = NativeSystem::establishMission(gameState(), *getGameData(), unitIndex, villageIndex);
    auto dialog = getDialogManager()->createDialog(res.dialogName);
    if (!dialog) return;

    dialog->setPortraitAsset(getAdvisorAsset(AdvisorType::Religious)); // Religious Advisor portrait
    const auto& tribes = gameState().getTribes();
    if (villageIndex >= 0 && villageIndex < static_cast<int>(tribes.size())) {
        const auto& v = tribes[villageIndex];
        uint8_t indNorm = NativeSystem::getNormalizedNation(v.nation);
        std::string tribeName = "Indian";
        if (getGameData() && indNorm < getGameData()->getTribes().size()) {
            tribeName = getGameData()->getTribes()[indNorm].pluralName;
        }
        std::string natName;
        const int missionNation = v.mission & 0x0F;
        if (getGameData() && v.mission >= 0 && missionNation < static_cast<int>(getGameData()->getCountries().size())) {
            natName = getGameData()->getCountries()[missionNation].nationality;
        }
        std::string orderModifier;
        if ((v.mission & 0x10) != 0 && getGameData()) {
            const auto& profs = getGameData()->getProfessions();
            const size_t missProfIdx = static_cast<size_t>(Colonize::Profession::JesuitMissionary);
            if (missProfIdx < profs.size()) {
                const std::string& expertTitle = profs[missProfIdx].expertTitle;
                const size_t spacePos = expertTitle.find(' ');
                orderModifier = (spacePos != std::string::npos) ? expertTitle.substr(0, spacePos) : expertTitle;
            }
        }

        dialog->setPlaceholder("%STRING0", natName);
        dialog->setPlaceholder("%STRING1", orderModifier);
        dialog->setPlaceholder("%STRING2", tribeName);
        dialog->setPlaceholder("%NUMBER0", std::to_string(gameState().getYear()));
        dialog->setPlaceholder("%STRING3", tribeName);
    }

    auto advanceAfterVillage = [this]() { advanceFocusAfterVillageAction(); };
    _activeDialogOnDismiss = advanceAfterVillage;
    dialog->setOptionActivatedCallback([this, advanceAfterVillage](Dialog&, int) {
        closeActiveDialog();
        advanceAfterVillage();
    });

    setActiveDialog(std::move(dialog));
}

void GameScreen::presentDenounceHeresyDialog(int unitIndex, int villageIndex) {
    std::string attackerNat;
    std::string rivalNat;
    std::string tribeName = "Indian";
    if (getGameData()) {
        if (const auto* unit = gameState().getUnit(unitIndex)) {
            if (unit->owner < getGameData()->getCountries().size()) {
                attackerNat = getGameData()->getCountries()[unit->owner].nationality;
            }
        }
        const auto& tribes = gameState().getTribes();
        if (villageIndex >= 0 && villageIndex < static_cast<int>(tribes.size())) {
            const auto& v = tribes[villageIndex];
            const uint8_t indNorm = NativeSystem::getNormalizedNation(v.nation);
            if (indNorm < getGameData()->getTribes().size()) {
                tribeName = getGameData()->getTribes()[indNorm].pluralName;
            }
            if (v.mission >= 0) {
                const size_t rivalNation = static_cast<size_t>(v.mission & 0x0F);
                if (rivalNation < getGameData()->getCountries().size()) {
                    rivalNat = getGameData()->getCountries()[rivalNation].nationality;
                }
            }
        }
    }

    auto res = NativeSystem::resolveHeresyTrial(gameState(), *getGameData(), unitIndex, villageIndex);
    auto dialog = getDialogManager()->createDialog(res.dialogName);
    if (!dialog) {
        advanceFocusAfterVillageAction();
        return;
    }

    dialog->setPortraitAsset(getAdvisorAsset(AdvisorType::Religious)); // Religious Advisor portrait
    dialog->setPlaceholder("%STRING0", attackerNat);
    dialog->setPlaceholder("%STRING1", rivalNat);
    dialog->setPlaceholder("%STRING2", tribeName);
    auto advanceAfterVillage = [this]() { advanceFocusAfterVillageAction(); };
    _activeDialogOnDismiss = advanceAfterVillage;
    dialog->setOptionActivatedCallback([this, advanceAfterVillage](Dialog&, int) {
        closeActiveDialog();
        advanceAfterVillage();
    });

    setActiveDialog(std::move(dialog));
}

void GameScreen::presentTradeDialog(int unitIndex, int villageIndex) {
    auto* unit = gameState().getUnit(unitIndex);
    if (!unit || !getGameData() || !getDialogManager()) return;

    struct HoldEntry {
        uint8_t cargoType;
        int amount;
    };
    std::vector<HoldEntry> occupiedHolds;
    const int activeHolds = unit->getActiveCommodityHoldCount();
    for (int h = 0; h < activeHolds; ++h) {
        if (unit->cargoHold[h] > 0) {
            occupiedHolds.push_back({unit->getCargoItem(h), static_cast<int>(unit->cargoHold[h])});
        }
    }

    const int cap = std::min(6, Colonize::UnitData::getDefaultCargoCapacity(unit->type));
    const int usedHolds = MovementSystem::getTotalUsedHolds(gameState(), *getGameData(), unitIndex);
    const bool hasFreeHolds = (usedHolds < cap);

    auto advanceAfterVillage = [this]() { advanceFocusAfterVillageAction(); };
    if (occupiedHolds.empty()) {
        if (hasFreeHolds) {
            presentBuyFromVillageDialog(unitIndex, villageIndex);
            return;
        }
        auto dlg = getDialogManager()->createDialog("TRADENOCARGO");
        if (dlg) {
            dlg->setPortraitAsset(NativeSystem::getPortraitAsset(gameState(), villageIndex, unit->owner));
            _activeDialogOnDismiss = advanceAfterVillage;
            dlg->setOptionActivatedCallback([this, advanceAfterVillage](Dialog&, int) {
                closeActiveDialog();
                advanceAfterVillage();
            });
            setActiveDialog(std::move(dlg));
        } else {
            advanceAfterVillage();
        }
        return;
    }

    if (occupiedHolds.size() == 1 && !hasFreeHolds) {
        presentTradeHoldDialog(unitIndex, villageIndex, occupiedHolds[0].cargoType, occupiedHolds[0].amount);
        return;
    }

    // Multiple holds (or single hold with free holds for buying): show @TRADEWHICH selection dialog
    auto dlg = getDialogManager()->createDialog("TRADEWHICH");
    if (!dlg) {
        presentTradeHoldDialog(unitIndex, villageIndex, occupiedHolds[0].cargoType, occupiedHolds[0].amount);
        return;
    }
    dlg->setPortraitAsset(NativeSystem::getPortraitAsset(gameState(), villageIndex, unit->owner));

    const auto& cargos = getGameData()->getCargos();
    std::vector<DialogOption> opts;
    for (const auto& hold : occupiedHolds) {
        std::string cName = (hold.cargoType < cargos.size()) ? cargos[hold.cargoType].name : "";
        DialogOption opt;
        opt.text = std::to_string(hold.amount) + " " + cName;
        opts.push_back(std::move(opt));
    }
    if (hasFreeHolds && getLabelManager()) {
        std::string buyText = getLabelManager()->getLabel("CMESSAGE", 13);
        if (buyText.empty()) {
            buyText = getLabelManager()->getLabel("MISC", 176);
        }
        if (!buyText.empty()) {
            DialogOption buyOpt;
            buyOpt.text = buyText;
            opts.push_back(std::move(buyOpt));
        }
    }
    if (getLabelManager()) {
        DialogOption cancelOpt;
        const std::string escLbl = getLabelManager()->getLabel("MISC", 210);
        cancelOpt.text = escLbl.empty() ? "Exit" : escLbl;
        opts.push_back(std::move(cancelOpt));
    }
    dlg->setOptions(std::move(opts));
    _activeDialogOnDismiss = advanceAfterVillage;
    dlg->setOptionActivatedCallback([this, unitIndex, villageIndex, occupiedHolds, hasFreeHolds, advanceAfterVillage](Dialog&, int optIdx) {
        closeActiveDialog();
        if (optIdx >= 0 && optIdx < static_cast<int>(occupiedHolds.size())) {
            presentTradeHoldDialog(unitIndex, villageIndex, occupiedHolds[optIdx].cargoType, occupiedHolds[optIdx].amount);
        } else if (hasFreeHolds && optIdx == static_cast<int>(occupiedHolds.size())) {
            presentBuyFromVillageDialog(unitIndex, villageIndex);
        } else {
            advanceAfterVillage();
        }
    });
    setActiveDialog(std::move(dlg));
}

void GameScreen::presentTradeHoldDialog(int unitIndex, int villageIndex, uint8_t cargoType, int amount) {
    auto advanceAfterVillage = [this]() { advanceFocusAfterVillageAction(); };
    auto* unit = gameState().getUnit(unitIndex);
    if (!unit || !getGameData() || !getDialogManager()) {
        advanceAfterVillage();
        return;
    }

    auto tradeRes = NativeSystem::evaluateTradeOffer(gameState(), *getGameData(), unitIndex, villageIndex, cargoType, amount, false);
    auto dialog = getDialogManager()->createDialog(tradeRes.dialogName);
    if (!dialog) {
        advanceAfterVillage();
        return;
    }

    dialog->setPortraitAsset(tradeRes.advisorAsset);
    const auto& cargos = getGameData()->getCargos();
    auto getCargoStr = [&cargos](int c) -> std::string {
        return (c >= 0 && c < static_cast<int>(cargos.size())) ? cargos[c].name : "";
    };
    std::string cargoName = getCargoStr(cargoType);
    dialog->setPlaceholder("%STRING0", std::to_string(amount));
    dialog->setPlaceholder("%STRING1", cargoName);
    dialog->setPlaceholder("%NUMBER0$", std::to_string(tradeRes.initialOffer));
    dialog->setPlaceholder("%NUMBER0", std::to_string(tradeRes.initialOffer));
    dialog->setPlaceholder("%NUMBER1$", std::to_string(tradeRes.counterOffer));
    dialog->setPlaceholder("%NUMBER1", std::to_string(tradeRes.counterOffer));

    _activeDialogOnDismiss = advanceAfterVillage;
    if (tradeRes.consecutiveTradeViolation) {
        dialog->setPlaceholder("%STRING0", cargoName);
        dialog->setPlaceholder("%STRING1", getCargoStr(tradeRes.alternateDemands[0]));
        dialog->setPlaceholder("%STRING2", getCargoStr(tradeRes.alternateDemands[1]));
        dialog->setPlaceholder("%STRING3", getCargoStr(tradeRes.alternateDemands[2]));
        dialog->setOptionActivatedCallback([this, advanceAfterVillage](Dialog&, int) {
            closeActiveDialog();
            advanceAfterVillage();
        });
    } else {
        dialog->setOptionActivatedCallback([this, unitIndex, villageIndex, cargoType, amount, tradeRes, cargoName, advanceAfterVillage](Dialog&, int optIdx) {
            if (optIdx == 0) {
                NativeSystem::executeTrade(gameState(), *getGameData(), unitIndex, villageIndex, cargoType, amount, tradeRes.initialOffer, false);
                closeActiveDialog();
                presentBuyFromVillageDialog(unitIndex, villageIndex);
            } else if (optIdx == 1) {
                closeActiveDialog();
                auto haggleRes = NativeSystem::evaluateTradeOffer(gameState(), *getGameData(), unitIndex, villageIndex, cargoType, amount, true);
                auto dlgHaggle = getDialogManager()->createDialog("TRADE1");
                if (dlgHaggle) {
                    const int haggleStep = std::max(1, haggleRes.counterOffer - haggleRes.initialOffer);
                    const int nextCounterOffer = haggleRes.counterOffer + haggleStep;
                    dlgHaggle->setPortraitAsset(haggleRes.advisorAsset);
                    dlgHaggle->setPlaceholder("%STRING1", cargoName);
                    dlgHaggle->setPlaceholder("%NUMBER0$", std::to_string(haggleRes.counterOffer));
                    dlgHaggle->setPlaceholder("%NUMBER0", std::to_string(haggleRes.counterOffer));
                    dlgHaggle->setPlaceholder("%NUMBER1$", std::to_string(nextCounterOffer));
                    dlgHaggle->setPlaceholder("%NUMBER1", std::to_string(nextCounterOffer));
                    _activeDialogOnDismiss = advanceAfterVillage;
                    dlgHaggle->setOptionActivatedCallback([this, unitIndex, villageIndex, cargoType, amount, haggleRes, advanceAfterVillage](Dialog&, int hOptIdx) {
                        closeActiveDialog();
                        if (hOptIdx == 0) {
                            NativeSystem::executeTrade(gameState(), *getGameData(), unitIndex, villageIndex, cargoType, amount, haggleRes.counterOffer, false);
                            presentBuyFromVillageDialog(unitIndex, villageIndex);
                        } else {
                            advanceAfterVillage();
                        }
                    });
                    setActiveDialog(std::move(dlgHaggle));
                } else {
                    advanceAfterVillage();
                }
            } else if (optIdx == 2) {
                NativeSystem::executeTrade(gameState(), *getGameData(), unitIndex, villageIndex, cargoType, amount, 0, true);
                closeActiveDialog();
                advanceAfterVillage();
            } else {
                closeActiveDialog();
                advanceAfterVillage();
            }
        });
    }

    setActiveDialog(std::move(dialog));
}

void GameScreen::presentBuyFromVillageDialog(int unitIndex, int villageIndex) {
    auto advanceAfterVillage = [this]() { advanceFocusAfterVillageAction(); };
    auto* unit = gameState().getUnit(unitIndex);
    if (!unit || !getGameData() || !getDialogManager()) {
        advanceAfterVillage();
        return;
    }

    const int cap = std::min(6, Colonize::UnitData::getDefaultCargoCapacity(unit->type));
    if (MovementSystem::getTotalUsedHolds(gameState(), *getGameData(), unitIndex) >= cap) {
        advanceAfterVillage();
        return;
    }

    const auto goods = NativeSystem::getGoodsForSale(gameState(), *getGameData(), villageIndex);
    if (goods.size() < 3) {
        advanceAfterVillage();
        return;
    }

    const auto& cargos = getGameData()->getCargos();
    auto getCargoStr = [&cargos](uint8_t c) -> std::string {
        return (c < cargos.size()) ? cargos[c].name : "";
    };

    auto dlg = getDialogManager()->createDialog("BUYWHICH");
    if (!dlg) {
        advanceAfterVillage();
        return;
    }
    dlg->setPortraitAsset(NativeSystem::getPortraitAsset(gameState(), villageIndex, unit->owner));
    dlg->setPlaceholder("%STRING0", getCargoStr(goods[0]));
    dlg->setPlaceholder("%STRING1", getCargoStr(goods[1]));
    dlg->setPlaceholder("%STRING2", getCargoStr(goods[2]));

    _activeDialogOnDismiss = advanceAfterVillage;
    dlg->setOptionActivatedCallback([this, unitIndex, villageIndex, goods, getCargoStr, advanceAfterVillage](Dialog&, int optIdx) {
        closeActiveDialog();
        if (optIdx < 0 || optIdx >= 3) {
            advanceAfterVillage();
            return;
        }
        const uint8_t chosenCargo = goods[optIdx];
        auto* u = gameState().getUnit(unitIndex);
        if (!u || !getGameData() || !getDialogManager()) {
            advanceAfterVillage();
            return;
        }

        int buyAmount = 100;
        const int askPrice = NativeSystem::calculateBuyPrice(gameState(), *getGameData(), villageIndex, chosenCargo, buyAmount, false, u->owner);
        const int hagglePrice = NativeSystem::calculateBuyPrice(gameState(), *getGameData(), villageIndex, chosenCargo, buyAmount, true, u->owner);
        const auto nat = static_cast<Colonize::Nation>(u->owner);
        const uint32_t playerGold = gameState().getGold(nat);
        const std::string cName = getCargoStr(chosenCargo);
        const auto* ut = getGameData()->getUnitByIndex(u->type);
        const std::string carrierName = ut ? ut->name : "";

        auto buyDlg = getDialogManager()->createDialog("BUY0");
        if (!buyDlg) {
            advanceAfterVillage();
            return;
        }
        buyDlg->setPortraitAsset(NativeSystem::getPortraitAsset(gameState(), villageIndex, u->owner));
        buyDlg->setPlaceholder("%STRING0", cName);
        buyDlg->setPlaceholder("%STRING1", carrierName);
        buyDlg->setPlaceholder("%NUMBER2", std::to_string(buyAmount));
        buyDlg->setPlaceholder("%NUMBER0$", std::to_string(askPrice));
        buyDlg->setPlaceholder("%NUMBER0", std::to_string(askPrice));
        buyDlg->setPlaceholder("%NUMBER1$", std::to_string(hagglePrice));
        buyDlg->setPlaceholder("%NUMBER1", std::to_string(hagglePrice));
        buyDlg->setPlaceholder("%NUMBER3$", std::to_string(playerGold));
        buyDlg->setPlaceholder("%NUMBER3", std::to_string(playerGold));
        if (playerGold < static_cast<uint32_t>(askPrice) && !buyDlg->getOptions().empty()) {
            buyDlg->getOptions()[0].enabled = false;
        }
        if (playerGold < static_cast<uint32_t>(hagglePrice) && buyDlg->getOptions().size() > 1) {
            buyDlg->getOptions()[1].enabled = false;
        }

        _activeDialogOnDismiss = advanceAfterVillage;
        buyDlg->setOptionActivatedCallback([this, unitIndex, villageIndex, chosenCargo, buyAmount, askPrice, hagglePrice, cName, carrierName, playerGold, advanceAfterVillage](Dialog&, int buyOpt) {
            closeActiveDialog();
            if (buyOpt == 0) {
                NativeSystem::executeBuy(gameState(), *getGameData(), unitIndex, villageIndex, chosenCargo, buyAmount, askPrice);
                advanceAfterVillage();
            } else if (buyOpt == 1) {
                auto buy1Dlg = getDialogManager()->createDialog("BUY1");
                if (!buy1Dlg) {
                    advanceAfterVillage();
                    return;
                }
                buy1Dlg->setPortraitAsset(NativeSystem::getPortraitAsset(gameState(), villageIndex, gameState().getUnit(unitIndex) ? gameState().getUnit(unitIndex)->owner : 0));
                buy1Dlg->setPlaceholder("%STRING0", cName);
                buy1Dlg->setPlaceholder("%STRING1", carrierName);
                buy1Dlg->setPlaceholder("%NUMBER2", std::to_string(buyAmount));
                buy1Dlg->setPlaceholder("%NUMBER0$", std::to_string(hagglePrice));
                buy1Dlg->setPlaceholder("%NUMBER0", std::to_string(hagglePrice));
                buy1Dlg->setPlaceholder("%NUMBER1$", std::to_string(hagglePrice));
                buy1Dlg->setPlaceholder("%NUMBER1", std::to_string(hagglePrice));
                buy1Dlg->setPlaceholder("%NUMBER3$", std::to_string(playerGold));
                buy1Dlg->setPlaceholder("%NUMBER3", std::to_string(playerGold));
                if (playerGold < static_cast<uint32_t>(hagglePrice) && !buy1Dlg->getOptions().empty()) {
                    buy1Dlg->getOptions()[0].enabled = false;
                }
                _activeDialogOnDismiss = advanceAfterVillage;
                buy1Dlg->setOptionActivatedCallback([this, unitIndex, villageIndex, chosenCargo, buyAmount, hagglePrice, advanceAfterVillage](Dialog&, int b1Opt) {
                    closeActiveDialog();
                    if (b1Opt == 0) {
                        NativeSystem::executeBuy(gameState(), *getGameData(), unitIndex, villageIndex, chosenCargo, buyAmount, hagglePrice);
                    }
                    advanceAfterVillage();
                });
                setActiveDialog(std::move(buy1Dlg));
            } else {
                advanceAfterVillage();
            }
        });
        setActiveDialog(std::move(buyDlg));
    });
    setActiveDialog(std::move(dlg));
}

void GameScreen::presentDemandTributeDialog(int unitIndex, int villageIndex) {
    auto res = NativeSystem::resolveDemandTribute(gameState(), *getGameData(), unitIndex, villageIndex);
    auto dialog = getDialogManager()->createDialog(res.dialogName);
    if (!dialog) return;

    dialog->setPortraitAsset(res.advisorAsset); // Native leader portrait "IND%dA%d.SS"
    const auto& tribes = gameState().getTribes();
    if (villageIndex >= 0 && villageIndex < static_cast<int>(tribes.size())) {
        const auto& v = tribes[villageIndex];
        uint8_t indNorm = NativeSystem::getNormalizedNation(v.nation);
        std::string tribeName = "Indian";
        if (getGameData() && indNorm < getGameData()->getTribes().size()) {
            tribeName = getGameData()->getTribes()[indNorm].pluralName;
        }

        std::string leaderTitle = "Governor";
        std::string leaderName = "Excellency";
        const auto* unit = gameState().getUnit(unitIndex);
        if (unit && unit->owner < Colonize::NUM_NATIONS) {
            leaderName = gameState().getPlayer(unit->owner).name;
        }

        if (res.outcome == DemandTributeOutcome::Laugh) {
            dialog->setPlaceholder("%STRING0", tribeName);
        } else if (res.outcome == DemandTributeOutcome::Refuse) {
            dialog->setPlaceholder("%STRING0", leaderTitle);
            dialog->setPlaceholder("%STRING1", leaderName);
            dialog->setPlaceholder("%STRING2", tribeName);
        } else if (res.outcome == DemandTributeOutcome::Poverty) {
            dialog->setPlaceholder("%STRING0", leaderTitle);
            dialog->setPlaceholder("%STRING1", tribeName);
        } else if (res.outcome == DemandTributeOutcome::Paid) {
            dialog->setPlaceholder("%STRING0", leaderTitle);
            dialog->setPlaceholder("%STRING1", tribeName);
            dialog->setPlaceholder("%NUMBER0", std::to_string(res.goldTribute));
            dialog->setPlaceholder("%STRING2", "gold pieces");
            std::string colonyName = "your colony";
            for (const auto& c : gameState().getColonies()) {
                if (unit && c.nation == unit->owner) {
                    colonyName = c.name;
                    break;
                }
            }
            dialog->setPlaceholder("%STRING3", colonyName);
        }
    }

    auto advanceAfterVillage = [this]() { advanceFocusAfterVillageAction(); };
    _activeDialogOnDismiss = advanceAfterVillage;
    dialog->setOptionActivatedCallback([this, advanceAfterVillage](Dialog&, int) {
        closeActiveDialog();
        advanceAfterVillage();
    });

    setActiveDialog(std::move(dialog));
}

void GameScreen::presentInciteIndiansDialog(int unitIndex, int villageIndex) {
    const auto* unit = gameState().getUnit(unitIndex);
    if (!unit) return;

    const auto& tribes = gameState().getTribes();
    if (villageIndex < 0 || villageIndex >= static_cast<int>(tribes.size())) return;

    const auto& v = tribes[villageIndex];
    uint8_t indNorm = NativeSystem::getNormalizedNation(v.nation);
    std::string tribePlural = "Indians";
    std::string tribeSingular = "Indian";
    if (getGameData() && indNorm < getGameData()->getTribes().size()) {
        tribePlural = getGameData()->getTribes()[indNorm].pluralName;
        tribeSingular = getGameData()->getTribes()[indNorm].singularName;
    }

    // Collect rival European nations (excluding player)
    std::vector<uint8_t> rivals;
    for (uint8_t n = 0; n < Colonize::NUM_NATIONS; ++n) {
        if (n != unit->owner) {
            rivals.push_back(n);
        }
    }

    if (rivals.empty()) {
        closeActiveDialog();
        return;
    }

    // Build prompt @INDIANWARPATH
    auto warpathDlg = getDialogManager()->createDialog("INDIANWARPATH");
    if (!warpathDlg) return;

    warpathDlg->setPortraitAsset(NativeSystem::getPortraitAsset(gameState(), villageIndex, unit->owner));
    warpathDlg->setPlaceholder("%STRING0", tribePlural);

    // Set options to list rival nations
    std::vector<DialogOption> options;
    for (uint8_t r : rivals) {
        std::string natName = "European";
        if (getGameData() && r < getGameData()->getCountries().size()) {
            natName = getGameData()->getCountries()[r].nationality;
        }
        DialogOption opt;
        opt.text = "The " + natName;
        options.push_back(opt);
    }
    DialogOption neverMindOpt;
    neverMindOpt.text = "Never mind.";
    options.push_back(neverMindOpt);
    warpathDlg->setOptions(std::move(options));

    auto advanceAfterVillage = [this]() { advanceFocusAfterVillageAction(); };
    _activeDialogOnDismiss = advanceAfterVillage;
    warpathDlg->setOptionActivatedCallback([this, unitIndex, villageIndex, rivals, tribePlural, tribeSingular, advanceAfterVillage](Dialog&, int optIdx) {
        if (optIdx < 0 || optIdx >= static_cast<int>(rivals.size())) {
            closeActiveDialog();
            advanceAfterVillage();
            return;
        }

        uint8_t targetNation = rivals[optIdx];
        int bribePrice = NativeSystem::calculateInciteBribePrice(gameState(), villageIndex, targetNation);
        std::string targetNationName = "European";
        if (getGameData() && targetNation < getGameData()->getCountries().size()) {
            targetNationName = getGameData()->getCountries()[targetNation].nationality;
        }

        closeActiveDialog();

        // Step 2: Show @INDIANWARPATH2 asking for payment
        auto offerDlg = getDialogManager()->createDialog("INDIANWARPATH2");
        if (!offerDlg) {
            advanceAfterVillage();
            return;
        }

        const auto* u = gameState().getUnit(unitIndex);
        uint8_t pOwner = u ? u->owner : 0;
        offerDlg->setPortraitAsset(NativeSystem::getPortraitAsset(gameState(), villageIndex, pOwner));
        offerDlg->setPlaceholder("%STRING0", targetNationName);
        offerDlg->setPlaceholder("%NUMBER0$", std::to_string(bribePrice));
        offerDlg->setPlaceholder("%NUMBER0", std::to_string(bribePrice));

        _activeDialogOnDismiss = advanceAfterVillage;
        offerDlg->setOptionActivatedCallback([this, unitIndex, villageIndex, targetNation, bribePrice, tribePlural, tribeSingular, targetNationName, advanceAfterVillage](Dialog&, int oIdx) {
            if (oIdx != 0) { // "Never mind"
                closeActiveDialog();
                advanceAfterVillage();
                return;
            }

            const auto* currUnit = gameState().getUnit(unitIndex);
            if (!currUnit) {
                closeActiveDialog();
                advanceAfterVillage();
                return;
            }

            auto nat = static_cast<Colonize::Nation>(currUnit->owner);
            if (gameState().getGold(nat) < static_cast<uint32_t>(bribePrice)) {
                closeActiveDialog();
                openDialogByName("NOTENOUGH");
                if (_activeDialog) {
                    const uint32_t currentGold = gameState().getGold(nat);
                    _activeDialog->setPlaceholder("%NUMBER0$", std::to_string(currentGold));
                    _activeDialog->setPlaceholder("%NUMBER0", std::to_string(currentGold));
                    _activeDialogOnDismiss = advanceAfterVillage;
                    _activeDialog->setOptionActivatedCallback([this, advanceAfterVillage](Dialog&, int) {
                        closeActiveDialog();
                        advanceAfterVillage();
                    });
                } else {
                    advanceAfterVillage();
                }
                return;
            }

            const uint8_t actorOwner = currUnit->owner;
            // Execute the bribe
            NativeSystem::executeInciteIndians(gameState(), *getGameData(), unitIndex, villageIndex, targetNation, bribePrice);
            closeActiveDialog();

            // Step 3: Announcement banner @INDIANWARFARE
            auto warfareDlg = getDialogManager()->createDialog("INDIANWARFARE");
            if (warfareDlg) {
                std::string myNationName = "Dutch";
                if (getGameData() && actorOwner < getGameData()->getCountries().size()) {
                    myNationName = getGameData()->getCountries()[actorOwner].nationality;
                }
                warfareDlg->setPlaceholder("%STRING0", tribeSingular);
                warfareDlg->setPlaceholder("%STRING1", myNationName);
                warfareDlg->setPlaceholder("%STRING2", tribePlural);
                warfareDlg->setPlaceholder("%STRING3", targetNationName);

                _activeDialogOnDismiss = advanceAfterVillage;
                warfareDlg->setOptionActivatedCallback([this, advanceAfterVillage](Dialog&, int) {
                    closeActiveDialog();
                    advanceAfterVillage();
                });
                setActiveDialog(std::move(warfareDlg));
            } else {
                advanceAfterVillage();
            }
        });

        setActiveDialog(std::move(offerDlg));
    });

    setActiveDialog(std::move(warpathDlg));
}

void GameScreen::promptKingGalleonTreasureDialog(int unitIndex, int colonyIndex) {
    auto* unit = gameState().getUnit(unitIndex);
    if (!unit || unit->type != static_cast<uint8_t>(Colonize::UnitType::Treasure)) {
        return;
    }

    const auto& colonies = gameState().getColonies();
    if (colonyIndex < 0 || colonyIndex >= static_cast<int>(colonies.size())) {
        return;
    }

    uint8_t ownerNation = unit->owner;
    int taxRate = static_cast<int>(gameState().getTaxRate(static_cast<Colonize::Nation>(ownerNation)));
    int totalGold = static_cast<int>(unit->profession) * 100;
    if (totalGold <= 0) totalGold = 1000;

    bool hasCortes = gameState().hasFoundingFather(ownerNation, Colonize::FoundingFatherId::HernanCortes);

    std::string dlgName = hasCortes ? "KINGGALLEON3" : "KINGGALLEON2";
    auto galleonDlg = getDialogManager()->createDialog(dlgName);
    if (!galleonDlg) return;

    std::string title = "Governor";
    if (getGameData()) {
        const auto* diffLvl = getGameData()->getDifficultyLevel(static_cast<int>(gameState().getDifficulty()));
        if (diffLvl) {
            title = diffLvl->name;
        }
    }
    std::string playerName;
    if (ownerNation < Colonize::NUM_NATIONS) {
        playerName = gameState().getPlayer(ownerNation).name;
    }
    if (playerName.empty() && getGameData() && ownerNation < getGameData()->getLeaders().size()) {
        playerName = getGameData()->getLeaders()[ownerNation].name;
    }
    std::string homePort = "Europe";
    if (getGameData()) {
        const auto* country = getGameData()->getCountryByIndex(ownerNation);
        if (country && !country->homePort.empty()) {
            homePort = country->homePort;
        }
    }

    galleonDlg->setPlaceholder("%STRING0", title);
    galleonDlg->setPlaceholder("%STRING1", playerName);
    galleonDlg->setPlaceholder("%STRING2", homePort);
    if (hasCortes) {
        galleonDlg->setPlaceholder("%NUMBER0", std::to_string(taxRate));
    }

    _activeDialogOnDismiss = [this]() { focusNextMovableUnit(); };
    galleonDlg->setOptionActivatedCallback([this, unitIndex, totalGold, taxRate, hasCortes, ownerNation](Dialog&, int optIdx) {
        closeActiveDialog();
        if (optIdx == 0) {
            // Accepted offer:
            // Hernan Cortes: royal galleons transport free of charge, deducting only tax rate
            // Otherwise: Crown claims 50% commission fee + tax rate
            int netPercent = 0;
            if (hasCortes) {
                netPercent = std::max(0, 100 - taxRate);
            } else {
                netPercent = std::max(0, 50 - taxRate);
            }
            int netGold = (totalGold * netPercent) / 100;

            auto nat = static_cast<Colonize::Nation>(ownerNation);
            gameState().setGold(nat, gameState().getGold(nat) + netGold);

            gameState().removeUnit(unitIndex);
        }

        focusNextMovableUnit();
    });

    setActiveDialog(std::move(galleonDlg));
}

void GameScreen::promptPeaceTreatyDialog(int unitIndex, int targetX, int targetY, const CombatIntent& intent) {
    if (!getDialogManager()) return;
    auto dlg = getDialogManager()->createDialog("HAVETREATY");
    if (!dlg) return;

    std::string nationName = "Foreign Power";
    if (getGameData() && intent.targetNation < getGameData()->getCountries().size()) {
        nationName = getGameData()->getCountries()[intent.targetNation].name;
    }
    dlg->setPlaceholder("%STRING0", nationName);

    dlg->setOptionActivatedCallback([this, unitIndex, targetX, targetY, intent](Dialog&, int optIdx) {
        closeActiveDialog();
        if (optIdx == 1) { // Break Treaty
            CombatSystem::setWar(gameState(), static_cast<uint8_t>(gameState().getHumanNation()), intent.targetNation, true);
            executeCombatEncounter(unitIndex, targetX, targetY, intent);
        }
    });

    setActiveDialog(std::move(dlg));
}

void GameScreen::promptIndianAttackDialog(int unitIndex, int targetX, int targetY, const CombatIntent& intent) {
    if (!getDialogManager()) return;
    auto dlg = getDialogManager()->createDialog("WHACKINDIANS");
    if (!dlg) return;

    std::string tribeName = "Natives";
    const uint8_t tribeIdx = NativeSystem::getNormalizedNation(intent.targetNation);
    if (getGameData() && tribeIdx < getGameData()->getTribes().size()) {
        tribeName = getGameData()->getTribes()[tribeIdx].pluralName;
    }
    dlg->setPlaceholder("%STRING0", tribeName);

    dlg->setOptionActivatedCallback([this, unitIndex, targetX, targetY, intent](Dialog&, int optIdx) {
        closeActiveDialog();
        if (optIdx == 0) { // Yes
            CombatSystem::setWar(gameState(), static_cast<uint8_t>(gameState().getHumanNation()), intent.targetNation, true);
            executeCombatEncounter(unitIndex, targetX, targetY, intent);
        }
    });

    setActiveDialog(std::move(dlg));
}

void GameScreen::resolveAndAnimateCombat(int attackerUnitIndex, int targetX, int targetY, const CombatOdds& odds) {
    if (!getGameData()) return;
    int fromX = targetX;
    int fromY = targetY;
    uint8_t attOwner = 0xFF;
    if (const auto* att = gameState().getUnit(attackerUnitIndex)) {
        fromX = att->x;
        fromY = att->y;
        attOwner = att->owner;
    }
    const int defIdx = odds.defenderUnitIndex;
    CombatResult result = CombatSystem::resolveCombat(gameState(), *getGameData(), odds);
    const bool attackerRemoved =
        (!result.attackerWon && result.attackerLoss != CombatLossType::None &&
         result.attackerNewType < 0);
    if (attackerRemoved) {
        presentCombatResultDialog(result);
        return;
    }
    const bool defenderRemoved =
        (result.attackerWon && result.defenderLoss != CombatLossType::None &&
         result.defenderNewType < 0);
    int survivingAttIdx = attackerUnitIndex;
    if (defenderRemoved && defIdx >= 0 && defIdx < attackerUnitIndex) {
        survivingAttIdx = attackerUnitIndex - 1;
    }
    const auto* survivor = gameState().getUnit(survivingAttIdx);
    if (!survivor || survivor->type == 0xFF || survivor->owner != attOwner) {
        presentCombatResultDialog(result);
        return;
    }
    startCombatAnimation(survivingAttIdx, fromX, fromY, targetX, targetY, result);
}

void GameScreen::executeCombatEncounter(int activeUnit, int targetX, int targetY, const CombatIntent& intent) {
    if (!getGameData()) return;

    int defIdx = CombatSystem::findStrongestDefender(gameState(), *getGameData(), targetX, targetY, activeUnit);
    CombatOdds odds = CombatSystem::calculateCombatOdds(gameState(), *getGameData(), activeUnit, defIdx,
                                                        intent.targetColonyIndex, intent.targetVillageIndex);

    if (gameState().isCombatAnalysisEnabled()) {
        promptCombatAnalysisDialog(activeUnit, targetX, targetY, odds, intent);
        return;
    }

    // Check if attacking land unit is fatigued (< 1 full move left) and prompt @HALF
    const auto* u = gameState().getUnit(activeUnit);
    if (u && !MovementSystem::isNavalUnit(*getGameData(), u->type)) {
        const int maxSub = MovementSystem::getMaxSubPoints(*getGameData(), u->type);
        const int remSub = MovementSystem::getRemainingSubPoints(*getGameData(), *u, gameState());
        if (remSub < MovementSystem::kSubPointsPerMove && maxSub > 0 && getDialogManager()) {
            auto dlg = getDialogManager()->createDialog("HALF");
            if (dlg) {
                dlg->setPlaceholder("%NUMBER0", std::to_string(remSub));
                dlg->setOptionActivatedCallback([this, activeUnit, targetX, targetY, odds](Dialog&, int optIdx) {
                    closeActiveDialog();
                    if (optIdx == 0) { // Charge!
                        resolveAndAnimateCombat(activeUnit, targetX, targetY, odds);
                    }
                });
                setActiveDialog(std::move(dlg));
                return;
            }
        }
    }

    resolveAndAnimateCombat(activeUnit, targetX, targetY, odds);
}

void GameScreen::promptCombatAnalysisDialog(int activeUnit, int targetX, int targetY, const CombatOdds& odds, const CombatIntent& intent) {
    _activeCombatAttackerIndex = activeUnit;
    _activeCombatTargetX = targetX;
    _activeCombatTargetY = targetY;
    _activeCombatOdds = odds;
    _activeCombatIntent = intent;

    DialogSpec spec;
    spec.name = "COMBAT ANALYSIS";
    spec.width = 214;

    DialogSpec::Option optAttack;
    optAttack.text = "~Attack";
    spec.options.push_back(optAttack);

    DialogSpec::Option optCancel;
    optCancel.text = "~Cancel";
    spec.options.push_back(optCancel);

    spec.optionActivatedCallback = [this, activeUnit, targetX, targetY, odds](Dialog&, int optIdx) {
        closeActiveDialog();
        _activeCombatOdds.reset();
        _activeCombatIntent.reset();
        if (optIdx == 0) { // Attack
            resolveAndAnimateCombat(activeUnit, targetX, targetY, odds);
        }
    };

    auto dlg = getDialogManager() ? getDialogManager()->createDialog(spec) : nullptr;
    if (!dlg) {
        dlg = std::make_unique<Dialog>(spec);
    }
    _activeDialogOnDismiss = [this]() { focusNextMovableUnit(); };
    setActiveDialog(std::move(dlg));
}

void GameScreen::renderCombatAnalysisDialog(SDL_Renderer* renderer, const Dialog& dialog) {
    (void)dialog;
    if (!renderer || !_activeCombatOdds.has_value()) {
        return;
    }

    const auto& odds = *_activeCombatOdds;

    // Palette Colors
    const SDL_Color greenColor = Screen::getColor(PaletteIndex::TextGreen);
    const SDL_Color goldColor = Screen::getColor(PaletteIndex::GoldEmphasis);

    const int dialogWidth = 214;
    const float sX = getScaleX();
    const float sY = getScaleY();
    int screenWidthPx = 320;
    int screenHeightPx = 200;
    getScreenSize(renderer, screenWidthPx, screenHeightPx);
    const int virtualScreenW = std::max(dialogWidth, static_cast<int>(std::lround(static_cast<float>(screenWidthPx) / std::max(sX, 0.001f))));
    const int virtualScreenH = std::max(100, static_cast<int>(std::lround(static_cast<float>(screenHeightPx) / std::max(sY, 0.001f))));

    // 1. Calculate Dialog Geometry (matching native 320x200 ground truth, centered in active viewport)
    const int numAtkMods = static_cast<int>(odds.attackModifiers.size());
    const int numDefMods = static_cast<int>(odds.defenseModifiers.size());
    const int maxMods = std::max(1, std::max(numAtkMods, numDefMods));

    // Top: 22px (header + title), Unit row: 18px, Modifiers: maxMods * 16px, Bottom: 10px
    const int dialogHeight = 22 + 18 + (maxMods * 16) + 10;
    const int dialogX = (virtualScreenW - dialogWidth) / 2;
    const int dialogY = (virtualScreenH - dialogHeight) / 2;

    const int screenX = static_cast<int>(std::lround(dialogX * sX));
    const int screenY = static_cast<int>(std::lround(dialogY * sY));
    const int screenW = static_cast<int>(std::lround(dialogWidth * sX));
    const int screenH = static_cast<int>(std::lround(dialogHeight * sY));

    // 2. Drop Shadow & Wood Background
    SDL_Rect screenRect{screenX, screenY, screenW, screenH};
    WindowFrameRenderer::drawDropShadow(renderer, screenRect, static_cast<int>(std::lround(3 * sX)), static_cast<int>(std::lround(3 * sY)));

    fillTiledRect({dialogX, dialogY, dialogWidth, dialogHeight}, "WOODTILE.SS", 0);

    // Beveled frame
    FrameColors frameColors;
    frameColors.outer = Screen::getColor(PaletteIndex::Black);
    frameColors.border = Screen::getColor(PaletteIndex::BrownBorder);
    frameColors.highlight = Screen::getColor(PaletteIndex::BrownHighlight);
    frameColors.shadow = Screen::getColor(PaletteIndex::BrownSelection);
    WindowFrameRenderer::drawDialogFrame(renderer, screenX, screenY, screenW, screenH, sX, sY, frameColors);

    // 3. Title Header ("COMBAT ANALYSIS")
    std::string title = "COMBAT ANALYSIS";
    if (getGameData()) {
        const auto* entry = getGameData()->getLabels().getEntry("COMBAT ANALYSIS");
        if (entry) {
            title = entry->name;
        }
    }
    drawTextVirtual(renderer, title, virtualScreenW / 2, dialogY + 8, greenColor, FontType::Normal, TextAlign::Center);

    // 4. Left Column: Attacker
    const int leftIconX = dialogX + 6;
    const int leftTextX = dialogX + 24;
    const int leftValX = dialogX + 94;
    const int unitRowY = dialogY + 23;

    // Attacker unit sprite with badge
    const auto* atkUnit = gameState().getUnit(odds.attackerUnitIndex);
    if (atkUnit && getAssetManager()) {
        auto iconsSS = getAssetManager()->loadSpriteSheet("ICONS.SS");
        if (iconsSS) {
            _unitRenderer.renderVirtual(renderer, *iconsSS, getFontManager() ? getFontManager()->getTinyFont() : nullptr,
                                        *atkUnit, leftIconX, unitRowY, sX, sY,
                                        false, getPalette().get(), getGameData().get(),
                                        gameState().getHumanPlayerIndex());
        }
    }
    // Attacker unit name
    drawTextVirtual(renderer, odds.attackerName, leftTextX, unitRowY + 4, greenColor, FontType::Normal, TextAlign::Left);
    // Attacker base attack value
    std::string atkBaseStr = std::to_string(static_cast<int>(odds.baseAttack));
    drawTextVirtual(renderer, atkBaseStr, leftValX, unitRowY + 4, goldColor, FontType::Normal, TextAlign::Right);

    // Attacker modifiers (left icon area remains blank, keeping text neatly indented)
    for (size_t i = 0; i < odds.attackModifiers.size(); ++i) {
        const auto& mod = odds.attackModifiers[i];
        const int modY = dialogY + 43 + static_cast<int>(i) * 16;
        drawTextVirtual(renderer, mod.label, leftTextX, modY + 2, greenColor, FontType::Normal, TextAlign::Left);
        std::string valStr = (mod.percent >= 0 ? "+" : "") + std::to_string(mod.percent) + "%";
        drawTextVirtual(renderer, valStr, leftValX, modY + 2, goldColor, FontType::Normal, TextAlign::Right);
    }

    // 5. Right Column: Defender
    const int rightIconX = dialogX + 110;
    const int rightTextX = dialogX + 128;
    const int rightValX = dialogX + 198;

    // Defender unit sprite with badge
    const auto* defUnit = (odds.defenderUnitIndex >= 0 && odds.defenderUnitIndex < static_cast<int>(gameState().getUnits().size()))
                        ? gameState().getUnit(odds.defenderUnitIndex)
                        : nullptr;
    Colonize::UnitData synthDefUnit{};
    if (!defUnit) {
        synthDefUnit.type = odds.defenderType;
        synthDefUnit.owner = odds.defenderOwner;
        defUnit = &synthDefUnit;
    }
    if (getAssetManager()) {
        auto iconsSS = getAssetManager()->loadSpriteSheet("ICONS.SS");
        if (iconsSS) {
            _unitRenderer.renderVirtual(renderer, *iconsSS, getFontManager() ? getFontManager()->getTinyFont() : nullptr,
                                        *defUnit, rightIconX, unitRowY, sX, sY,
                                        false, getPalette().get(), getGameData().get(),
                                        gameState().getHumanPlayerIndex());
        }
    }
    // Defender unit name
    drawTextVirtual(renderer, odds.defenderName, rightTextX, unitRowY + 4, greenColor, FontType::Normal, TextAlign::Left);
    // Defender base defense value
    std::string defBaseStr = std::to_string(static_cast<int>(odds.baseDefense));
    drawTextVirtual(renderer, defBaseStr, rightValX, unitRowY + 4, goldColor, FontType::Normal, TextAlign::Right);

    // Defender modifiers
    for (size_t i = 0; i < odds.defenseModifiers.size(); ++i) {
        const auto& mod = odds.defenseModifiers[i];
        const int modY = dialogY + 43 + static_cast<int>(i) * 16;

        // Visual Icon Slot (16x16 thumbnail)
        if (mod.label == "Terrain") {
            SDL_Rect thumbRect{
                static_cast<int>(std::lround(rightIconX * sX)),
                static_cast<int>(std::lround((modY - 1) * sY)),
                static_cast<int>(std::lround(16 * sX)),
                static_cast<int>(std::lround(16 * sY))
            };
            TileRenderer::renderTile(renderer, *getAssetManager(), gameState(),
                                     _mapViewport.getTerrainBlender(),
                                     _activeCombatTargetX, _activeCombatTargetY,
                                     thumbRect, false, true, true);
        } else if (mod.label == "Colony" || mod.label == "Fortified") {
            if (odds.defenderColonyIndex >= 0 && odds.defenderColonyIndex < static_cast<int>(gameState().getColonies().size())) {
                const auto& col = gameState().getColonies()[odds.defenderColonyIndex];
                size_t spriteIdx = 8; // Stockade
                if (col.buildings.stockade >= 4 || col.buildings.stockade == 7) {
                    spriteIdx = 10; // Fortress
                } else if (col.buildings.stockade >= 2 || col.buildings.stockade == 3) {
                    spriteIdx = 9;  // Fort
                } else if (col.buildings.stockade >= 1) {
                    spriteIdx = 8;  // Stockade
                }
                drawSprite(renderer, "BUILDING.SS", spriteIdx, rightIconX, modY - 1, sX, sY);
            }
        }

        drawTextVirtual(renderer, mod.label, rightTextX, modY + 2, greenColor, FontType::Normal, TextAlign::Left);
        std::string valStr = (mod.percent >= 0 ? "+" : "") + std::to_string(mod.percent) + "%";
        drawTextVirtual(renderer, valStr, rightValX, modY + 2, goldColor, FontType::Normal, TextAlign::Right);
    }
}

void GameScreen::promptPickCargoDialog(const CombatResult& result) {
    if (!getGameData() || result.seizableCargoes.empty()) {
        focusNextMovableUnit();
        return;
    }

    DialogSpec spec;
    spec.name = "PICKACARGO";
    spec.width = 190;
    if (getGameData()->hasGameEntry("PICKACARGO")) {
        const auto* entry = getGameData()->getGameEntry("PICKACARGO");
        for (const auto& line : entry->lines) {
            std::string t = line.getPlainText();
            if (!t.empty() && t[0] != ';') spec.lines.push_back(t);
        }
    }
    if (spec.lines.empty()) {
        spec.lines = { "Which cargo shall we capture?" };
    }

    for (const auto& cargo : result.seizableCargoes) {
        DialogSpec::Option opt;
        opt.text = std::to_string(cargo.amount) + " " + cargo.cargoName;
        spec.options.push_back(opt);
    }

    spec.optionActivatedCallback = [this, result](Dialog&, int optIdx) {
        closeActiveDialog();
        if (optIdx >= 0 && optIdx < static_cast<int>(result.seizableCargoes.size())) {
            const auto& picked = result.seizableCargoes[optIdx];
            int outType = -1;
            int outAmt = 0;
            CombatSystem::transferSeizedCargo(gameState(), result.victorShipIndex,
                                              result.defeatedShipIndex, picked.holdIndex,
                                              outType, outAmt);

            // Construct @CARGOCAPTURE notification dialog
            CombatResult captureRes;
            captureRes.dialogName = "CARGOCAPTURE";
            captureRes.soundName = "NavalCombat";

            std::string loserNation = "";
            std::string winnerNation = "";
            std::string winnerShipName = "Warship";
            if (getGameData()) {
                const auto* loserUnit = gameState().getUnit(result.defeatedShipIndex);
                if (loserUnit && loserUnit->type != static_cast<uint8_t>(Colonize::UnitType::Privateer)) {
                    if (loserUnit->owner < getGameData()->getCountries().size()) {
                        loserNation = getGameData()->getCountries()[loserUnit->owner].nationality;
                    }
                }
                const auto* winnerUnit = gameState().getUnit(result.victorShipIndex);
                if (winnerUnit) {
                    if (winnerUnit->type != static_cast<uint8_t>(Colonize::UnitType::Privateer)) {
                        if (winnerUnit->owner < getGameData()->getCountries().size()) {
                            winnerNation = getGameData()->getCountries()[winnerUnit->owner].nationality;
                        }
                    }
                    const auto* wInfo = getGameData()->getUnitByIndex(winnerUnit->type);
                    if (wInfo) winnerShipName = wInfo->name;
                }
            }

            captureRes.stringTokens = { loserNation, picked.cargoName, winnerNation, winnerShipName };
            captureRes.numberTokens = { outAmt };

            // Check if victor still has more empty holds and loser has more cargoes to pick
            if (getGameData() && result.victorEmptyHolds > 1) {
                auto remainingCargoes = CombatSystem::getSeizableCargoes(gameState(), *getGameData(), result.defeatedShipIndex);
                int remEmptyHolds = CombatSystem::getAvailableCargoHolds(gameState(), *getGameData(), result.victorShipIndex);
                if (!remainingCargoes.empty() && remEmptyHolds > 0) {
                    if (remainingCargoes.size() > static_cast<size_t>(remEmptyHolds)) {
                        CombatResult nextResult = result;
                        nextResult.victorEmptyHolds = remEmptyHolds;
                        nextResult.seizableCargoes = remainingCargoes;
                        promptPickCargoDialog(nextResult);
                        return;
                    } else {
                        // Transfer remaining automatically
                        for (const auto& remCargo : remainingCargoes) {
                            int rType = -1;
                            int rAmt = 0;
                            CombatSystem::transferSeizedCargo(gameState(), result.victorShipIndex,
                                                              result.defeatedShipIndex, remCargo.holdIndex,
                                                              rType, rAmt);
                        }
                    }
                }
            }

            presentCombatResultDialog(captureRes);
        } else {
            focusNextMovableUnit();
        }
    };

    auto dlg = getDialogManager() ? getDialogManager()->createDialog(spec) : nullptr;
    if (!dlg) {
        dlg = std::make_unique<Dialog>(spec);
    }
    _activeDialogOnDismiss = [this]() { focusNextMovableUnit(); };
    setActiveDialog(std::move(dlg));
    _mapViewport.markMapDirty();
}

void GameScreen::presentCombatResultDialog(const CombatResult& result) {
    auto& events = gameState().getHeader().events;
    std::optional<WoodcutEvent> pendingCombatWoodcut;
    if ((result.burnedColony || result.raidedColony) && !events.colonyBurning) {
        events.colonyBurning = 1;
        pendingCombatWoodcut = WoodcutEvent::ColonyBurning;
    } else if ((result.dialogName == "COLONYDESTROYED" || result.dialogName == "RAZED") &&
               !events.colonyDestroyed) {
        events.colonyDestroyed = 1;
        pendingCombatWoodcut = WoodcutEvent::ColonyDestroyed;
    } else if (NativeSystem::isIndianOwner(result.odds.attackerOwner) && !events.indianRaid) {
        events.indianRaid = 1;
        pendingCombatWoodcut = WoodcutEvent::IndianRaid;
    }

    if (result.requiresCargoChoice) {
        promptPickCargoDialog(result);
        return;
    }

    if (getSoundManager() && !result.soundName.empty()) {
        static const std::unordered_map<std::string, Colonize::SoundId> kSoundLookup = {
            {"WarDrumLoudest", Colonize::SoundId::WarDrumLoudest},
            {"WarDrumClose", Colonize::SoundId::WarDrumClose},
            {"WarDrumMedium", Colonize::SoundId::WarDrumMedium},
            {"WarDrumFar", Colonize::SoundId::WarDrumFar},
            {"WarDrumDistant", Colonize::SoundId::WarDrumDistant},
            {"NativeAttackDragoon", Colonize::SoundId::NativeAttackDragoon},
            {"NativeAttackRaid", Colonize::SoundId::NativeAttackRaid},
            {"NativeAttackCavalry", Colonize::SoundId::NativeAttackCavalry},
            {"CavalryGallop", Colonize::SoundId::CavalryGallop},
            {"GoodsBoycottTeaParty", Colonize::SoundId::GoodsBoycottTeaParty},
            {"NavalCombat", Colonize::SoundId::NavalCombat},
            {"NativeAttackAmbush", Colonize::SoundId::NativeAttackAmbush},
            {"WagonTrain", Colonize::SoundId::WagonTrain},
            {"ColonyFounded", Colonize::SoundId::ColonyFounded},
            {"DragoonAttackGunfire", Colonize::SoundId::DragoonAttackGunfire},
            {"SonsOfLibertyCheering", Colonize::SoundId::SonsOfLibertyCheering},
            {"ShipSinking", Colonize::SoundId::ShipSinking},
            {"GunfireRicochetLand", Colonize::SoundId::GunfireRicochetLand},
            {"CannonballWaterSplash", Colonize::SoundId::CannonballWaterSplash},
            {"ColonyBurning", Colonize::SoundId::ColonyBurning},
            {"UnitPerishing", Colonize::SoundId::UnitPerishing},
            {"WeaponReload", Colonize::SoundId::WeaponReload},
            {"MusketVolley", Colonize::SoundId::MusketVolley},
            {"SmallCannonClose", Colonize::SoundId::SmallCannonClose},
            {"SmallCannonDistant", Colonize::SoundId::SmallCannonDistant},
            {"HeavyCannonClose", Colonize::SoundId::HeavyCannonClose},
            {"HeavyCannonDistant", Colonize::SoundId::HeavyCannonDistant},
            {"ArtilleryBombardment", Colonize::SoundId::ArtilleryBombardment},
            {"ShipDamaged", Colonize::SoundId::ShipDamaged},
            {"ShipEvades", Colonize::SoundId::ShipEvades},
            {"NavalCannonBlast", Colonize::SoundId::NavalCannonBlast},
            {"MusketShot1", Colonize::SoundId::MusketShot1},
            {"MusketShot2", Colonize::SoundId::MusketShot2},
            {"ColonyCaptured", Colonize::SoundId::ColonyCaptured},
            {"ColonyDestroyed", Colonize::SoundId::ColonyDestroyed}
        };
        auto it = kSoundLookup.find(result.soundName);
        getSoundManager()->playSound(
            (it != kSoundLookup.end()) ? it->second : Colonize::SoundId::UnitPerishing);
    }

    if (result.dialogName.empty() || !getDialogManager()) {
        focusNextMovableUnit();
        return;
    }

    auto dlg = getDialogManager()->createDialog(result.dialogName);
    if (!dlg) {
        focusNextMovableUnit();
        return;
    }

    for (size_t i = 0; i < result.stringTokens.size(); ++i) {
        dlg->setPlaceholder("%STRING" + std::to_string(i), result.stringTokens[i]);
    }
    for (size_t i = 0; i < result.numberTokens.size(); ++i) {
        dlg->setPlaceholder("%NUMBER" + std::to_string(i), std::to_string(result.numberTokens[i]));
        dlg->setPlaceholder("%NUMBER" + std::to_string(i) + "$", std::to_string(result.numberTokens[i]));
    }

    _activeDialogOnDismiss = [this]() { focusNextMovableUnit(); };
    dlg->setOptionActivatedCallback([this](Dialog&, int) {
        closeActiveDialog();
        focusNextMovableUnit();
    });

    setActiveDialog(std::move(dlg));
    _mapViewport.markMapDirty();

    if (pendingCombatWoodcut.has_value() && getScreenManager()) {
        pushScreen(std::make_unique<WoodcutScreen>(*pendingCombatWoodcut));
    }
}

} // namespace Viceroy
