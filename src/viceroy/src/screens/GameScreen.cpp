#include "screens/GameScreen.h"

#include "screens/EuropeScreen.h"
#include "screens/ColonyScreen.h"
#include "screens/CongressScreen.h"
#include "screens/LaborAdviserScreen.h"
#include "screens/TerrainInfoScreen.h"
#include "screens/ReligiousAdviserScreen.h"
#include "screens/EconomicAdviserScreen.h"
#include "screens/ColonyAdviserScreen.h"
#include "screens/NavalAdviserScreen.h"
#include "screens/ForeignAffairsScreen.h"
#include "screens/IndianAdviserScreen.h"
#include "screens/ScoreScreen.h"
#include "screens/ColonizopediaScreen.h"
#include "screens/StaticBackgroundScreen.h"
#include "screens/StubScreen.h"
#include "screens/ClosingCelebrationScreen.h"
#include "models/Colony.h"
#include "MovementSystem.h"
#include "FogOfWarSystem.h"
#include "UnitActionSystem.h"
#include "ExplorationSystem.h"
#include "game/CongressSystem.h"
#include "game/UnitSelectionDialog.h"
#include "managers/AssetManager.h"
#include "colonize/SpriteSheet.h"

#include <cassert>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <iostream>

namespace Viceroy {

GameScreen::GameScreen(std::unique_ptr<GameState> gameState)
    : _gameState(std::move(gameState))
    , _menu(*this)
    , _mapViewport(*this)
    , _sidePanel(*this, _mapViewport)
{
    assert(_gameState && "GameScreen requires a valid GameState");
}

GameScreen::~GameScreen() {
    cleanupCursors();
}

void GameScreen::onEnter() {
    std::cout << "Entering game screen" << std::endl;

    std::cout << "  Turn: " << gameState().getTurn() << std::endl;
    std::cout << "  Year: " << gameState().getYear() << std::endl;
    std::cout << "  Season: " << (gameState().isAutumn() ? "Autumn" : "Spring") << std::endl;
    
    // Use wood tile background for now
    setBackgroundTiledSprite("WOODTILE.SS", 0);

    if (auto* menuText = getMenuText()) {
        _menu.initialize(*menuText);
    }

    if (getGameData()) {
        gameState().setGameData(getGameData().get());
    }

    initCursors();

    _mapViewport.bindGameState(gameState());
    _mapViewport.setAssetsPath(getAssetsPath());
    _mapViewport.initialize();
    _sidePanel.bindGameState(gameState());
    if (auto* assetManager = getAssetManager()) {
        assetManager->updateWaterColorCycle(0.0f, gameState().isWaterColorCyclingEnabled());
    }
    registerDialogCallbacks();

    // If no active unit, focus the first movable unit
    if (gameState().getActiveUnitIndex() < 0) {
        UnitActionSystem::focusNextMovableUnit(gameState());
    }

    if (gameState().getActiveUnitIndex() >= 0) {
        _canAutoEndTurn = true;
        const auto* activeUnit = gameState().getUnit(gameState().getActiveUnitIndex());
        if (activeUnit) {
            _mapViewport.setSelectedTile(activeUnit->x, activeUnit->y);
            _mapViewport.centerOnSelectedTile();
        }
    }

    updateMenuItemState();
}

void GameScreen::onExit() {
    finishUnitMoveAnimation();
    cleanupCursors();
    _sidePanel.getMiniMap().cancelDrag();
    unregisterDialogCallbacks();
    closeActiveDialog();
    std::cout << "Exiting game screen" << std::endl;
}

ScreenResult GameScreen::handleEvent(const SDL_Event& event) {

    if (_activeDialog && _activeDialog->getName() == "COMBAT ANALYSIS") {
        if (event.type == SDL_MOUSEBUTTONUP) {
            if (event.button.button == SDL_BUTTON_LEFT) {
                if (_activeCombatOdds.has_value() && getGameData()) {
                    CombatOdds odds = *_activeCombatOdds;
                    _activeDialog.reset();
                    _activeCombatOdds.reset();
                    _activeCombatIntent.reset();
                    CombatResult result = CombatSystem::resolveCombat(gameState(), *getGameData(), odds);
                    presentCombatResultDialog(result);
                    return ScreenResult::Continue;
                }
            } else if (event.button.button == SDL_BUTTON_RIGHT) {
                _activeDialog.reset();
                _activeCombatOdds.reset();
                _activeCombatIntent.reset();
                return ScreenResult::Continue;
            }
        } else if (event.type == SDL_KEYDOWN) {
            if (event.key.keysym.sym == SDLK_RETURN ||
                event.key.keysym.sym == SDLK_KP_ENTER ||
                event.key.keysym.sym == SDLK_SPACE ||
                event.key.keysym.sym == SDLK_a) {
                if (_activeCombatOdds.has_value() && getGameData()) {
                    CombatOdds odds = *_activeCombatOdds;
                    _activeDialog.reset();
                    _activeCombatOdds.reset();
                    _activeCombatIntent.reset();
                    CombatResult result = CombatSystem::resolveCombat(gameState(), *getGameData(), odds);
                    presentCombatResultDialog(result);
                    return ScreenResult::Continue;
                }
            } else if (event.key.keysym.sym == SDLK_ESCAPE) {
                _activeDialog.reset();
                _activeCombatOdds.reset();
                _activeCombatIntent.reset();
                return ScreenResult::Continue;
            }
        }
        return ScreenResult::Continue;
    }

    if (_activeDialog && getDialogRenderer()) {
        Dialog* currentDialogPtr = _activeDialog.get();
        auto handleAlertClose = [this]() {
            if (_currentTurnAlert) {
                TurnAlert alert = *_currentTurnAlert;
                _currentTurnAlert.reset();
                if ((alert.kind == TurnAlertKind::NeedTools || alert.kind == TurnAlertKind::AlreadyHave) &&
                    alert.colonyIndex >= 0) {
                    openColonyScreen(alert.colonyIndex, 2, [this]() {
                        if (_processingTurnAlerts) {
                            processNextTurnAlert();
                        }
                    });
                    return;
                }
                if (alert.kind == TurnAlertKind::NewColonistBorn && alert.colonyIndex >= 0) {
                    openColonyScreen(alert.colonyIndex, -1, [this]() {
                        if (_processingTurnAlerts) {
                            processNextTurnAlert();
                        }
                    }, alert.targetUnitIndex);
                    return;
                }
            }
            if (_processingTurnAlerts) {
                processNextTurnAlert();
            }
        };

        auto onDismiss = [this, handleAlertClose]() {
            if (_activeDialog && _activeDialog->getName() == "LOSTCITY0") {
                int sel = _activeDialog->getSelectedIndex();
                if (sel < 0 || sel >= 3) {
                    sel = 0;
                }
                _activeDialog->activateOption(sel);
            }
            if (_pendingDialog) {
                _activeDialog = std::move(_pendingDialog);
            } else {
                closeActiveDialog();
                handleAlertClose();
            }
        };
        auto onActivated = [this, currentDialogPtr, handleAlertClose](int /*optionIndex*/) {
            if (_pendingDialog) {
                _activeDialog = std::move(_pendingDialog);
            } else if (_activeDialog && _activeDialog.get() == currentDialogPtr &&
                       !isPersistentOptionsDialog(*_activeDialog) &&
                       !_activeDialog->shouldKeepOpen()) {
                closeActiveDialog();
                handleAlertClose();
            }
        };
        handleModalDialog(event, *_activeDialog, onDismiss, onActivated);
        return ScreenResult::Continue;
    }

    auto menuResult = _menu.handleEvent(event);
    if (menuResult.action.has_value()) {
        dispatch(Action::fromMenu(*menuResult.action));
        updateMenuItemState();
    }
    if (menuResult.consumed) {
        return ScreenResult::Continue;
    }

    if (isLocalTurn() && _sidePanel.handleEvent(event)) {
        return ScreenResult::Continue;
    }

    if (event.type == SDL_MOUSEMOTION) {
        if (_dragArmed && !_dragActive) {
            int curTileX = -1, curTileY = -1;
            const bool onMap = _mapViewport.screenPointToMapTile(event.motion.x, event.motion.y, curTileX, curTileY);
            const int dx = event.motion.x - _dragMouseDownX;
            const int dy = event.motion.y - _dragMouseDownY;
            const int distSq = dx * dx + dy * dy;
            if ((onMap && (curTileX != _dragMouseDownTileX || curTileY != _dragMouseDownTileY)) || distSq >= 16) {
                _dragActive = true;
                if (_dragMoveCursor) {
                    SDL_SetCursor(_dragMoveCursor);
                }
            }
        }
        _mapViewport.handleMouseMotion(event.motion.x, event.motion.y);
        return ScreenResult::Continue;
    }

    if (event.type == SDL_WINDOWEVENT &&
        (event.window.event == SDL_WINDOWEVENT_LEAVE || event.window.event == SDL_WINDOWEVENT_FOCUS_LOST)) {
        if (_dragActive && _defaultCursor) {
            SDL_SetCursor(_defaultCursor);
        }
        _dragActive = false;
        _dragArmed = false;
    }

    if (event.type == SDL_MOUSEWHEEL) {
        if (event.wheel.y != 0) {
            _mapViewport.handleMouseWheel(event.wheel.y);
            updateMenuItemState();
        }
        return ScreenResult::Continue;
    }

    if (event.type == SDL_MOUSEBUTTONDOWN && isLocalTurn()) {
        if (isUnitMoveAnimating()) {
            return ScreenResult::Continue;
        }
        if (event.button.button == SDL_BUTTON_LEFT) {
            const int activeUnit = gameState().getActiveUnitIndex();
            const auto* u = (activeUnit >= 0) ? gameState().getUnit(activeUnit) : nullptr;
            const bool hasActiveUnit = (u != nullptr && u->type != 0xFF);

            int clickedTileX = 0;
            int clickedTileY = 0;
            const bool hitMap = _mapViewport.screenPointToMapTile(event.button.x, event.button.y, clickedTileX, clickedTileY);

            if (hasActiveUnit && hitMap) {
                _dragArmed = true;
                _dragActive = false;
                _dragMouseDownTime = SDL_GetTicks();
                _dragMouseDownX = event.button.x;
                _dragMouseDownY = event.button.y;
                _dragMouseDownTileX = clickedTileX;
                _dragMouseDownTileY = clickedTileY;
                return ScreenResult::Continue;
            }

            const int humanNation = gameState().getHumanPlayerIndex();
            if (hitMap && humanNation >= 0) {
                // 1. If clicked on map tile containing a player's colony, open ColonyScreen
                const auto& colonies = gameState().getColonies();
                for (int i = 0; i < static_cast<int>(colonies.size()); ++i) {
                    if (colonies[i].x == clickedTileX && colonies[i].y == clickedTileY &&
                        colonies[i].nation == static_cast<uint8_t>(humanNation)) {
                        openColonyScreen(i);
                        return ScreenResult::Continue;
                    }
                }

                // 2. If clicked on cell where multiple player units are, pop up unit selection dialog
                const auto playerUnits = getPlayerUnitsAtTile(gameState(), humanNation, clickedTileX, clickedTileY);
                if (playerUnits.size() > 1) {
                    _mapViewport.setSelectedTile(clickedTileX, clickedTileY);
                    openTileUnitSelectionDialog(clickedTileX, clickedTileY, playerUnits);
                    return ScreenResult::Continue;
                }
            }

            _mapViewport.handleMouseClick(event.button.x, event.button.y);

            // 2. If clicked on side panel settlement area when a player's colony is selected
            if (humanNation >= 0 && _sidePanel.isPointInSettlementArea(event.button.x, event.button.y)) {
                SDL_Point selTile = _mapViewport.getSelectedTile();
                const auto& colonies = gameState().getColonies();
                for (int i = 0; i < static_cast<int>(colonies.size()); ++i) {
                    if (colonies[i].x == selTile.x && colonies[i].y == selTile.y &&
                        colonies[i].nation == static_cast<uint8_t>(humanNation)) {
                        openColonyScreen(i);
                        return ScreenResult::Continue;
                    }
                }
            }

            return ScreenResult::Continue;
        }
        if (event.button.button == SDL_BUTTON_RIGHT) {
            if (_dragActive && _defaultCursor) {
                SDL_SetCursor(_defaultCursor);
            }
            _dragActive = false;
            _dragArmed = false;
            _mapViewport.handleRightClick(event.button.x, event.button.y);
            return ScreenResult::Continue;
        }
    }

    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT && isLocalTurn()) {
        if (_dragActive) {
            if (_defaultCursor) {
                SDL_SetCursor(_defaultCursor);
            }
            _dragActive = false;
            _dragArmed = false;

            int targetX = 0;
            int targetY = 0;
            if (_mapViewport.screenPointToMapTile(event.button.x, event.button.y, targetX, targetY)) {
                executeDragMove(targetX, targetY);
            }
            return ScreenResult::Continue;
        } else if (_dragArmed) {
            _dragArmed = false;

            int clickedTileX = 0;
            int clickedTileY = 0;
            const bool hitMap = _mapViewport.screenPointToMapTile(event.button.x, event.button.y, clickedTileX, clickedTileY);

            const int humanNation = gameState().getHumanPlayerIndex();
            if (hitMap && humanNation >= 0) {
                const auto& colonies = gameState().getColonies();
                for (int i = 0; i < static_cast<int>(colonies.size()); ++i) {
                    if (colonies[i].x == clickedTileX && colonies[i].y == clickedTileY &&
                        colonies[i].nation == static_cast<uint8_t>(humanNation)) {
                        openColonyScreen(i);
                        return ScreenResult::Continue;
                    }
                }

                // If clicked on cell where multiple player units are, pop up unit selection dialog
                const auto playerUnits = getPlayerUnitsAtTile(gameState(), humanNation, clickedTileX, clickedTileY);
                if (playerUnits.size() > 1) {
                    _mapViewport.setSelectedTile(clickedTileX, clickedTileY);
                    openTileUnitSelectionDialog(clickedTileX, clickedTileY, playerUnits);
                    return ScreenResult::Continue;
                }
            }

            _mapViewport.handleMouseClick(event.button.x, event.button.y);
            return ScreenResult::Continue;
        }
    }

    if (event.type != SDL_KEYDOWN) {
        return ScreenResult::Continue;
    }

    if (isUnitMoveAnimating()) {
        return ScreenResult::Continue;
    }

    auto moveActiveUnitStep = [this](int dx, int dy) -> bool {
        if (isUnitMoveAnimating()) {
            return false;
        }
        const int activeUnit = gameState().getActiveUnitIndex();
        if (activeUnit >= 0 && getGameData()) {
            const auto* u = gameState().getUnit(activeUnit);
            if (u && MovementSystem::hasMovesRemaining(*getGameData(), *u)) {
                const int targetX = u->x + dx;
                const int targetY = u->y + dy;
                if (targetX >= 0 && targetX < Colonize::MAP_WIDTH &&
                    targetY >= 0 && targetY < Colonize::MAP_HEIGHT) {
                    const CombatIntent intent = CombatSystem::checkCombatIntent(gameState(), *getGameData(), activeUnit, targetX, targetY);
                    if (intent.status == CombatIntentStatus::PeaceTreatyPrompt) {
                        promptPeaceTreatyDialog(activeUnit, targetX, targetY, intent);
                        return true;
                    }
                    if (intent.status == CombatIntentStatus::IndianAttackPrompt) {
                        promptIndianAttackDialog(activeUnit, targetX, targetY, intent);
                        return true;
                    }
                    if (intent.status == CombatIntentStatus::AttackHostileUnit ||
                        intent.status == CombatIntentStatus::AttackHostileColony ||
                        intent.status == CombatIntentStatus::AttackHostileVillage) {
                        executeCombatEncounter(activeUnit, targetX, targetY, intent);
                        return true;
                    }
                    if (intent.status == CombatIntentStatus::InvalidPrivateer) {
                        openDialogByName("SHIPCOMBAT");
                        return true;
                    }

                    if (MovementSystem::canTraverse(gameState(), *getGameData(), *u, targetX, targetY)) {
                        startUnitMoveAnimation(activeUnit, u->x, u->y, targetX, targetY, {}, false);
                        return true;
                    } else if (MovementSystem::isNavalUnit(*getGameData(), u->type) &&
                               !MovementSystem::isWaterTile(gameState(), targetX, targetY)) {
                        auto contained = MovementSystem::getContainedUnits(gameState(), *getGameData(), activeUnit);
                        if (!contained.empty() && MovementSystem::canMakeLandfallAt(gameState(), targetX, targetY, u->owner)) {
                            promptLandfallDialog(activeUnit, targetX, targetY);
                            return true;
                        }
                    }
                }
            }
        }
        return false;
    };

    switch (event.key.keysym.sym) {
        case SDLK_ESCAPE:
            openExitToDosDialog();
            break;
        case SDLK_e:
            dispatch(Action::fromShortcut(ActionId::OpenEuropeScreen));
            break;
        case SDLK_KP_8:
            moveActiveUnitStep(0, -1);
            break;
        case SDLK_KP_2:
            moveActiveUnitStep(0, 1);
            break;
        case SDLK_KP_4:
            moveActiveUnitStep(-1, 0);
            break;
        case SDLK_KP_6:
            moveActiveUnitStep(1, 0);
            break;
        case SDLK_KP_7:
            moveActiveUnitStep(-1, -1);
            break;
        case SDLK_KP_9:
            moveActiveUnitStep(1, -1);
            break;
        case SDLK_KP_1:
            moveActiveUnitStep(-1, 1);
            break;
        case SDLK_KP_3:
            moveActiveUnitStep(1, 1);
            break;
        case SDLK_LEFT:
            if (!moveActiveUnitStep(-1, 0)) {
                _mapViewport.nudgeScroll(-32, 0);
            }
            break;
        case SDLK_a:
            _mapViewport.nudgeScroll(-32, 0);
            break;
        case SDLK_RIGHT:
            if (!moveActiveUnitStep(1, 0)) {
                _mapViewport.nudgeScroll(32, 0);
            }
            break;
        case SDLK_UP:
            if (!moveActiveUnitStep(0, -1)) {
                _mapViewport.nudgeScroll(0, -32);
            }
            break;
        case SDLK_w:
            _mapViewport.nudgeScroll(0, -32);
            break;
        case SDLK_DOWN:
            if (!moveActiveUnitStep(0, 1)) {
                _mapViewport.nudgeScroll(0, 32);
            }
            break;
        case SDLK_SPACE:
            dispatch(Action::fromShortcut(ActionId::WaitForNextUnit));
            break;
        case SDLK_s:
            if (gameState().getActiveUnitIndex() >= 0) {
                dispatch(Action::fromShortcut(ActionId::SentryActiveUnit));
            } else {
                _mapViewport.nudgeScroll(0, 32);
            }
            break;
        case SDLK_f:
            if (gameState().getActiveUnitIndex() >= 0) {
                dispatch(Action::fromShortcut(ActionId::FortifyActiveUnit));
            } else {
                dispatch(Action::fromShortcut(ActionId::FocusNextMovableUnit));
            }
            break;
        case SDLK_r:
            dispatch(Action::fromShortcut(ActionId::BuildRoad));
            break;
        case SDLK_p: {
            const int active = gameState().getActiveUnitIndex();
            const auto* u = (active >= 0) ? gameState().getUnit(active) : nullptr;
            if (u && u->type == static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
                if (UnitActionSystem::canClearForest(gameState(), u->x, u->y)) {
                    dispatch(Action::fromShortcut(ActionId::ClearForest));
                } else if (UnitActionSystem::canPlowField(gameState(), u->x, u->y)) {
                    dispatch(Action::fromShortcut(ActionId::PlowFields));
                }
            }
            break;
        }
        case SDLK_d:
            if ((event.key.keysym.mod & KMOD_SHIFT) || gameState().getActiveUnitIndex() >= 0) {
                openSureDisbandDialog();
            } else {
                _mapViewport.nudgeScroll(32, 0);
            }
            break;
        case SDLK_b:
            openBuildColonyDialog();
            break;
        case SDLK_F1: {
            if (event.key.keysym.mod & KMOD_SHIFT) {
                openRuntimeToolsDialog();
            } else {
                SDL_Point selTile = _mapViewport.getSelectedTile();
                pushScreen(std::make_unique<TerrainInfoScreen>(gameState(), getGameData().get(), selTile.x, selTile.y));
            }
            break;
        }
        case SDLK_F2:
            pushScreen(std::make_unique<ReligiousAdviserScreen>(
                gameState(), getGameData().get(),
                [this](int colIdx) { openColonyScreen(colIdx); }
            ));
            break;
        case SDLK_F3:
            pushScreen(std::make_unique<CongressScreen>(gameState(), getGameData().get()));
            break;
        case SDLK_F4:
            pushScreen(std::make_unique<LaborAdviserScreen>(
                gameState(),
                getGameData().get(),
                [this](int colonyIdx) {
                    openColonyScreen(colonyIdx);
                },
                [this](int unitIdx) {
                    if (unitIdx >= 0 && unitIdx < static_cast<int>(gameState().getUnits().size())) {
                        const auto& u = gameState().getUnits()[unitIdx];
                        _mapViewport.centerOnTile(u.x, u.y);
                        gameState().setActiveUnitIndex(unitIdx);
                    }
                }
            ));
            break;
        case SDLK_F5:
            pushScreen(std::make_unique<EconomicAdviserScreen>(gameState(), getGameData().get()));
            break;
        case SDLK_F6:
            pushScreen(std::make_unique<ColonyAdviserScreen>(
                gameState(), getGameData().get(),
                [this](int colIdx) { openColonyScreen(colIdx); }
            ));
            break;
        case SDLK_F7:
            pushScreen(std::make_unique<NavalAdviserScreen>(
                gameState(), getGameData().get(),
                [this](int unitIdx) {
                    if (unitIdx >= 0 && unitIdx < static_cast<int>(gameState().getUnits().size())) {
                        const auto& u = gameState().getUnits()[unitIdx];
                        _mapViewport.centerOnTile(u.x, u.y);
                        gameState().setActiveUnitIndex(unitIdx);
                    }
                },
                [this]() { pushScreen(std::make_unique<EuropeScreen>(&gameState())); }
            ));
            break;
        case SDLK_F8:
            pushScreen(std::make_unique<ForeignAffairsScreen>(gameState(), getGameData().get()));
            break;
        case SDLK_F9:
            pushScreen(std::make_unique<IndianAdviserScreen>(gameState(), getGameData().get()));
            break;
        case SDLK_F10:
            pushScreen(std::make_unique<ScoreScreen>(gameState(), getGameData().get()));
            break;
        case SDLK_F12:
            openRuntimeToolsDialog();
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
        case SDLK_c: {
            const int humanNation = gameState().getHumanPlayerIndex();
            if (humanNation >= 0) {
                SDL_Point selTile = _mapViewport.getSelectedTile();
                const auto& colonies = gameState().getColonies();
                for (int i = 0; i < static_cast<int>(colonies.size()); ++i) {
                    if (colonies[i].x == selTile.x && colonies[i].y == selTile.y &&
                        colonies[i].nation == static_cast<uint8_t>(humanNation)) {
                        openColonyScreen(i);
                        return ScreenResult::Continue;
                    }
                }
            }
            break;
        }
        default:
            break;
    }

    updateMenuItemState();
    return ScreenResult::Continue;
}

ScreenResult GameScreen::update(float deltaTime) {
    if (auto* assetManager = getAssetManager()) {
        assetManager->updateWaterColorCycle(deltaTime, gameState().isWaterColorCyclingEnabled());
    }

    if (_activeDialog || _menu.isOpen()) {
        return ScreenResult::Continue;
    }

    if (isUnitMoveAnimating()) {
        updateUnitMoveAnimation(deltaTime);
    } else if (gameState().hasPendingNewWorldDiscovery()) {
        triggerNewWorldDiscovery();
        return ScreenResult::Continue;
    }

    if (_dragArmed && !_dragActive) {
        if (SDL_GetTicks() - _dragMouseDownTime >= 150) {
            _dragActive = true;
            if (_dragMoveCursor) {
                SDL_SetCursor(_dragMoveCursor);
            }
        }
    }

    _mapViewport.updateAutoScroll(deltaTime);

    return ScreenResult::Continue;
}

void GameScreen::render(SDL_Renderer* renderer) {
    Screen::render(renderer);

    int screenWidth = 320;
    int screenHeight = 200;
    getScreenSize(screenWidth, screenHeight);
    _mapViewport.render(renderer);
    _sidePanel.render(renderer);
    _menu.render(renderer);

    if (_activeDialog && _activeDialog->getName() == "COMBAT ANALYSIS") {
        renderCombatAnalysisDialog(renderer, *_activeDialog);
    } else {
        renderModalDialog(renderer, _activeDialog.get());
    }
}

bool GameScreen::isLocalTurn() const {
    return true;
}

SDL_Point GameScreen::getFocusTile() const {
    return _mapViewport.getSelectedTile();
}

void GameScreen::pushStubScreen(const std::string& title) {
    pushScreen(std::make_unique<StubScreen>(title));
}

void GameScreen::openColonyScreen(int colonyIndex, int initialViewMode, std::function<void()> onClose, int initialSelectedUnit) {
    if (!_gameState) return;
    pushScreen(std::make_unique<ColonyScreen>(_gameState.get(), colonyIndex, initialViewMode, std::move(onClose), initialSelectedUnit));
}

void GameScreen::dispatch(const Action& action) {
    reduce(action);
}

void GameScreen::reduce(const Action& action) {
    switch (action.id) {
        case ActionId::OpenGameOptionsDialog: openGameOptionsDialog(); break;
        case ActionId::OpenColonyReportOptionsDialog: openColonyReportOptionsDialog(); break;
        case ActionId::OpenSoundOptionsDialog: openSoundOptionsDialog(); break;
        case ActionId::OpenPickMusicDialog: openPickMusicDialog(); break;
        case ActionId::OpenSaveGameDialog: openSaveGameDialog(); break;
        case ActionId::OpenLoadGameDialog: openLoadGameDialog(); break;
        case ActionId::DeclareIndependence: openDeclareDialog(); break;
        case ActionId::OpenRetireDialog: openRetireDialog(); break;
        case ActionId::OpenExitToDosDialog: openExitToDosDialog(); break;
        case ActionId::OpenFindColonyDialog: openFindColonyDialog(); break;
        case ActionId::OpenBuildColonyDialog: openBuildColonyDialog(); break;
        case ActionId::OpenSailToPortDialog: openSailToPortDialog(); break;
        case ActionId::OpenTravelPlaceDialog: openTravelPlaceDialog(); break;
        case ActionId::OpenTradeStartDialog: openTradeStartDialog(); break;
        case ActionId::OpenTradeSelectDialog: openTradeSelectDialog(); break;
        case ActionId::OpenTradeDeleteDialog: openTradeDeleteDialog(); break;
        case ActionId::OpenSureDisbandDialog: openSureDisbandDialog(); break;
        case ActionId::ZoomIn:
            _mapViewport.changeZoomLevel(gameState().getZoomLevel() - 1, -1, -1);
            break;
        case ActionId::ZoomOut:
            _mapViewport.changeZoomLevel(gameState().getZoomLevel() + 1, -1, -1);
            break;
        case ActionId::SetZoom120x96:
            _mapViewport.changeZoomLevel(3, -1, -1);
            break;
        case ActionId::SetZoom60x48:
            _mapViewport.changeZoomLevel(2, -1, -1);
            break;
        case ActionId::SetZoom30x24:
            _mapViewport.changeZoomLevel(1, -1, -1);
            break;
        case ActionId::SetZoom15x12:
            _mapViewport.changeZoomLevel(0, -1, -1);
            break;
        case ActionId::ToggleHiddenTerrain:
            _mapViewport.toggleHiddenTerrain();
            break;
        case ActionId::CenterView:
            _mapViewport.centerOnSelectedTile();
            break;
        case ActionId::FocusNextMovableUnit: {
            focusNextMovableUnit();
            break;
        }
        case ActionId::WaitForNextUnit: {
            focusNextMovableUnit();
            break;
        }
        case ActionId::FortifyActiveUnit: {
            const int active = gameState().getActiveUnitIndex();
            if (active >= 0) {
                if (UnitActionSystem::setUnitOrder(gameState(), active, UnitActionSystem::kOrderFortify)) {
                    focusNextMovableUnit();
                }
            }
            break;
        }
        case ActionId::SentryActiveUnit: {
            const int active = gameState().getActiveUnitIndex();
            if (active >= 0) {
                if (UnitActionSystem::setUnitOrder(gameState(), active, UnitActionSystem::kOrderSentry)) {
                    focusNextMovableUnit();
                }
            }
            break;
        }
        case ActionId::BuildRoad: {
            const int active = gameState().getActiveUnitIndex();
            if (active >= 0) {
                if (UnitActionSystem::setUnitOrder(gameState(), active, UnitActionSystem::kOrderBuildRoad)) {
                    focusNextMovableUnit();
                }
            }
            break;
        }
        case ActionId::ClearForest: {
            const int active = gameState().getActiveUnitIndex();
            if (active >= 0) {
                const auto* u = gameState().getUnit(active);
                if (u && UnitActionSystem::canClearForest(gameState(), u->x, u->y)) {
                    if (UnitActionSystem::setUnitOrder(gameState(), active, UnitActionSystem::kOrderClearPlow)) {
                        focusNextMovableUnit();
                    }
                }
            }
            break;
        }
        case ActionId::PlowFields: {
            const int active = gameState().getActiveUnitIndex();
            if (active >= 0) {
                const auto* u = gameState().getUnit(active);
                if (u && UnitActionSystem::canPlowField(gameState(), u->x, u->y)) {
                    if (UnitActionSystem::setUnitOrder(gameState(), active, UnitActionSystem::kOrderClearPlow)) {
                        focusNextMovableUnit();
                    }
                }
            }
            break;
        }
        case ActionId::ViewPieces:
            std::cout << "View pieces" << std::endl;
            break;
        case ActionId::OpenEuropeScreen:
            pushScreen(std::make_unique<EuropeScreen>(&gameState()));
            break;
        case ActionId::ReturnToEurope: {
            const int active = gameState().getActiveUnitIndex();
            if (active >= 0 && getGameData()) {
                const auto* u = gameState().getUnit(active);
                if (u && MovementSystem::isNavalUnit(*getGameData(), u->type) &&
                    MovementSystem::isSeaLane(gameState(), u->x, u->y)) {
                    promptSailHomeDialog(active);
                }
            }
            break;
        }
        case ActionId::OpenTerrainInfoScreen: {
            SDL_Point selTile = _mapViewport.getSelectedTile();
            pushScreen(std::make_unique<TerrainInfoScreen>(gameState(), getGameData().get(), selTile.x, selTile.y));
            break;
        }
        case ActionId::OpenReligiousAdviserScreen:
            pushScreen(std::make_unique<ReligiousAdviserScreen>(
                gameState(), getGameData().get(),
                [this](int colIdx) { openColonyScreen(colIdx); }
            ));
            break;
        case ActionId::OpenCongressScreen:
            pushScreen(std::make_unique<CongressScreen>(gameState(), getGameData().get()));
            break;
        case ActionId::OpenLaborAdviserScreen:
            pushScreen(std::make_unique<LaborAdviserScreen>(
                gameState(),
                getGameData().get(),
                [this](int colonyIdx) {
                    openColonyScreen(colonyIdx);
                },
                [this](int unitIdx) {
                    if (unitIdx >= 0 && unitIdx < static_cast<int>(gameState().getUnits().size())) {
                        const auto& u = gameState().getUnits()[unitIdx];
                        _mapViewport.centerOnTile(u.x, u.y);
                        gameState().setActiveUnitIndex(unitIdx);
                    }
                }
            ));
            break;
        case ActionId::OpenEconomicAdviserScreen:
            pushScreen(std::make_unique<EconomicAdviserScreen>(gameState(), getGameData().get()));
            break;
        case ActionId::OpenColonyAdviserScreen:
            pushScreen(std::make_unique<ColonyAdviserScreen>(
                gameState(), getGameData().get(),
                [this](int colIdx) { openColonyScreen(colIdx); }
            ));
            break;
        case ActionId::OpenNavalAdviserScreen:
            pushScreen(std::make_unique<NavalAdviserScreen>(
                gameState(), getGameData().get(),
                [this](int unitIdx) {
                    if (unitIdx >= 0 && unitIdx < static_cast<int>(gameState().getUnits().size())) {
                        const auto& u = gameState().getUnits()[unitIdx];
                        _mapViewport.centerOnTile(u.x, u.y);
                        gameState().setActiveUnitIndex(unitIdx);
                    }
                },
                [this]() { pushScreen(std::make_unique<EuropeScreen>(&gameState())); }
            ));
            break;
        case ActionId::OpenForeignAffairsScreen:
            pushScreen(std::make_unique<ForeignAffairsScreen>(gameState(), getGameData().get()));
            break;
        case ActionId::OpenIndianAdviserScreen:
            pushScreen(std::make_unique<IndianAdviserScreen>(gameState(), getGameData().get()));
            break;
        case ActionId::OpenScoreScreen:
            pushScreen(std::make_unique<ScoreScreen>(gameState(), getGameData().get()));
            break;
        case ActionId::CheatCreateUnit: pushStubScreen("Create Unit"); break;
        case ActionId::CheatDebugInfoFlags: pushStubScreen("Debug Info Flags"); break;
        case ActionId::CheatSetHumanPlayer: pushStubScreen("Set Human Player"); break;
        case ActionId::CheatKillIndians: pushStubScreen("Kill Indians"); break;
        case ActionId::CheatAdvanceRevolutionStatus: pushStubScreen("Advance Revolution Status"); break;
        case ActionId::CheatSoundTest: pushStubScreen("Sound Test"); break;
        case ActionId::CheatMemoryCheck: pushStubScreen("Memory Check"); break;
        case ActionId::CheatShowStrategy: pushStubScreen("Show Strategy"); break;
        case ActionId::CheatShowColonySites: pushStubScreen("Show Colony Sites"); break;
        case ActionId::CheatTestRoutine: pushStubScreen("Test Routine"); break;
        case ActionId::OpenCargoPediaScreen:
            pushScreen(std::make_unique<ColonizopediaScreen>(gameState(), getGameData().get(), ColonizopediaCategory::Cargo));
            break;
        case ActionId::OpenUnitPediaScreen:
            pushScreen(std::make_unique<ColonizopediaScreen>(gameState(), getGameData().get(), ColonizopediaCategory::Units));
            break;
        case ActionId::OpenTerrainPediaScreen:
            pushScreen(std::make_unique<ColonizopediaScreen>(gameState(), getGameData().get(), ColonizopediaCategory::Terrain));
            break;
        case ActionId::OpenSkillPediaScreen:
            pushScreen(std::make_unique<ColonizopediaScreen>(gameState(), getGameData().get(), ColonizopediaCategory::Skills));
            break;
        case ActionId::OpenBuildingPediaScreen:
            pushScreen(std::make_unique<ColonizopediaScreen>(gameState(), getGameData().get(), ColonizopediaCategory::Buildings));
            break;
        case ActionId::OpenFatherPediaScreen:
            pushScreen(std::make_unique<ColonizopediaScreen>(gameState(), getGameData().get(), ColonizopediaCategory::FoundingFathers));
            break;
        case ActionId::OpenMiscPediaScreen:
            pushScreen(std::make_unique<ColonizopediaScreen>(gameState(), getGameData().get(), ColonizopediaCategory::Concepts));
            break;
        case ActionId::OpenCompletePediaScreen:
            pushScreen(std::make_unique<ColonizopediaScreen>(gameState(), getGameData().get(), ColonizopediaCategory::Complete));
            break;
        case ActionId::CheatRevealMap: {
            const int humanNation = gameState().getHumanPlayerIndex();
            if (humanNation >= 0) {
                const uint8_t mask = static_cast<uint8_t>(1 << humanNation);
                for (int ty = 0; ty < Colonize::MAP_HEIGHT; ++ty) {
                    for (int tx = 0; tx < Colonize::MAP_WIDTH; ++tx) {
                        auto t2 = gameState().getTile(2, tx, ty);
                        t2.full |= mask;
                        gameState().setTile(2, tx, ty, t2);
                    }
                }
                _mapViewport.markMapDirty();
            }
            break;
        }
        case ActionId::EndTurn:
            endTurn();
            break;
        default:
            std::cout << "Action not yet implemented: " << static_cast<int>(action.id) << std::endl;
            break;
    }
}

GameState& GameScreen::gameState() {
    assert(_gameState && "GameScreen requires a valid GameState");
    return *_gameState;
}

const GameState& GameScreen::gameState() const {
    assert(_gameState && "GameScreen requires a valid GameState");
    return *_gameState;
}

void GameScreen::updateMenuItemState() {
}

void GameScreen::openRuntimeToolsDialog() {
    if (!getDialogManager()) {
        return;
    }

    DialogSpec spec;
    spec.name = "RUNTIME_TOOLS";
    spec.label = "Runtime Tools";
    spec.x = 84;
    spec.y = 56;
    spec.width = 152;
    spec.lines = {
        "^Runtime Tools",
        "Press an option or Esc to close.",
    };
    spec.options = {
        {"~T Toggle Hidden Terrain"},
        {"~C Close"},
    };
    spec.defaultOption = 1;
    spec.smallFont = true;
    spec.optionActivatedCallback = [this](Dialog&, int optionIndex) {
        if (optionIndex == 0) {
            _mapViewport.toggleHiddenTerrain();
            updateMenuItemState();
        }
    };

    _activeDialog = getDialogManager()->createDialog(spec);
}

void GameScreen::initCursors() {
    if (_dragMoveCursor) {
        return;
    }
    _defaultCursor = SDL_GetDefaultCursor();

    if (!getAssetManager() || !getPalette()) {
        return;
    }

    auto cursorSheet = getAssetManager()->loadSpriteSheet("CURSOR.SS");
    if (!cursorSheet || !cursorSheet->data || cursorSheet->data->getSpriteCount() < 2) {
        return;
    }

    const auto& sprite = cursorSheet->data->getSprite(1);
    const int width = sprite.getWidth();
    const int height = sprite.getHeight();
    if (width <= 0 || height <= 0) {
        return;
    }

    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_RGBA32);
    if (!surface) {
        return;
    }

    const auto& pixels = sprite.getPixels();
    uint32_t* dst = static_cast<uint32_t*>(surface->pixels);
    const auto& pal = *getPalette();

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint8_t colorIdx = pixels[y * width + x];
            if (colorIdx == 0xFF) {
                dst[y * (surface->pitch / 4) + x] = 0;
            } else {
                const auto c = pal.getColor(colorIdx);
                dst[y * (surface->pitch / 4) + x] = SDL_MapRGBA(surface->format, c.r, c.g, c.b, 255);
            }
        }
    }

    _dragMoveCursor = SDL_CreateColorCursor(surface, 0, 0);
    SDL_FreeSurface(surface);
}

void GameScreen::cleanupCursors() {
    if (_dragActive && _defaultCursor) {
        SDL_SetCursor(_defaultCursor);
    }
    _dragActive = false;
    _dragArmed = false;

    if (_dragMoveCursor) {
        SDL_FreeCursor(_dragMoveCursor);
        _dragMoveCursor = nullptr;
    }
}

void GameScreen::executeDragMove(int targetX, int targetY) {
    if (isUnitMoveAnimating()) {
        return;
    }
    const int activeUnit = gameState().getActiveUnitIndex();
    if (activeUnit < 0 || !getGameData()) {
        return;
    }
    auto* u = gameState().getUnit(activeUnit);
    if (!u || u->type == 0xFF) {
        return;
    }
    if (u->x == targetX && u->y == targetY) {
        return;
    }

    const bool isNaval = MovementSystem::isNavalUnit(*getGameData(), u->type);
    const bool targetIsLand = !MovementSystem::isWaterTile(gameState(), targetX, targetY);
    auto contained = isNaval ? MovementSystem::getContainedUnits(gameState(), *getGameData(), activeUnit) : std::vector<int>{};

    if (isNaval && targetIsLand && !contained.empty() && MovementSystem::canMakeLandfallAt(gameState(), targetX, targetY, u->owner)) {
        if (std::abs(static_cast<int>(u->x) - targetX) <= 1 &&
            std::abs(static_cast<int>(u->y) - targetY) <= 1) {
            promptLandfallDialog(activeUnit, targetX, targetY);
            return;
        }

        auto path = MovementSystem::findPathToAdjacentWater(gameState(), *getGameData(), *u, targetX, targetY);
        if (path.empty()) {
            return;
        }

        const auto dest = path.back();
        u->order = UnitActionSystem::kOrderGoTo;
        u->setGotoTarget(static_cast<uint8_t>(dest.x), static_cast<uint8_t>(dest.y));

        const auto firstStep = path.front();
        std::vector<SDL_Point> remainingSteps(path.begin() + 1, path.end());

        startUnitMoveAnimation(activeUnit, u->x, u->y, firstStep.x, firstStep.y,
                               remainingSteps, true, dest.x, dest.y, true, targetX, targetY);
        return;
    }

    // Reachability check
    auto path = MovementSystem::findPath(gameState(), *getGameData(), *u, targetX, targetY);
    if (path.empty()) {
        return;
    }

    // Set multi-turn movement order
    u->order = UnitActionSystem::kOrderGoTo;
    u->setGotoTarget(static_cast<uint8_t>(targetX), static_cast<uint8_t>(targetY));

    // First step
    const auto firstStep = path.front();
    std::vector<SDL_Point> remainingSteps(path.begin() + 1, path.end());

    startUnitMoveAnimation(activeUnit, u->x, u->y, firstStep.x, firstStep.y,
                           remainingSteps, true, targetX, targetY);
}

void GameScreen::startUnitMoveAnimation(int unitIndex, int fromX, int fromY, int toX, int toY,
                                        const std::vector<SDL_Point>& remainingSteps, bool isGoTo,
                                        int gotoTargetX, int gotoTargetY,
                                        bool isLandfall, int landfallTargetX, int landfallTargetY) {
    _moveAnim.unitIndex = unitIndex;
    _moveAnim.fromX = fromX;
    _moveAnim.fromY = fromY;
    _moveAnim.toX = toX;
    _moveAnim.toY = toY;
    _moveAnim.elapsed = 0.0f;
    const bool fastSlide = gameState().isFastPieceSlideEnabled();
    _moveAnim.translationDuration = getUnitMoveTranslationDurationSec(fastSlide);
    _moveAnim.pauseDuration = kUnitMoveStepPauseDurationSec;
    _moveAnim.remainingSteps = remainingSteps;
    _moveAnim.isGoTo = isGoTo;
    _moveAnim.gotoTargetX = (gotoTargetX >= 0) ? gotoTargetX : toX;
    _moveAnim.gotoTargetY = (gotoTargetY >= 0) ? gotoTargetY : toY;
    _moveAnim.isLandfall = isLandfall;
    _moveAnim.landfallTargetX = landfallTargetX;
    _moveAnim.landfallTargetY = landfallTargetY;
    _moveAnim.phase = UnitMoveAnimation::Phase::Translating;

    // Unit begins translating from current cell; do not advance selection or mark map dirty yet
    _mapViewport.setAnimatingUnit(unitIndex, static_cast<float>(fromX), static_cast<float>(fromY));
}

void GameScreen::updateUnitMoveAnimation(float deltaTime) {
    if (!_moveAnim.isActive() || !getGameData()) {
        return;
    }
    auto* u = gameState().getUnit(_moveAnim.unitIndex);
    if (!u || u->type == 0xFF) {
        finishUnitMoveAnimation();
        return;
    }

    _moveAnim.elapsed += deltaTime;

    if (_moveAnim.phase == UnitMoveAnimation::Phase::Translating) {
        if (_moveAnim.elapsed < _moveAnim.translationDuration) {
            // Smoothly interpolate position at full 60 FPS without rebuilding static map texture
            const float curX = _moveAnim.getCurrentTileX();
            const float curY = _moveAnim.getCurrentTileY();
            _mapViewport.setAnimatingUnit(_moveAnim.unitIndex, curX, curY);
        } else {
            // Arrived at destination tile: execute move and reveal tiles
            auto res = MovementSystem::executeMove(gameState(), *getGameData(),
                                                  _moveAnim.unitIndex, _moveAnim.toX, _moveAnim.toY);

            if (res.status == MoveResultStatus::Success ||
                res.status == MoveResultStatus::Boarded ||
                res.status == MoveResultStatus::Disembarked ||
                res.status == MoveResultStatus::EnteredIndianVillage ||
                res.status == MoveResultStatus::LostCityDiscovered) {

                _mapViewport.setSelectedTile(_moveAnim.toX, _moveAnim.toY);
                _mapViewport.centerOnSelectedTile();

                // Pause for 200ms now that unit has reached the next cell
                _moveAnim.phase = UnitMoveAnimation::Phase::Pausing;
                _moveAnim.elapsed = 0.0f;
                _mapViewport.setAnimatingUnit(_moveAnim.unitIndex,
                                              static_cast<float>(_moveAnim.toX),
                                              static_cast<float>(_moveAnim.toY));
                _mapViewport.markMapDirty();

                if (res.wasBombarded && res.bombardResult.has_value()) {
                    _moveAnim.pendingBombardment = true;
                    _moveAnim.pendingBombardResult = *res.bombardResult;
                    _moveAnim.remainingSteps.clear();
                }

                if (res.status == MoveResultStatus::Boarded ||
                    res.status == MoveResultStatus::EnteredIndianVillage ||
                    res.status == MoveResultStatus::LostCityDiscovered ||
                    res.reachedHighSeas) {
                    _moveAnim.remainingSteps.clear();
                }

                if (res.status == MoveResultStatus::EnteredIndianVillage) {
                    _moveAnim.pendingVillageIndex = res.villageIndex;
                    _moveAnim.villageUnitIndex = _moveAnim.unitIndex;
                    const auto* u = gameState().getUnit(_moveAnim.unitIndex);
                    if (u) {
                        _moveAnim.toX = u->x;
                        _moveAnim.toY = u->y;
                        _mapViewport.setSelectedTile(u->x, u->y);
                        _mapViewport.setAnimatingUnit(_moveAnim.unitIndex,
                                                      static_cast<float>(u->x),
                                                      static_cast<float>(u->y));
                    }
                }
                if (res.status == MoveResultStatus::LostCityDiscovered) {
                    _moveAnim.pendingRumor = res.rumor;
                }
                if (res.reachedHighSeas) {
                    _moveAnim.pendingSailHome = true;
                    _moveAnim.sailHomeUnitIndex = _moveAnim.unitIndex;
                }
                if (res.enteredColonyIndex >= 0) {
                    auto* mu = gameState().getUnit(_moveAnim.unitIndex);
                    if (mu && mu->type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) {
                        const auto& col = gameState().getColonies()[res.enteredColonyIndex];
                        if (Colony::isCoastal(col, gameState())) {
                            _moveAnim.pendingTreasureUnitIndex = _moveAnim.unitIndex;
                            _moveAnim.pendingTreasureColonyIndex = res.enteredColonyIndex;
                            _moveAnim.remainingSteps.clear();
                        }
                    }
                }
                if (_moveAnim.isLandfall) {
                    if (std::abs(_moveAnim.toX - _moveAnim.landfallTargetX) <= 1 &&
                        std::abs(_moveAnim.toY - _moveAnim.landfallTargetY) <= 1) {
                        _moveAnim.pendingLandfall = true;
                        _moveAnim.landfallUnitIndex = _moveAnim.unitIndex;
                        _moveAnim.remainingSteps.clear();
                    }
                }
            } else if (res.status == MoveResultStatus::DamagedByBombardment) {
                _mapViewport.setSelectedTile(_moveAnim.toX, _moveAnim.toY);
                _mapViewport.centerOnSelectedTile();
                if (res.wasBombarded && res.bombardResult.has_value()) {
                    _moveAnim.pendingBombardment = true;
                    _moveAnim.pendingBombardResult = *res.bombardResult;
                }
                _moveAnim.remainingSteps.clear();
                finishUnitMoveAnimation();
            } else {
                _moveAnim.remainingSteps.clear();
                finishUnitMoveAnimation();
            }
        }
    } else if (_moveAnim.phase == UnitMoveAnimation::Phase::Pausing) {
        if (_moveAnim.elapsed < _moveAnim.pauseDuration) {
            _mapViewport.setAnimatingUnit(_moveAnim.unitIndex,
                                          static_cast<float>(_moveAnim.toX),
                                          static_cast<float>(_moveAnim.toY));
        } else {
            // Pause completed at reached cell: check for next step in path
            u = gameState().getUnit(_moveAnim.unitIndex);
            if (u && MovementSystem::hasMovesRemaining(*getGameData(), *u) && !_moveAnim.remainingSteps.empty()) {
                SDL_Point nextStep = _moveAnim.remainingSteps.front();
                _moveAnim.remainingSteps.erase(_moveAnim.remainingSteps.begin());

                if (MovementSystem::canTraverse(gameState(), *getGameData(), *u, nextStep.x, nextStep.y)) {
                    _moveAnim.fromX = _moveAnim.toX;
                    _moveAnim.fromY = _moveAnim.toY;
                    _moveAnim.toX = nextStep.x;
                    _moveAnim.toY = nextStep.y;
                    _moveAnim.elapsed = 0.0f;
                    const bool fastSlide = gameState().isFastPieceSlideEnabled();
                    _moveAnim.translationDuration = getUnitMoveTranslationDurationSec(fastSlide);
                    _moveAnim.pauseDuration = kUnitMoveStepPauseDurationSec;
                    _moveAnim.phase = UnitMoveAnimation::Phase::Translating;

                    _mapViewport.setAnimatingUnit(_moveAnim.unitIndex,
                                                  static_cast<float>(_moveAnim.fromX),
                                                  static_cast<float>(_moveAnim.fromY));
                    return;
                }
            }

            finishUnitMoveAnimation();
        }
    }
}

void GameScreen::finishUnitMoveAnimation() {
    _mapViewport.clearAnimatingUnit();

    auto rumor = _moveAnim.pendingRumor;
    _moveAnim.pendingRumor = {};
    const int villageIdx = _moveAnim.pendingVillageIndex;
    const int villageUnit = _moveAnim.villageUnitIndex;
    _moveAnim.pendingVillageIndex = -1;
    _moveAnim.villageUnitIndex = -1;
    const bool sailHome = _moveAnim.pendingSailHome;
    const int sailHomeUnit = _moveAnim.sailHomeUnitIndex;
    _moveAnim.pendingSailHome = false;
    _moveAnim.sailHomeUnitIndex = -1;

    const bool landfall = _moveAnim.pendingLandfall;
    const int landfallUnit = _moveAnim.landfallUnitIndex;
    const int landfallTargetX = _moveAnim.landfallTargetX;
    const int landfallTargetY = _moveAnim.landfallTargetY;
    _moveAnim.pendingLandfall = false;
    _moveAnim.landfallUnitIndex = -1;
    _moveAnim.isLandfall = false;
    _moveAnim.landfallTargetX = -1;
    _moveAnim.landfallTargetY = -1;

    const int treasureUnit = _moveAnim.pendingTreasureUnitIndex;
    const int treasureColony = _moveAnim.pendingTreasureColonyIndex;
    _moveAnim.pendingTreasureUnitIndex = -1;
    _moveAnim.pendingTreasureColonyIndex = -1;

    const bool bombarded = _moveAnim.pendingBombardment;
    CombatResult bombardResult = _moveAnim.pendingBombardResult;
    _moveAnim.pendingBombardment = false;
    _moveAnim.pendingBombardResult = {};

    auto* u = (bombarded && bombardResult.defenderLoss == CombatLossType::SunkPrivateer)
        ? nullptr
        : gameState().getUnit(_moveAnim.unitIndex);
    if (u) {
        if (bombarded) {
            if (bombardResult.defenderLoss != CombatLossType::DamagedShip) {
                u->order = UnitActionSystem::kOrderNone;
                u->setGotoTarget(0, 0);
            }
        }

        if (!bombarded) {
            auto optWc = TurnSystem::checkMapExploreMilestones(gameState(), u->x, u->y);
            if (optWc.has_value()) {
                pushScreen(std::make_unique<WoodcutScreen>(*optWc));
            }
        }

        if (landfall) {
            u->order = UnitActionSystem::kOrderNone;
            u->setGotoTarget(0, 0);
        }

        if (!sailHome && !landfall && !bombarded) {
            if (_moveAnim.isGoTo) {
                if (u->x == _moveAnim.gotoTargetX && u->y == _moveAnim.gotoTargetY) {
                    // Reached destination within turn!
                    u->order = UnitActionSystem::kOrderNone;
                    u->setGotoTarget(0, 0);
                    if (!MovementSystem::hasMovesRemaining(*getGameData(), *u)) {
                        focusNextMovableUnit();
                    }
                } else {
                    // Did not reach destination within turn: spend all remaining move points
                    if (u->order == UnitActionSystem::kOrderGoTo) {
                        const int maxSub = MovementSystem::getMaxSubPoints(*getGameData(), u->type);
                        u->moves = static_cast<uint8_t>(maxSub);
                    }
                    focusNextMovableUnit();
                }
            } else {
                // Single-step keyboard move
                if (!MovementSystem::hasMovesRemaining(*getGameData(), *u)) {
                    focusNextMovableUnit();
                }
            }
        }
    } else {
        // Unit vanished or was disbanded
        if (!sailHome && !landfall && !bombarded) {
            focusNextMovableUnit();
        }
    }

    _moveAnim.phase = UnitMoveAnimation::Phase::None;
    _moveAnim.unitIndex = -1;
    _moveAnim.remainingSteps.clear();

    if (bombarded) {
        presentCombatResultDialog(bombardResult);
    } else if (sailHome && sailHomeUnit >= 0) {
        promptSailHomeDialog(sailHomeUnit);
    } else if (landfall && landfallUnit >= 0) {
        promptLandfallDialog(landfallUnit, landfallTargetX, landfallTargetY);
    } else if (villageIdx >= 0 && villageUnit >= 0) {
        promptIndianVillageDialog(villageUnit, villageIdx);
    } else if (treasureUnit >= 0 && treasureColony >= 0) {
        promptKingGalleonTreasureDialog(treasureUnit, treasureColony);
    } else if (rumor.type != RumorOutcomeType::None) {
        presentRumorDialog(rumor);
    } else if (gameState().hasPendingNewWorldDiscovery()) {
        triggerNewWorldDiscovery();
    }
}

void GameScreen::focusNextMovableUnit() {
    const int nextUnit = UnitActionSystem::focusNextMovableUnit(gameState());
    if (nextUnit >= 0) {
        _canAutoEndTurn = true;
        const auto* u = gameState().getUnit(nextUnit);
        if (u) {
            _mapViewport.setSelectedTile(u->x, u->y);
            _mapViewport.centerOnSelectedTile();
        }
    } else {
        if (_canAutoEndTurn) {
            _canAutoEndTurn = false;
            endTurn();
            return;
        }
    }
    _mapViewport.markMapDirty();
}

void GameScreen::endTurn() {
    if (!isLocalTurn()) {
        return;
    }

    finishUnitMoveAnimation();

    if (!getGameData()) {
        gameState().advanceTurn();
        focusNextMovableUnit();
        _mapViewport.markMapDirty();
        updateMenuItemState();
        return;
    }

    TurnExecutionResult result = TurnSystem::advanceTurn(gameState(), *getGameData());

    for (auto wc : result.woodcutEvents) {
        _queuedWoodcuts.push_back(wc);
    }
    for (const auto& alert : result.alerts) {
        _turnAlerts.push_back(alert);
    }

    _canAutoEndTurn = false;
    _processingTurnAlerts = true;
    processNextTurnAlert();
}

void GameScreen::processNextTurnAlert() {
    if (!_queuedWoodcuts.empty()) {
        WoodcutEvent event = _queuedWoodcuts.front();
        _queuedWoodcuts.erase(_queuedWoodcuts.begin());
        pushScreen(std::make_unique<WoodcutScreen>(event, "", "", [this]() {
            processNextTurnAlert();
        }));
        return;
    }

    if (!_turnAlerts.empty()) {
        TurnAlert alert = _turnAlerts.front();
        _turnAlerts.erase(_turnAlerts.begin());
        _currentTurnAlert = alert;

        if (alert.tileX >= 0 && alert.tileY >= 0) {
            _mapViewport.setSelectedTile(alert.tileX, alert.tileY);
            _mapViewport.centerOnSelectedTile();
        }

        std::unique_ptr<Dialog> dlg;
        if (alert.kind == TurnAlertKind::TaxHikeDemand) {
            DialogSpec spec;
            spec.name = "KINGTAX";
            spec.width = 190;
            spec.lines = {
                "\"It is essential that the Crown receive proper recompense for its efforts on your behalf. Therefore we have graciously decided to raise your tax rate by {" + std::to_string(alert.placeholderNumber0) + "%}. The tax rate is now {" + std::to_string(alert.placeholderNumber1) + "%}. If you wish, you may kiss our royal pinky ring.\""
            };

            DialogSpec::Option opt0;
            opt0.text = "Kiss pinky ring.";
            spec.options.push_back(opt0);

            DialogSpec::Option opt1;
            opt1.text = "Hold '" + alert.placeholderString3 + " Party.'";
            spec.options.push_back(opt1);

            spec.optionActivatedCallback = [this, alert](Dialog&, int optionIndex) {
                const auto nation = gameState().getHumanNation();
                if (optionIndex == 0) {
                    gameState().setTaxRate(nation, static_cast<uint8_t>(alert.placeholderNumber1));
                    closeActiveDialog();
                    processNextTurnAlert();
                } else {
                    const int cargoType = alert.targetUnitIndex;
                    int dumpedTons = 100;
                    if (alert.colonyIndex >= 0 && alert.colonyIndex < static_cast<int>(gameState().getColonies().size())) {
                        auto& col = gameState().getColonies()[alert.colonyIndex];
                        int available = col.stock[cargoType];
                        dumpedTons = std::min(100, available > 0 ? available : 100);
                        col.stock[cargoType] = std::max<int16_t>(0, static_cast<int16_t>(col.stock[cargoType] - dumpedTons));
                    }
                    gameState().setCargoBoycotted(nation, static_cast<Colonize::CargoType>(cargoType), true);

                    if (getSoundManager()) {
                        getSoundManager()->playSound(Colonize::SoundId::GoodsBoycottTeaParty);
                    }

                    DialogSpec teaSpec;
                    teaSpec.name = "TEAPARTY";
                    teaSpec.width = 220;
                    teaSpec.lines = {
                        "{" + alert.placeholderString3 + " Party}!  Sons of Liberty throw {" + std::to_string(dumpedTons) + "} tons of " + alert.placeholderString0 + " into the sea at " + alert.placeholderString1 + "!  Colonists refuse to pay new tax.  Parliament announces boycott of " + alert.placeholderString0 + ".  " + alert.placeholderString0 + " cannot be traded in " + alert.placeholderString2 + " until boycott is lifted."
                    };
                    DialogSpec::Option okOpt;
                    okOpt.text = "~OK";
                    teaSpec.options.push_back(okOpt);
                    teaSpec.optionActivatedCallback = [this](Dialog&, int) {
                        closeActiveDialog();
                        processNextTurnAlert();
                    };

                    _activeDialog = getDialogManager() ? getDialogManager()->createDialog(teaSpec) : nullptr;
                    if (!_activeDialog) {
                        _activeDialog = std::make_unique<Dialog>(teaSpec);
                    }
                    _mapViewport.markMapDirty();
                }
            };

            dlg = getDialogManager() ? getDialogManager()->createDialog(spec) : nullptr;
            if (!dlg) {
                dlg = std::make_unique<Dialog>(spec);
            }
        } else if (alert.kind == TurnAlertKind::MercenaryOffer) {
            auto mercDlg = getDialogManager() ? getDialogManager()->createDialog("MERCENARIES") : nullptr;
            if (!mercDlg) {
                DialogSpec spec;
                spec.name = "MERCENARIES";
                spec.width = 190;
                DialogSpec::Option opt0; opt0.text = "No thank you."; spec.options.push_back(opt0);
                DialogSpec::Option opt1; opt1.text = "Pay {" + std::to_string(alert.placeholderNumber0) + "$}."; spec.options.push_back(opt1);
                mercDlg = std::make_unique<Dialog>(spec);
            }
            mercDlg->setPlaceholder("%STRING0", alert.placeholderString0);
            mercDlg->setPlaceholder("%STRING1", alert.placeholderString1);
            mercDlg->setPlaceholder("%NUMBER0$", std::to_string(alert.placeholderNumber0));
            mercDlg->setPlaceholder("%NUMBER0", std::to_string(alert.placeholderNumber0));

            mercDlg->setOptionActivatedCallback([this, alert](Dialog&, int optIdx) {
                closeActiveDialog();
                if (optIdx == 1) { // Pay
                    const auto nation = gameState().getHumanNation();
                    if (getGameData()) {
                        CombatSystem::executeMercenaryPurchase(gameState(), *getGameData(), static_cast<uint8_t>(nation), alert.mercenaryPackage);
                    }
                    auto confirmDlg = getDialogManager() ? getDialogManager()->createDialog("MERCS") : nullptr;
                    if (!confirmDlg) {
                        DialogSpec cspec;
                        cspec.name = "MERCS";
                        cspec.width = 190;
                        DialogSpec::Option okOpt; okOpt.text = "~OK"; cspec.options.push_back(okOpt);
                        confirmDlg = std::make_unique<Dialog>(cspec);
                    }
                    confirmDlg->setPlaceholder("%STRING0", alert.placeholderString2);
                    confirmDlg->setPlaceholder("%STRING1", alert.placeholderString1);
                    confirmDlg->setOptionActivatedCallback([this](Dialog&, int) {
                        closeActiveDialog();
                        processNextTurnAlert();
                    });
                    _activeDialog = std::move(confirmDlg);
                    _mapViewport.markMapDirty();
                } else {
                    processNextTurnAlert();
                }
            });
            dlg = std::move(mercDlg);
        } else if (alert.kind == TurnAlertKind::FoundingFatherNomination) {
            const auto nation = gameState().getHumanNation();
            auto candidates = getGameData() ? CongressSystem::getEligibleCandidates(gameState(), nation, *getGameData())
                                            : std::vector<Colonize::FoundingFatherId>{};
            DialogSpec spec;
            spec.name = "WHICHFREEDOM";
            spec.width = 240;
            if (getGameData() && getGameData()->hasGameEntry("WHICHFREEDOM")) {
                const auto* entry = getGameData()->getGameEntry("WHICHFREEDOM");
                for (const auto& line : entry->lines) {
                    std::string t = line.getPlainText();
                    if (!t.empty() && t[0] != ';') spec.lines.push_back(t);
                }
            }
            if (spec.lines.empty()) {
                spec.lines = {
                    "The Continental Congress will expand during its next session, Your Excellency.  Which Founding Father shall we appoint as its next member?"
                };
            }
            static const char* kCategoryNames[5] = {
                "Trade", "Exploration", "Military", "Political", "Religious"
            };
            for (auto cand : candidates) {
                DialogSpec::Option opt;
                int fid = static_cast<int>(cand);
                std::string name = (getGameData() && fid < static_cast<int>(getGameData()->getFoundingFathers().size()))
                    ? getGameData()->getFoundingFathers()[fid].name : ("Father " + std::to_string(fid));
                int cat = CongressSystem::getFatherCategory(cand);
                std::string catName = (cat >= 0 && cat < 5) ? kCategoryNames[cat] : "";
                opt.text = name + " (" + catName + ")";
                spec.options.push_back(opt);
            }
            spec.optionActivatedCallback = [this, candidates, nation](Dialog&, int optionIndex) {
                if (optionIndex >= 0 && optionIndex < static_cast<int>(candidates.size())) {
                    CongressSystem::nominateCandidate(gameState(), nation, candidates[optionIndex]);
                }
                closeActiveDialog();
                processNextTurnAlert();
            };
            dlg = getDialogManager() ? getDialogManager()->createDialog(spec) : nullptr;
            if (!dlg) {
                dlg = std::make_unique<Dialog>(spec);
            }
        } else if (alert.kind == TurnAlertKind::FoundingFatherElected) {
            DialogSpec spec;
            spec.name = "FREEDOM";
            spec.width = 220;
            if (getGameData() && getGameData()->hasGameEntry("FREEDOM")) {
                const auto* entry = getGameData()->getGameEntry("FREEDOM");
                std::unordered_map<std::string, std::string> replacements = {
                    {"%STRING0", alert.placeholderString0},
                    {"%STRING1", alert.placeholderString1}
                };
                for (const auto& line : entry->lines) {
                    std::string t = line.getPlainText();
                    if (!t.empty() && t[0] != ';') {
                        for (const auto& [k, v] : replacements) {
                            size_t p = 0;
                            while ((p = t.find(k, p)) != std::string::npos) {
                                t.replace(p, k.length(), v);
                                p += v.length();
                            }
                        }
                        spec.lines.push_back(t);
                    }
                }
            }
            if (spec.lines.empty()) {
                spec.lines = {
                    alert.placeholderString1 + " Founding Fathers announce that {" + alert.placeholderString0 + "} has joined the Continental Congress!"
                };
            }
            DialogSpec::Option okOpt;
            okOpt.text = "~OK";
            spec.options.push_back(okOpt);
            spec.optionActivatedCallback = [this](Dialog&, int) {
                closeActiveDialog();
                processNextTurnAlert();
            };
            dlg = getDialogManager() ? getDialogManager()->createDialog(spec) : nullptr;
            if (!dlg) {
                dlg = std::make_unique<Dialog>(spec);
            }
        } else if (alert.kind == TurnAlertKind::RevolutionVictory) {
            dlg = getDialogManager() ? getDialogManager()->createDialog("WINNING") : nullptr;
            if (dlg) {
                dlg->setPlaceholder("%STRING0", alert.placeholderString0);
                dlg->setPlaceholder("%STRING1", alert.placeholderString1);
                dlg->setOptionActivatedCallback([this](Dialog&, int) {
                    closeActiveDialog();
                    // Push ClosingCelebrationScreen
                    pushScreen(std::make_unique<ClosingCelebrationScreen>([this]() {
                        // After celebration, calculate score and show EXPLOITS
                        const auto nat = gameState().getHumanNation();
                        const int score = getGameData() ? gameState().calculateFinalScore(nat, *getGameData()) : 100;
                        const int rankIdx = gameState().calculateEpitaphRank(score);
                        std::string rankTitle = "A Prestigious Award, %STRING0 Medal of Honor";
                        if (getDialogManager()) {
                            if (const auto* scoreEntry = getDialogManager()->getEntry("SCORE")) {
                                if (rankIdx >= 0 && rankIdx < static_cast<int>(scoreEntry->lines.size())) {
                                    rankTitle = scoreEntry->lines[rankIdx].getFormattedText();
                                }
                            }
                        }
                        const std::string leader = gameState().getPlayer(static_cast<int>(nat)).name;
                        size_t pos = 0;
                        while ((pos = rankTitle.find("%STRING0", pos)) != std::string::npos) {
                            rankTitle.replace(pos, 8, leader);
                            pos += leader.length();
                        }

                        auto expDlg = getDialogManager() ? getDialogManager()->createDialog("EXPLOITS") : nullptr;
                        if (expDlg) {
                            expDlg->setPlaceholder("%NUMBER0%", std::to_string(score) + "%");
                            expDlg->setPlaceholder("%NUMBER0", std::to_string(score));
                            expDlg->setPlaceholder("%STRING0", gameState().getPlayer(static_cast<int>(nat)).country);
                            expDlg->addLine("");
                            expDlg->addLine(rankTitle);
                            expDlg->setOptionActivatedCallback([this](Dialog&, int) {
                                closeActiveDialog();
                                auto scoredDlg = getDialogManager() ? getDialogManager()->createDialog("SCORED") : nullptr;
                                if (scoredDlg) {
                                    scoredDlg->setOptionActivatedCallback([this](Dialog&, int opt) {
                                        closeActiveDialog();
                                        if (opt == 0) {
                                            if (getScreenManager()) {
                                                getScreenManager()->popScreen();
                                            }
                                        } else {
                                            processNextTurnAlert();
                                        }
                                    });
                                    _activeDialog = std::move(scoredDlg);
                                    _mapViewport.markMapDirty();
                                }
                            });
                            _activeDialog = std::move(expDlg);
                            _mapViewport.markMapDirty();
                        }
                    }));
                });
            }
        } else if (!alert.dialogName.empty() && getDialogManager()) {
            dlg = getDialogManager()->createDialog(alert.dialogName);
            if (dlg) {
                dlg->setOptionActivatedCallback([this](Dialog&, int) {
                    closeActiveDialog();
                    processNextTurnAlert();
                });
            }
        }

        if (!dlg) {
            DialogSpec spec;
            spec.name = alert.title.empty() ? "Alert" : alert.title;
            spec.lines = {alert.message.empty() ? "Notice" : alert.message};
            DialogSpec::Option okOpt;
            okOpt.text = "~OK";
            spec.options.push_back(okOpt);
            if (getDialogManager()) {
                dlg = getDialogManager()->createDialog(spec);
            }
        }

        if (dlg) {
            if (alert.kind == TurnAlertKind::NewColonistBorn) {
                dlg->setPortraitAsset("MSS4.SS");
            }
            if (!alert.placeholderString0.empty()) {
                dlg->setPlaceholder("%STRING0", alert.placeholderString0);
            }
            if (!alert.placeholderString1.empty()) {
                dlg->setPlaceholder("%STRING1", alert.placeholderString1);
            }
            if (!alert.placeholderString2.empty()) {
                dlg->setPlaceholder("%STRING2", alert.placeholderString2);
            }
            if (!alert.placeholderString3.empty()) {
                dlg->setPlaceholder("%STRING3", alert.placeholderString3);
            }
            if (!alert.placeholderString4.empty()) {
                dlg->setPlaceholder("%STRING4", alert.placeholderString4);
            }
            if (alert.placeholderNumber0 > 0 || alert.kind == TurnAlertKind::FoodDepleting || alert.kind == TurnAlertKind::WarehouseExceeded || alert.kind == TurnAlertKind::NeedTools) {
                dlg->setPlaceholder("%NUMBER0", std::to_string(alert.placeholderNumber0));
                dlg->setPlaceholder("%NUMBER0%", std::to_string(alert.placeholderNumber0) + "%");
                dlg->setPlaceholder("%NUMBER0$", std::to_string(alert.placeholderNumber0));
            }
            if (alert.placeholderNumber1 > 0 || alert.kind == TurnAlertKind::NeedTools) {
                dlg->setPlaceholder("%NUMBER1", std::to_string(alert.placeholderNumber1));
                dlg->setPlaceholder("%NUMBER1%", std::to_string(alert.placeholderNumber1) + "%");
            }
            if (alert.placeholderNumber2 > 0) {
                dlg->setPlaceholder("%NUMBER2", std::to_string(alert.placeholderNumber2));
                dlg->setPlaceholder("%NUMBER2%", std::to_string(alert.placeholderNumber2) + "%");
            }
            _activeDialog = std::move(dlg);
            _mapViewport.markMapDirty();
            return;
        }
    }

    _processingTurnAlerts = false;
    focusNextMovableUnit();
    _mapViewport.markMapDirty();
    updateMenuItemState();
}

} // namespace Viceroy
