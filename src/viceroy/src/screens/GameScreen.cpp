#include "screens/GameScreen.h"

#include "ExplorationSystem.h"
#include "FogOfWarSystem.h"
#include "MovementSystem.h"
#include "UnitActionSystem.h"
#include "game/ClientConfig.h"
#include "game/ai/AITurnManager.h"
#include "colonize/SpriteSheet.h"
#include "game/CongressSystem.h"
#include "game/HallOfFame.h"
#include "game/OptionRegistry.h"
#include "game/UnitSelectionDialog.h"
#include "managers/AssetManager.h"
#include "models/Colony.h"
#include "screens/ClosingCelebrationScreen.h"
#include "screens/ColonizopediaScreen.h"
#include "screens/ColonyAdviserScreen.h"
#include "screens/ColonyScreen.h"
#include "screens/CongressScreen.h"
#include "screens/EconomicAdviserScreen.h"
#include "screens/EuropeScreen.h"
#include "screens/ForeignAffairsScreen.h"
#include "screens/HallOfFameScreen.h"
#include "screens/IndianAdviserScreen.h"
#include "screens/KingAudienceScreen.h"
#include "screens/LaborAdviserScreen.h"
#include "screens/MainMenuScreen.h"
#include "screens/NavalAdviserScreen.h"
#include "screens/RankScreen.h"
#include "screens/ReligiousAdviserScreen.h"
#include "screens/ScoreScreen.h"
#include "screens/TerrainInfoScreen.h"

#include <cassert>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <iostream>

namespace Viceroy {

GameScreen::GameScreen(std::unique_ptr<GameState> gameState)
    : _gameState(std::move(gameState)), _menu(*this), _mapViewport(*this),
      _sidePanel(*this, _mapViewport) {
  assert(_gameState && "GameScreen requires a valid GameState");
}

GameScreen::~GameScreen() {
  if (_aliveToken) {
    *_aliveToken = false;
  }
  cleanupCursors();
}

void GameScreen::onEnter() {
  std::cout << "Entering game screen" << std::endl;

  std::cout << "  Turn: " << gameState().getTurn() << std::endl;
  std::cout << "  Year: " << gameState().getYear() << std::endl;
  std::cout << "  Season: " << (gameState().isAutumn() ? "Autumn" : "Spring")
            << std::endl;

  // Use wood tile background for now
  setBackgroundTiledSprite("WOODTILE.SS", 0);

  if (auto *menuText = getMenuText()) {
    _menu.initialize(*menuText);
  }

  if (getGameData()) {
    gameState().setGameData(getGameData().get());
    _aiTurnManager = std::make_unique<AI::AITurnManager>();
    _aiTurnManager->initializeDefaults(gameState(), *getGameData());
  }

  initCursors();

  _mapViewport.bindGameState(gameState());
  _mapViewport.setAssetsPath(getAssetsPath());
  _mapViewport.initialize();
  _sidePanel.bindGameState(gameState());
  if (auto *assetManager = getAssetManager()) {
    assetManager->updateWaterColorCycle(
        0.0f, gameState().isWaterColorCyclingEnabled());
  }
  registerDialogCallbacks();
  if (auto *sm = getSoundManager()) {
    sm->syncFromGameState(gameState());
  }

  // If no active unit or active unit is off-map in Europe/transit, focus the
  // first movable unit
  const int initialActive = gameState().getActiveUnitIndex();
  const auto *initialUnit =
      (initialActive >= 0) ? gameState().getUnit(initialActive) : nullptr;
  if (!initialUnit || initialUnit->type == 0xFF ||
      initialUnit->isInEuropeOrTransit()) {
    UnitActionSystem::focusNextMovableUnit(gameState());
  }

  if (gameState().getActiveUnitIndex() >= 0) {
    _canAutoEndTurn = UnitActionSystem::isUnitMovable(
        gameState(), gameState().getActiveUnitIndex());
    setAwaitingEndOfTurn(false);
    const auto *activeUnit =
        gameState().getUnit(gameState().getActiveUnitIndex());
    if (activeUnit) {
      _mapViewport.setSelectedTile(activeUnit->x, activeUnit->y);
      _mapViewport.centerOnSelectedTile();
    }
  } else {
    _canAutoEndTurn = false;
    syncEndOfTurnState();
  }

  updateMenuItemState();

  if (gameState().getTurn() == 1 && getGameData()) {
    std::string shipName;
    if (const auto *u = gameState().getUnit(gameState().getActiveUnitIndex())) {
      if (const auto *ut = getGameData()->getUnitByIndex(u->type)) {
        shipName = ut->name;
      }
    }
    triggerTutorialHint(1, {{"%STRING0", shipName}});
  }
}

void GameScreen::onResume() {
  const bool preserveFocus = _preserveActiveFocusOnResume;
  _preserveActiveFocusOnResume = false;
  if (!_processingTurnAlerts && !_processingAutoMoves && !_aiPlayback.active &&
      !_activeDialog && !_pendingDialog) {
    if (!preserveFocus) {
      const int active = gameState().getActiveUnitIndex();
      if (active >= 0) {
        if (!UnitActionSystem::isUnitMovable(gameState(), active)) {
          focusNextMovableUnit();
        } else {
          syncEndOfTurnState();
        }
      } else if (TurnSystem::hasMovableUnits(gameState(), getGameData().get())) {
        focusNextMovableUnit();
      } else {
        syncEndOfTurnState();
      }
    } else {
      syncEndOfTurnState();
    }
  }
  _mapViewport.markMapDirty();
  updateMenuItemState();
}

void GameScreen::onExit() {
  _processingAutoMoves = false;
  cancelAITurnPhase();
  cancelUnitMoveAnimation();
  cleanupCursors();
  _sidePanel.getMiniMap().cancelDrag();
  unregisterDialogCallbacks();
  closeActiveDialog();
  stopMusic();
  std::cout << "Exiting game screen" << std::endl;
}

ScreenResult GameScreen::handleEvent(const SDL_Event &event) {
  if (_shouldExitApp) {
    return ScreenResult::Exit;
  }

  if (event.type == SDL_WINDOWEVENT &&
      (event.window.event == SDL_WINDOWEVENT_LEAVE ||
       event.window.event == SDL_WINDOWEVENT_FOCUS_LOST)) {
    _mapViewport.handleMouseLeave();
    if (_dragActive && _defaultCursor) {
      SDL_SetCursor(_defaultCursor);
    }
    _dragActive = false;
    _dragArmed = false;
  }

  if (_activeDialog && _activeDialog->getName() == "COMBAT ANALYSIS") {
    if (event.type == SDL_MOUSEBUTTONUP) {
      if (event.button.button == SDL_BUTTON_LEFT) {
        if (_activeCombatOdds.has_value() && getGameData()) {
          CombatOdds odds = *_activeCombatOdds;
          closeActiveDialog();
          _activeCombatOdds.reset();
          _activeCombatIntent.reset();
          CombatResult result =
              CombatSystem::resolveCombat(gameState(), *getGameData(), odds);
          presentCombatResultDialog(result);
          return ScreenResult::Continue;
        }
      } else if (event.button.button == SDL_BUTTON_RIGHT) {
        closeActiveDialog();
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
          closeActiveDialog();
          _activeCombatOdds.reset();
          _activeCombatIntent.reset();
          CombatResult result =
              CombatSystem::resolveCombat(gameState(), *getGameData(), odds);
          presentCombatResultDialog(result);
          return ScreenResult::Continue;
        }
      } else if (event.key.keysym.sym == SDLK_ESCAPE) {
        closeActiveDialog();
        _activeCombatOdds.reset();
        _activeCombatIntent.reset();
        return ScreenResult::Continue;
      }
    }
    return ScreenResult::Continue;
  }

    if (_activeDialog) {
        if (event.type == SDL_WINDOWEVENT &&
            (event.window.event == SDL_WINDOWEVENT_RESIZED ||
             event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)) {
            if (auto* reg = getOptionRegistry();
                reg && reg->hasRegisteredOptions(*_activeDialog)) {
                const auto* sm = getScreenManager();
                OptionContext ctx{
                    &gameState(),
                    getClientConfig(),
                    {},
                    sm ? sm->getDisplayMetrics().windowWidth : 0,
                    sm ? sm->getDisplayMetrics().windowHeight : 0,
                    {},
                    getAssetsPath(),
                    getEffectiveVsvSavesPath(),
                    {}
                };
                reg->refreshDialogOption(*_activeDialog, "window_resolution", ctx);
            }
            return ScreenResult::Continue;
        }
        if (event.type == SDL_KEYDOWN &&
            (event.key.keysym.sym == SDLK_DELETE || event.key.keysym.sym == SDLK_BACKSPACE) &&
            (_activeDialog->getName() == "SAVEGAME" || _activeDialog->getName() == "LOADGAME")) {
            const int sel = _activeDialog->getSelectedIndex();
            if (sel >= 0 && sel < static_cast<int>(_saveSlots.size()) &&
                _saveSlots[sel].occupied && _saveSlots[sel].isVsv() &&
                !_saveSlots[sel].isCreateNewVsv()) {
                openDeleteSaveDialog(_saveSlots[sel], _activeDialog->getName() == "SAVEGAME");
                return ScreenResult::Continue;
            }
        }
        if (_activeDialog->getName() == "WHICHFREEDOM" && getGameData()) {
            std::optional<int> fatherOptIdx;
            if (event.type == SDL_MOUSEBUTTONDOWN &&
                event.button.button == SDL_BUTTON_RIGHT &&
                getDialogRenderer()) {
                fatherOptIdx = getDialogRenderer()->getOptionIndexAtPoint(
                    *_activeDialog, event.button.x, event.button.y);
            } else if (event.type == SDL_KEYDOWN &&
                       event.key.keysym.sym == SDLK_F1) {
                fatherOptIdx = _activeDialog->getSelectedIndex();
            }
            if (fatherOptIdx.has_value() && *fatherOptIdx >= 0 &&
                *fatherOptIdx < static_cast<int>(_whichFreedomCandidates.size())) {
                _activeDialog->setSelectedIndex(*fatherOptIdx);
                pushScreen(std::make_unique<ColonizopediaScreen>(
                    gameState(), getGameData().get(),
                    ColonizopediaCategory::FoundingFathers,
                    static_cast<int>(_whichFreedomCandidates[*fatherOptIdx])));
                return ScreenResult::Continue;
            }
        }
        Dialog* currentDialogPtr = _activeDialog.get();
        const uint64_t currentDialogToken = _activeDialogToken;
        auto handleAlertClose = [this]() {
            if (_currentTurnAlert) {
                TurnAlert alert = *_currentTurnAlert;
                _currentTurnAlert.reset();
                if ((alert.kind == TurnAlertKind::BuildingCompleted ||
                     alert.kind == TurnAlertKind::NeedTools ||
                     alert.kind == TurnAlertKind::AlreadyHave ||
                     alert.kind == TurnAlertKind::NoMoreWagons) &&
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
        if (_pendingDialog) {
          setActiveDialog(std::move(_pendingDialog));
        }
        return;
      }
      if (_pendingDialog) {
        setActiveDialog(std::move(_pendingDialog));
      } else {
        auto dismissCb = std::move(_activeDialogOnDismiss);
        _activeDialogOnDismiss = nullptr;
        closeActiveDialog();
        if (dismissCb) {
          dismissCb();
        } else {
          handleAlertClose();
        }
      }
    };
    auto onActivated = [this, currentDialogPtr, currentDialogToken,
                        handleAlertClose](int optionIndex) {
      if (_shouldExitApp) {
        return;
      }

      std::string nextDialogName;
      std::string optionAction;
      std::string optionId;
      if (!_pendingDialog && _activeDialog &&
          _activeDialogToken == currentDialogToken &&
          _activeDialog.get() == currentDialogPtr &&
          !_activeDialog->shouldKeepOpen() &&
          optionIndex >= 0 &&
          optionIndex < static_cast<int>(_activeDialog->getOptions().size())) {
        const auto &opt = _activeDialog->getOptions()[optionIndex];
        nextDialogName = opt.dialog;
        optionAction = opt.action;
        optionId = opt.id;
      }

      if (!_pendingDialog && !nextDialogName.empty() && getDialogManager()) {
        auto nextDlg = getDialogManager()->createDialog(nextDialogName);
        if (nextDlg) {
          loadPersistentDialogState(*nextDlg);
          _pendingDialog = std::move(nextDlg);
        }
      }

      if (_pendingDialog) {
        if (_activeDialog) {
          savePersistentDialogState(*_activeDialog);
        }
        setActiveDialog(std::move(_pendingDialog));
      } else if (_activeDialog &&
                 _activeDialogToken == currentDialogToken &&
                 _activeDialog.get() == currentDialogPtr &&
                 !isPersistentOptionsDialog(*_activeDialog) &&
                 !_activeDialog->isCheckbox() &&
                 !_activeDialog->hasDropdownOptions() &&
                 !_activeDialog->hasTypedInputOptions() &&
                 !_activeDialog->shouldKeepOpen()) {
        closeActiveDialog();
        handleAlertClose();
      } else if (_activeDialog &&
                 _activeDialogToken == currentDialogToken &&
                 _activeDialog.get() == currentDialogPtr &&
                 (_activeDialog->isCheckbox() ||
                  _activeDialog->hasDropdownOptions() ||
                  _activeDialog->hasTypedInputOptions()) &&
                 getOptionRegistry() &&
                 getOptionRegistry()->hasRegisteredOptions(*_activeDialog)) {
        savePersistentDialogState(*_activeDialog);
      }

      if (!optionAction.empty()) {
        if (auto actionId = actionIdFromName(optionAction)) {
          dispatch(Action::fromMenu(*actionId));
        } else {
          dispatchCustomMenuAction(optionAction, optionId);
        }
        updateMenuItemState();
      }
    };
    handleModalDialog(event, *_activeDialog, onDismiss, onActivated);
    return _shouldExitApp ? ScreenResult::Exit : ScreenResult::Continue;
  }

  if (_aiPlayback.active) {
    if (event.type == SDL_KEYDOWN &&
        event.key.keysym.sym == SDLK_SPACE &&
        !event.key.repeat &&
        !_activeDialog && !_pendingDialog) {
      skipAITurnAnimations();
    }
    return ScreenResult::Continue;
  }

  auto menuResult = _menu.handleEvent(event);
  if (menuResult.action.has_value()) {
    dispatch(Action::fromMenu(*menuResult.action));
    updateMenuItemState();
  } else if (!menuResult.customAction.empty()) {
    dispatchCustomMenuAction(menuResult.customAction, menuResult.itemId);
    updateMenuItemState();
  } else if (!menuResult.dialogName.empty()) {
    openDialogByName(menuResult.dialogName);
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
      const bool onMap = _mapViewport.screenPointToMapTile(
          event.motion.x, event.motion.y, curTileX, curTileY);
      const int dx = event.motion.x - _dragMouseDownX;
      const int dy = event.motion.y - _dragMouseDownY;
      const int distSq = dx * dx + dy * dy;
      if ((onMap && (curTileX != _dragMouseDownTileX ||
                     curTileY != _dragMouseDownTileY)) ||
          distSq >= 16) {
        _dragActive = true;
        if (_dragMoveCursor) {
          SDL_SetCursor(_dragMoveCursor);
        }
      }
    }
    _mapViewport.handleMouseMotion(event.motion.x, event.motion.y);
    return ScreenResult::Continue;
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
      const auto *u =
          (activeUnit >= 0) ? gameState().getUnit(activeUnit) : nullptr;
      const bool hasActiveUnit =
          (u != nullptr && u->type != 0xFF) &&
          (gameState().getHeader().viewMode == 0);

      if (!hasActiveUnit && _awaitingEndOfTurn &&
          _sidePanel.isPointInInfoArea(event.button.x, event.button.y)) {
        dispatch(Action::fromShortcut(ActionId::EndTurn));
        updateMenuItemState();
        return ScreenResult::Continue;
      }

      int clickedTileX = 0;
      int clickedTileY = 0;
      const bool hitMap = _mapViewport.screenPointToMapTile(
          event.button.x, event.button.y, clickedTileX, clickedTileY);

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
        // 1. If clicked on map tile containing a player's colony, open
        // ColonyScreen
        const auto &colonies = gameState().getColonies();
        for (int i = 0; i < static_cast<int>(colonies.size()); ++i) {
          if (colonies[i].x == clickedTileX && colonies[i].y == clickedTileY &&
              colonies[i].nation == static_cast<uint8_t>(humanNation)) {
            openColonyScreen(i);
            return ScreenResult::Continue;
          }
        }

        // 2. If clicked on cell where multiple player units are, pop up unit
        // selection dialog
        const auto playerUnits = getPlayerUnitsAtTile(
            gameState(), humanNation, clickedTileX, clickedTileY);
        if (playerUnits.size() > 1) {
          _mapViewport.setSelectedTile(clickedTileX, clickedTileY);
          openTileUnitSelectionDialog(clickedTileX, clickedTileY, playerUnits);
          return ScreenResult::Continue;
        }
      }

      _mapViewport.handleMouseClick(event.button.x, event.button.y);
      syncEndOfTurnState();

      // 2. If clicked on side panel settlement area when a player's colony is
      // selected
      if (humanNation >= 0 &&
          _sidePanel.isPointInSettlementArea(event.button.x, event.button.y)) {
        SDL_Point selTile = _mapViewport.getSelectedTile();
        const auto &colonies = gameState().getColonies();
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
      syncEndOfTurnState();
      return ScreenResult::Continue;
    }
  }

  if (event.type == SDL_MOUSEBUTTONUP &&
      event.button.button == SDL_BUTTON_LEFT && isLocalTurn()) {
    if (_dragActive) {
      if (_defaultCursor) {
        SDL_SetCursor(_defaultCursor);
      }
      _dragActive = false;
      _dragArmed = false;

      int targetX = 0;
      int targetY = 0;
      if (_mapViewport.screenPointToMapTile(event.button.x, event.button.y,
                                            targetX, targetY)) {
        executeDragMove(targetX, targetY);
      }
      return ScreenResult::Continue;
    } else if (_dragArmed) {
      _dragArmed = false;

      int clickedTileX = 0;
      int clickedTileY = 0;
      const bool hitMap = _mapViewport.screenPointToMapTile(
          event.button.x, event.button.y, clickedTileX, clickedTileY);

      const int humanNation = gameState().getHumanPlayerIndex();
      if (hitMap && humanNation >= 0) {
        const auto &colonies = gameState().getColonies();
        for (int i = 0; i < static_cast<int>(colonies.size()); ++i) {
          if (colonies[i].x == clickedTileX && colonies[i].y == clickedTileY &&
              colonies[i].nation == static_cast<uint8_t>(humanNation)) {
            openColonyScreen(i);
            return ScreenResult::Continue;
          }
        }

        // If clicked on cell where multiple player units are, pop up unit
        // selection dialog
        const auto playerUnits = getPlayerUnitsAtTile(
            gameState(), humanNation, clickedTileX, clickedTileY);
        if (playerUnits.size() > 1) {
          _mapViewport.setSelectedTile(clickedTileX, clickedTileY);
          openTileUnitSelectionDialog(clickedTileX, clickedTileY, playerUnits);
          return ScreenResult::Continue;
        }
      }

      _mapViewport.handleMouseClick(event.button.x, event.button.y);
      syncEndOfTurnState();
      return ScreenResult::Continue;
    }
  }

  if (event.type != SDL_KEYDOWN) {
    return ScreenResult::Continue;
  }

  if (isUnitMoveAnimating()) {
    return ScreenResult::Continue;
  }

  switch (event.key.keysym.sym) {
  case SDLK_ESCAPE:
    openExitToDosDialog();
    break;
  case SDLK_e:
    dispatch(Action::fromShortcut(ActionId::OpenEuropeScreen));
    break;
  case SDLK_v:
    dispatch(Action::fromShortcut(ActionId::ViewPieces));
    break;
  case SDLK_KP_8:
  case SDLK_UP:
    if (!tryMoveActiveUnitStep(0, -1)) {
      _mapViewport.nudgeScroll(0, -32);
    }
    break;
  case SDLK_KP_2:
  case SDLK_DOWN:
    if (!tryMoveActiveUnitStep(0, 1)) {
      _mapViewport.nudgeScroll(0, 32);
    }
    break;
  case SDLK_KP_4:
  case SDLK_LEFT:
    if (!tryMoveActiveUnitStep(-1, 0)) {
      _mapViewport.nudgeScroll(-32, 0);
    }
    break;
  case SDLK_KP_6:
  case SDLK_RIGHT:
    if (!tryMoveActiveUnitStep(1, 0)) {
      _mapViewport.nudgeScroll(32, 0);
    }
    break;
  case SDLK_KP_7:
  case SDLK_HOME:
    if (!tryMoveActiveUnitStep(-1, -1)) {
      _mapViewport.nudgeScroll(-32, -32);
    }
    break;
  case SDLK_KP_9:
  case SDLK_PAGEUP:
    if (!tryMoveActiveUnitStep(1, -1)) {
      _mapViewport.nudgeScroll(32, -32);
    }
    break;
  case SDLK_KP_1:
  case SDLK_END:
    if (!tryMoveActiveUnitStep(-1, 1)) {
      _mapViewport.nudgeScroll(-32, 32);
    }
    break;
  case SDLK_KP_3:
  case SDLK_PAGEDOWN:
    if (!tryMoveActiveUnitStep(1, 1)) {
      _mapViewport.nudgeScroll(32, 32);
    }
    break;
  case SDLK_a:
    _mapViewport.nudgeScroll(-32, 0);
    break;
  case SDLK_w:
    if (gameState().getActiveUnitIndex() >= 0) {
      dispatch(Action::fromShortcut(ActionId::WaitForNextUnit));
    } else {
      _mapViewport.nudgeScroll(0, -32);
    }
    break;
  case SDLK_SPACE:
    dispatch(Action::fromShortcut(ActionId::NoOrders));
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
    const auto *u = (active >= 0) ? gameState().getUnit(active) : nullptr;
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
    if ((event.key.keysym.mod & KMOD_SHIFT) ||
        gameState().getActiveUnitIndex() >= 0) {
      openSureDisbandDialog();
    } else {
      _mapViewport.nudgeScroll(32, 0);
    }
    break;
  case SDLK_b:
    openBuildColonyDialog();
    break;
  case SDLK_g: {
    if (gameState().getHeader().viewMode == 0 && getGameData()) {
      const int active = gameState().getActiveUnitIndex();
      const auto *u = (active >= 0) ? gameState().getUnit(active) : nullptr;
      if (u && u->type != 0xFF) {
        if (MovementSystem::isNavalUnit(*getGameData(), u->type)) {
          dispatch(Action::fromShortcut(ActionId::OpenSailToPortDialog));
        } else {
          dispatch(Action::fromShortcut(ActionId::OpenTravelPlaceDialog));
        }
      }
    }
    break;
  }
  case SDLK_t:
    dispatch(Action::fromShortcut(ActionId::BeginTradeRoute));
    break;
  case SDLK_o:
    dispatch(Action::fromShortcut(ActionId::DumpCargoOverboard));
    break;
  case SDLK_l:
    dispatch(Action::fromShortcut(ActionId::LoadCargo));
    break;
  case SDLK_u:
    dispatch(Action::fromShortcut(ActionId::UnloadCargo));
    break;
  case SDLK_F1: {
    if (event.key.keysym.mod & KMOD_SHIFT) {
      openRuntimeToolsDialog();
    } else {
      SDL_Point selTile = _mapViewport.getSelectedTile();
      pushScreen(std::make_unique<TerrainInfoScreen>(
          gameState(), getGameData().get(), selTile.x, selTile.y));
    }
    break;
  }
  case SDLK_F2:
    pushScreen(std::make_unique<ReligiousAdviserScreen>(
        gameState(), getGameData().get(),
        [this](int colIdx) { openColonyScreen(colIdx); }));
    break;
  case SDLK_F3:
    pushScreen(
        std::make_unique<CongressScreen>(gameState(), getGameData().get()));
    break;
  case SDLK_F4:
    pushScreen(std::make_unique<LaborAdviserScreen>(
        gameState(), getGameData().get(),
        [this](int colonyIdx) { openColonyScreen(colonyIdx); },
        [this](int unitIdx) { focusAdviserUnitOrEurope(unitIdx); }));
    break;
  case SDLK_F5:
    pushScreen(std::make_unique<EconomicAdviserScreen>(gameState(),
                                                       getGameData().get()));
    break;
  case SDLK_F6:
    pushScreen(std::make_unique<ColonyAdviserScreen>(
        gameState(), getGameData().get(),
        [this](int colIdx) { openColonyScreen(colIdx); }));
    break;
  case SDLK_F7:
    pushScreen(std::make_unique<NavalAdviserScreen>(
        gameState(), getGameData().get(),
        [this](int unitIdx) { focusAdviserUnitOrEurope(unitIdx); },
        [this]() {
          pushScreen(std::make_unique<EuropeScreen>(&gameState()));
        }));
    break;
  case SDLK_F8:
    pushScreen(std::make_unique<ForeignAffairsScreen>(gameState(),
                                                      getGameData().get()));
    break;
  case SDLK_F9:
    pushScreen(std::make_unique<IndianAdviserScreen>(gameState(),
                                                     getGameData().get()));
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
      const auto &colonies = gameState().getColonies();
      for (int i = 0; i < static_cast<int>(colonies.size()); ++i) {
        if (colonies[i].x == selTile.x && colonies[i].y == selTile.y &&
            colonies[i].nation == static_cast<uint8_t>(humanNation)) {
          openColonyScreen(i);
          return ScreenResult::Continue;
        }
      }
    }
    if ((event.key.keysym.sym == SDLK_RETURN ||
         event.key.keysym.sym == SDLK_KP_ENTER) &&
        _awaitingEndOfTurn && gameState().getActiveUnitIndex() < 0) {
      dispatch(Action::fromShortcut(ActionId::EndTurn));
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
  if (_shouldExitApp) {
    return ScreenResult::Exit;
  }
  if (_activeDialog) {
    _activeDialog->updatePortraitAnimation(deltaTime);
  }

  if (auto *assetManager = getAssetManager()) {
    assetManager->updateWaterColorCycle(
        deltaTime, gameState().isWaterColorCyclingEnabled());
  }

  if (auto *sm = getSoundManager()) {
    MusicContext ctx = MusicContext::Colonial;
    if (gameState().isRevolution()) {
      ctx = MusicContext::Independence;
    } else if (_activeDialog) {
      const std::string &dn = _activeDialog->getName();
      if (dn == "COMBAT ANALYSIS" || dn == "DECLAREWAR" || dn == "CAPTURED") {
        ctx = MusicContext::Military;
      } else if (dn.rfind("VILLAGE", 0) == 0 || dn.rfind("CHIEF", 0) == 0 ||
                 dn.rfind("INDIAN", 0) == 0 ||
                 dn.rfind("BUY", 0) == 0 || dn.rfind("HERESY", 0) == 0 ||
                 dn.rfind("LEARN", 0) == 0) {
        ctx = MusicContext::Indian;
      }
    }
    sm->updateMusicScheduler(ctx);
  }

  if (_activeDialog || _menu.isOpen()) {
    return ScreenResult::Continue;
  }

  if (_combatAnim.active) {
    _combatAnim.elapsed += deltaTime;
    const float half = _combatAnim.duration * 0.5f;
    float p = (_combatAnim.elapsed <= half)
                  ? (_combatAnim.elapsed / std::max(0.01f, half))
                  : (1.0f - (_combatAnim.elapsed - half) / std::max(0.01f, half));
    p = std::clamp(p, 0.0f, 1.0f) * 0.45f;
    const float fx = _combatAnim.fromX + (_combatAnim.toX - _combatAnim.fromX) * p;
    const float fy = _combatAnim.fromY + (_combatAnim.toY - _combatAnim.fromY) * p;
    _mapViewport.setAnimatingUnit(_combatAnim.attackerUnitIndex, fx, fy);
    _mapViewport.markMapDirty();

    if (_combatAnim.elapsed >= _combatAnim.duration) {
      _combatAnim.active = false;
      _mapViewport.clearAnimatingUnit();
      if (_combatAnim.pendingResult.has_value()) {
        CombatResult doneRes = std::move(*_combatAnim.pendingResult);
        _combatAnim.pendingResult.reset();
        presentCombatResultDialog(doneRes);
      }
    }
    return ScreenResult::Continue;
  }

  if (_aiPlayback.active) {
    if (_aiPlayback.animatingMove) {
      updateAIMoveAnimation(deltaTime);
    } else {
      advanceAITurnPhase();
    }
    return ScreenResult::Continue;
  }

  if (isUnitMoveAnimating()) {
    updateUnitMoveAnimation(deltaTime);
  } else if (gameState().hasPendingNewWorldDiscovery()) {
    triggerNewWorldDiscovery();
    return ScreenResult::Continue;
  } else if (_processingAutoMoves) {
    processNextAutoMoveUnit();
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
  _mapViewport.updateZoom(deltaTime);

  if (!_activeStatusMessage.empty()) {
    _statusMessageTimer -= deltaTime;
    if (_statusMessageTimer <= 0.0f) {
      _activeStatusMessage.clear();
      _statusMessageTimer = 0.0f;
    }
  }
  if (_activeStatusMessage.empty() && !_statusMessageQueue.empty()) {
    _activeStatusMessage = std::move(_statusMessageQueue.front());
    _statusMessageQueue.pop_front();
    _statusMessageTimer = 2.5f;
  }

  return ScreenResult::Continue;
}

void GameScreen::render(SDL_Renderer *renderer) {
  Screen::render(renderer);

  int screenWidth = 320;
  int screenHeight = 200;
  getScreenSize(screenWidth, screenHeight);
  _mapViewport.render(renderer);

  if (_combatAnim.active && _combatAnim.elapsed >= 0.08f &&
      _combatAnim.elapsed <= 0.22f) {
    const SDL_Rect vp = _mapViewport.getViewportRect(screenWidth, screenHeight);
    const float visW = _mapViewport.getVisibleTilesW();
    const float visH = _mapViewport.getVisibleTilesH();
    if (visW > 0.0f && visH > 0.0f && vp.w > 0 && vp.h > 0) {
      const float tileW = static_cast<float>(vp.w) / visW;
      const float tileH = static_cast<float>(vp.h) / visH;
      SDL_Rect flashRect{
          vp.x + static_cast<int>(std::lround(
                     (_combatAnim.toX - _mapViewport.getScrollTileX()) * tileW)),
          vp.y + static_cast<int>(std::lround(
                     (_combatAnim.toY - _mapViewport.getScrollTileY()) * tileH)),
          std::max(1, static_cast<int>(std::lround(tileW))),
          std::max(1, static_cast<int>(std::lround(tileH)))};
      SDL_Color flashCol = getColor(
          (_combatAnim.elapsed < 0.15f) ? PaletteIndex::BrightYellow
                                        : PaletteIndex::DeficitRed);
      flashCol.a = 160;
      drawFilledRect(flashRect, flashCol, false);
    }
  }

  _sidePanel.render(renderer);
  _menu.render(renderer);

  if (!_activeStatusMessage.empty() && !_menu.isOpen()) {
    const float s = std::max(0.5f, getScaleX());
    const int barH = std::max(1, static_cast<int>(std::lround(9.0f * s)));
    const int lineThick = std::max(1, static_cast<int>(std::lround(s)));
    drawFilledRect({0, 0, screenWidth, barH}, getColor(PaletteIndex::Black), false);
    drawFilledRect({0, barH, screenWidth, lineThick}, getColor(PaletteIndex::BrownBorder), false);
    drawText(_activeStatusMessage, screenWidth / 2,
             static_cast<int>(std::lround(1.0f * s)),
             getColor(PaletteIndex::BrightYellow), FontType::Tiny,
             TextAlign::Center);
  }

  if (_activeDialog && _activeDialog->getName() == "COMBAT ANALYSIS") {
    renderCombatAnalysisDialog(renderer, *_activeDialog);
  } else {
    renderModalDialog(renderer, _activeDialog.get());
  }
}

bool GameScreen::isLocalTurn() const { return true; }

SDL_Point GameScreen::getFocusTile() const {
  return _mapViewport.getSelectedTile();
}

void GameScreen::openColonyScreen(int colonyIndex, int initialViewMode,
                                  std::function<void()> onClose,
                                  int initialSelectedUnit) {
  if (!_gameState)
    return;
  std::function<void()> safeOnClose;
  if (onClose) {
    std::weak_ptr<bool> alive = _aliveToken;
    safeOnClose = [alive, cb = std::move(onClose)]() {
      auto guard = alive.lock();
      if (guard && *guard) {
        cb();
      }
    };
  }
  pushScreen(std::make_unique<ColonyScreen>(_gameState.get(), colonyIndex,
                                            initialViewMode, std::move(safeOnClose),
                                            initialSelectedUnit));
}

void GameScreen::registerCustomMenuAction(const std::string &actionName,
                                          CustomMenuActionHandler handler) {
  if (actionName.empty()) {
    return;
  }
  if (handler) {
    _customMenuActions[actionName] = std::move(handler);
  } else {
    _customMenuActions.erase(actionName);
  }
}

void GameScreen::unregisterCustomMenuAction(const std::string &actionName) {
  _customMenuActions.erase(actionName);
}

void GameScreen::dispatchCustomMenuAction(const std::string &actionName,
                                          const std::string &itemId) {
  auto it = _customMenuActions.find(actionName);
  if (it != _customMenuActions.end() && it->second) {
    it->second(itemId);
  } else {
    std::cerr << "GameScreen: Unhandled custom action '" << actionName
              << "' (itemId='" << itemId << "')" << std::endl;
  }
}

void GameScreen::dispatch(const Action &action) { reduce(action); }

void GameScreen::reduce(const Action &action) {
  switch (action.id) {
  case ActionId::OpenGameOptionsDialog:
    openGameOptionsDialog();
    break;
  case ActionId::OpenColonyReportOptionsDialog:
    openColonyReportOptionsDialog();
    break;
  case ActionId::OpenSoundOptionsDialog:
    openSoundOptionsDialog();
    break;
  case ActionId::OpenPickMusicDialog:
    openPickMusicDialog();
    break;
  case ActionId::OpenSaveGameDialog:
    openSaveGameDialog();
    break;
  case ActionId::OpenLoadGameDialog:
    openLoadGameDialog();
    break;
  case ActionId::DeclareIndependence:
    openDeclareDialog();
    break;
  case ActionId::OpenRetireDialog:
    openRetireDialog();
    break;
  case ActionId::OpenExitToDosDialog:
    openExitToDosDialog();
    break;
  case ActionId::OpenFindColonyDialog:
    openFindColonyDialog();
    break;
  case ActionId::OpenBuildColonyDialog:
    openBuildColonyDialog();
    break;
  case ActionId::OpenSailToPortDialog:
    openSailToPortDialog();
    break;
  case ActionId::OpenTravelPlaceDialog:
    openTravelPlaceDialog();
    break;
  case ActionId::OpenTradeStartDialog:
    openTradeStartDialog();
    break;
  case ActionId::OpenTradeSelectDialog:
    openTradeSelectDialog();
    break;
  case ActionId::OpenTradeDeleteDialog:
    openTradeDeleteDialog();
    break;
  case ActionId::BeginTradeRoute:
    openBeginTradeRouteDialog();
    break;
  case ActionId::DumpCargoOverboard:
    openOverboardDialog();
    break;
  case ActionId::LoadCargo:
    handleLoadCargoAction();
    break;
  case ActionId::UnloadCargo:
    handleUnloadCargoAction();
    break;
  case ActionId::OpenSureDisbandDialog:
    openSureDisbandDialog();
    break;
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
  case ActionId::NoOrders: {
    const int active = gameState().getActiveUnitIndex();
    if (active >= 0) {
      if (UnitActionSystem::skipUnit(gameState(), active)) {
        focusNextMovableUnit();
      }
    } else if (_awaitingEndOfTurn) {
      endTurn();
    } else {
      focusNextMovableUnit();
    }
    break;
  }
  case ActionId::FortifyActiveUnit: {
    const int active = gameState().getActiveUnitIndex();
    if (active >= 0) {
      if (UnitActionSystem::setUnitOrder(gameState(), active,
                                         UnitActionSystem::kOrderFortify)) {
        focusNextMovableUnit();
      }
    }
    break;
  }
  case ActionId::SentryActiveUnit: {
    const int active = gameState().getActiveUnitIndex();
    if (active >= 0) {
      if (UnitActionSystem::setUnitOrder(gameState(), active,
                                         UnitActionSystem::kOrderSentry)) {
        focusNextMovableUnit();
      }
    }
    break;
  }
  case ActionId::BuildRoad: {
    const int active = gameState().getActiveUnitIndex();
    if (active >= 0) {
      if (UnitActionSystem::setUnitOrder(gameState(), active,
                                         UnitActionSystem::kOrderBuildRoad)) {
        focusNextMovableUnit();
      }
    }
    break;
  }
  case ActionId::ClearForest: {
    const int active = gameState().getActiveUnitIndex();
    if (active >= 0) {
      const auto *u = gameState().getUnit(active);
      if (u && UnitActionSystem::canClearForest(gameState(), u->x, u->y)) {
        if (UnitActionSystem::setUnitOrder(gameState(), active,
                                           UnitActionSystem::kOrderClearPlow)) {
          focusNextMovableUnit();
        }
      }
    }
    break;
  }
  case ActionId::PlowFields: {
    const int active = gameState().getActiveUnitIndex();
    if (active >= 0) {
      const auto *u = gameState().getUnit(active);
      if (u && UnitActionSystem::canPlowField(gameState(), u->x, u->y)) {
        if (UnitActionSystem::setUnitOrder(gameState(), active,
                                           UnitActionSystem::kOrderClearPlow)) {
          focusNextMovableUnit();
        }
      }
    }
    break;
  }
  case ActionId::ViewPieces: {
    auto &vm = gameState().getHeader().viewMode;
    vm = (vm == 0) ? 1 : 0;
    if (vm != 0) {
      const int active = gameState().getActiveUnitIndex();
      if (const auto *u = gameState().getUnit(active)) {
        if (u->type != 0xFF && !u->isInEuropeOrTransit()) {
          _mapViewport.setSelectedTile(u->x, u->y);
        }
      }
    } else if (gameState().getActiveUnitIndex() < 0) {
      focusNextMovableUnit();
    }
    _mapViewport.markMapDirty();
    break;
  }
  case ActionId::Pillage: {
    const int active = gameState().getActiveUnitIndex();
    if (active >= 0 && getGameData()) {
      if (UnitActionSystem::executePillage(gameState(), *getGameData(),
                                           active)) {
        if (getSoundManager()) {
          getSoundManager()->playSound(Colonize::SoundId::SmallCannonClose);
        }
        _mapViewport.markMapDirty();
        focusNextMovableUnit();
      }
    }
    break;
  }
  case ActionId::JoinColony: {
    const int active = gameState().getActiveUnitIndex();
    const auto *u = (active >= 0) ? gameState().getUnit(active) : nullptr;
    if (u && u->type != 0xFF && !u->isInEuropeOrTransit()) {
      auto &cols = gameState().getColonies();
      for (size_t i = 0; i < cols.size(); ++i) {
        if (cols[i].x == u->x && cols[i].y == u->y &&
            cols[i].nation == u->owner &&
            Colony::canAddUnitToColony(cols[i], active, gameState())) {
          const int cx = cols[i].x;
          const int cy = cols[i].y;
          if (Colony::addUnitToColony(cols[i], gameState(), active) >= 0) {
            gameState().updateUnitLayer1Bit(cx, cy);
            _mapViewport.markMapDirty();
            focusNextMovableUnit();
          }
          break;
        }
      }
    }
    break;
  }
  case ActionId::ActivateUnitAtSelection: {
    const SDL_Point sel = _mapViewport.getSelectedTile();
    const int humanNation = gameState().getHumanPlayerIndex();
    if (humanNation >= 0) {
      const auto playerUnits =
          getPlayerUnitsAtTile(gameState(), humanNation, sel.x, sel.y);
      if (playerUnits.size() == 1) {
        if (auto *u = gameState().getUnit(playerUnits[0])) {
          u->order = UnitActionSystem::kOrderNone;
          u->setGotoTarget(0, 0);
          u->setGoToEurope(false);
        }
        gameState().getHeader().viewMode = 0;
        gameState().setActiveUnitIndex(playerUnits[0]);
        _mapViewport.markMapDirty();
      } else if (playerUnits.size() > 1) {
        gameState().getHeader().viewMode = 0;
        openTileUnitSelectionDialog(sel.x, sel.y, playerUnits);
      }
    }
    break;
  }
  case ActionId::OpenEuropeScreen:
    pushScreen(std::make_unique<EuropeScreen>(&gameState()));
    break;
  case ActionId::ReturnToEurope: {
    const int active = gameState().getActiveUnitIndex();
    if (active >= 0 && getGameData()) {
      const auto *u = gameState().getUnit(active);
      if (u && MovementSystem::isNavalUnit(*getGameData(), u->type) &&
          MovementSystem::isSeaLane(gameState(), u->x, u->y)) {
        promptSailHomeDialog(active);
      }
    }
    break;
  }
  case ActionId::OpenTerrainInfoScreen: {
    SDL_Point selTile = _mapViewport.getSelectedTile();
    pushScreen(std::make_unique<TerrainInfoScreen>(
        gameState(), getGameData().get(), selTile.x, selTile.y));
    break;
  }
  case ActionId::OpenReligiousAdviserScreen:
    pushScreen(std::make_unique<ReligiousAdviserScreen>(
        gameState(), getGameData().get(),
        [this](int colIdx) { openColonyScreen(colIdx); }));
    break;
  case ActionId::OpenCongressScreen:
    pushScreen(
        std::make_unique<CongressScreen>(gameState(), getGameData().get()));
    break;
  case ActionId::OpenLaborAdviserScreen:
    pushScreen(std::make_unique<LaborAdviserScreen>(
        gameState(), getGameData().get(),
        [this](int colonyIdx) { openColonyScreen(colonyIdx); },
        [this](int unitIdx) { focusAdviserUnitOrEurope(unitIdx); }));
    break;
  case ActionId::OpenEconomicAdviserScreen:
    pushScreen(std::make_unique<EconomicAdviserScreen>(gameState(),
                                                       getGameData().get()));
    break;
  case ActionId::OpenColonyAdviserScreen:
    pushScreen(std::make_unique<ColonyAdviserScreen>(
        gameState(), getGameData().get(),
        [this](int colIdx) { openColonyScreen(colIdx); }));
    break;
  case ActionId::OpenNavalAdviserScreen:
    pushScreen(std::make_unique<NavalAdviserScreen>(
        gameState(), getGameData().get(),
        [this](int unitIdx) { focusAdviserUnitOrEurope(unitIdx); },
        [this]() {
          pushScreen(std::make_unique<EuropeScreen>(&gameState()));
        }));
    break;
  case ActionId::OpenForeignAffairsScreen:
    pushScreen(std::make_unique<ForeignAffairsScreen>(gameState(),
                                                      getGameData().get()));
    break;
  case ActionId::OpenIndianAdviserScreen:
    pushScreen(std::make_unique<IndianAdviserScreen>(gameState(),
                                                     getGameData().get()));
    break;
  case ActionId::OpenScoreScreen:
    pushScreen(std::make_unique<ScoreScreen>(gameState(), getGameData().get()));
    break;
  case ActionId::CheatCreateUnit:
  case ActionId::CheatDebugInfoFlags:
  case ActionId::CheatSetHumanPlayer:
  case ActionId::CheatKillIndians:
  case ActionId::CheatAdvanceRevolutionStatus:
  case ActionId::CheatSoundTest:
  case ActionId::CheatMemoryCheck:
  case ActionId::CheatShowStrategy:
  case ActionId::CheatShowColonySites:
  case ActionId::CheatTestRoutine:
    openCheatToolsMenu(action.id);
    break;
  case ActionId::OpenCargoPediaScreen:
    pushScreen(std::make_unique<ColonizopediaScreen>(
        gameState(), getGameData().get(), ColonizopediaCategory::Cargo));
    break;
  case ActionId::OpenUnitPediaScreen:
    pushScreen(std::make_unique<ColonizopediaScreen>(
        gameState(), getGameData().get(), ColonizopediaCategory::Units));
    break;
  case ActionId::OpenTerrainPediaScreen:
    pushScreen(std::make_unique<ColonizopediaScreen>(
        gameState(), getGameData().get(), ColonizopediaCategory::Terrain));
    break;
  case ActionId::OpenSkillPediaScreen:
    pushScreen(std::make_unique<ColonizopediaScreen>(
        gameState(), getGameData().get(), ColonizopediaCategory::Skills));
    break;
  case ActionId::OpenBuildingPediaScreen:
    pushScreen(std::make_unique<ColonizopediaScreen>(
        gameState(), getGameData().get(), ColonizopediaCategory::Buildings));
    break;
  case ActionId::OpenFatherPediaScreen:
    pushScreen(std::make_unique<ColonizopediaScreen>(
        gameState(), getGameData().get(),
        ColonizopediaCategory::FoundingFathers));
    break;
  case ActionId::OpenMiscPediaScreen:
    pushScreen(std::make_unique<ColonizopediaScreen>(
        gameState(), getGameData().get(), ColonizopediaCategory::Concepts));
    break;
  case ActionId::OpenCompletePediaScreen:
    pushScreen(std::make_unique<ColonizopediaScreen>(
        gameState(), getGameData().get(), ColonizopediaCategory::Complete));
    break;
  case ActionId::CheatRevealMap: {
    const int humanNation = gameState().getHumanPlayerIndex();
    if (humanNation >= 0) {
      const uint8_t mask = static_cast<uint8_t>(0x10 << humanNation);
      const int mapW = gameState().getMapWidth();
      const int mapH = gameState().getMapHeight();
      for (int ty = 0; ty < mapH; ++ty) {
        for (int tx = 0; tx < mapW; ++tx) {
          auto t3 = gameState().getTile(3, tx, ty);
          t3.full |= mask;
          gameState().setTile(3, tx, ty, t3);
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
    std::cout << "Action not yet implemented: " << static_cast<int>(action.id)
              << std::endl;
    break;
  }
}

GameState &GameScreen::gameState() {
  assert(_gameState && "GameScreen requires a valid GameState");
  return *_gameState;
}

const GameState &GameScreen::gameState() const {
  assert(_gameState && "GameScreen requires a valid GameState");
  return *_gameState;
}

void GameScreen::updateMenuItemState() {}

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
  auto makeOpt = [](const char* text) {
      DialogSpec::Option opt;
      opt.text = text;
      return opt;
  };
  spec.options = {
      makeOpt("~T Toggle Hidden Terrain"),
      makeOpt("~C Close"),
  };
  spec.defaultOption = 1;
  spec.smallFont = true;
  spec.optionActivatedCallback = [this](Dialog &, int optionIndex) {
    if (optionIndex == 0) {
      _mapViewport.toggleHiddenTerrain();
      updateMenuItemState();
    }
  };

  setActiveDialog(getDialogManager()->createDialog(spec));
}

void GameScreen::openCheatToolsMenu(ActionId id) {
  if (!getDialogManager()) return;

  DialogSpec spec;
  spec.name = "CUP_CHEAT_TOOL";
  spec.smallFont = true;
  spec.compactOptionSpacing = true;
  spec.width = 210;

  auto makeOpt = [](const std::string &text) {
    DialogSpec::Option opt;
    opt.text = text;
    return opt;
  };

  std::string okLabel = "OK";
  std::string cancelLabel = "Cancel";
  if (getLabelManager()) {
    const std::string ok = getLabelManager()->getLabel("MISC", 46);
    if (!ok.empty()) okLabel = ok;
    const std::string ex = getLabelManager()->getLabel("MISC", 210);
    if (!ex.empty()) cancelLabel = ex;
  }

  switch (id) {
  case ActionId::CheatCreateUnit: {
    spec.lines = {"Create Unit at Cursor"};
    static const Colonize::UnitType kCreateTypes[] = {
        Colonize::UnitType::Colonist,
        Colonize::UnitType::Soldier,
        Colonize::UnitType::Pioneer,
        Colonize::UnitType::Scout,
        Colonize::UnitType::Dragoon,
        Colonize::UnitType::Missionary,
        Colonize::UnitType::WagonTrain,
        Colonize::UnitType::Artillery,
        Colonize::UnitType::Caravel,
        Colonize::UnitType::Frigate,
        Colonize::UnitType::Galleon,
        Colonize::UnitType::Privateer};
    std::vector<Colonize::UnitType> choices;
    for (auto ut : kCreateTypes) {
      std::string label = "Unit";
      if (getGameData()) {
        if (const auto *uInfo = getGameData()->getUnitByIndex(static_cast<int>(ut))) {
          label = uInfo->name;
        }
      }
      spec.options.push_back(makeOpt(label));
      choices.push_back(ut);
    }
    spec.options.push_back(makeOpt(cancelLabel));
    spec.optionActivatedCallback = [this, choices](Dialog &, int opt) {
      closeActiveDialog();
      if (opt >= 0 && opt < static_cast<int>(choices.size())) {
        const SDL_Point sel = _mapViewport.getSelectedTile();
        const int human = std::max(0, gameState().getHumanPlayerIndex());
        Colonize::UnitData u{};
        u.setMapPosition(static_cast<uint16_t>(sel.x),
                         static_cast<uint16_t>(sel.y));
        u.owner = static_cast<uint8_t>(human);
        u.type = static_cast<uint8_t>(choices[opt]);
        if (choices[opt] == Colonize::UnitType::Pioneer) {
          u.setPioneerTools(100);
        }
        const int newIdx = gameState().addUnit(u);
        if (newIdx >= 0) {
          gameState().updateUnitLayer1Bit(sel.x, sel.y);
          gameState().setActiveUnitIndex(newIdx);
          gameState().getHeader().viewMode = 0;
          _mapViewport.markMapDirty();
        }
      }
    };
    break;
  }
  case ActionId::CheatDebugInfoFlags: {
    spec.lines = {
        "Debug & Engine Flags",
        std::string("Classic Caps (300/100): ") +
            (gameState().isEnforceClassicLimitsEnabled() ? "ON" : "OFF")};
    spec.options.push_back(makeOpt("Toggle Classic Limits"));
    spec.options.push_back(makeOpt("Reveal Full Map"));
    spec.options.push_back(makeOpt(okLabel));
    spec.optionActivatedCallback = [this](Dialog &, int opt) {
      closeActiveDialog();
      if (opt == 0) {
        gameState().setEnforceClassicLimitsEnabled(
            !gameState().isEnforceClassicLimitsEnabled());
      } else if (opt == 1) {
        reduce(Action::fromShortcut(ActionId::CheatRevealMap));
      }
    };
    break;
  }
  case ActionId::CheatSetHumanPlayer: {
    spec.lines = {"Select Active Human Power"};
    const int cur = gameState().getHumanPlayerIndex();
    for (int i = 0; i < 4; ++i) {
      std::string nName = "Nation " + std::to_string(i);
      if (getGameData()) {
        if (const auto *c = getGameData()->getCountryByIndex(i)) {
          nName = c->name + (i == cur ? " *" : "");
        }
      }
      spec.options.push_back(makeOpt(nName));
    }
    spec.optionActivatedCallback = [this](Dialog &, int opt) {
      closeActiveDialog();
      if (opt >= 0 && opt < 4) {
        for (int i = 0; i < 4; ++i) {
          gameState().getPlayer(i).control = static_cast<uint8_t>(
              (i == opt) ? Colonize::PlayerControl::Human
                         : Colonize::PlayerControl::AI);
        }
        focusNextMovableUnit();
        _mapViewport.markMapDirty();
      }
    };
    break;
  }
  case ActionId::CheatKillIndians: {
    spec.lines = {"Remove all Native American villages and braves?"};
    spec.options.push_back(makeOpt(okLabel));
    spec.options.push_back(makeOpt(cancelLabel));
    spec.optionActivatedCallback = [this](Dialog &, int opt) {
      closeActiveDialog();
      if (opt == 0) {
        auto &units = gameState().getUnits();
        for (int i = static_cast<int>(units.size()) - 1; i >= 0; --i) {
          if (units[i].type != 0xFF && units[i].owner >= 4) {
            gameState().removeUnit(i);
          }
        }
        gameState().getTribes().clear();
        _mapViewport.markMapDirty();
      }
    };
    break;
  }
  case ActionId::CheatAdvanceRevolutionStatus: {
    spec.lines = {
        "Advance Revolution Status",
        std::string("Current Revolution State: ") +
            (gameState().isRevolution() ? "Active War" : "Colonial")};
    spec.options.push_back(makeOpt("Set 100% SoL in Colonies"));
    spec.options.push_back(makeOpt("Clear REF Units (if at war)"));
    spec.options.push_back(makeOpt(cancelLabel));
    spec.optionActivatedCallback = [this](Dialog &, int opt) {
      closeActiveDialog();
      const int human = gameState().getHumanPlayerIndex();
      if (opt == 0) {
        for (auto &col : gameState().getColonies()) {
          if (col.nation == static_cast<uint8_t>(human)) {
            col.rebelDividend = 100;
            col.rebelDivisor = 100;
          }
        }
        if (human >= 0) {
          gameState().getHeader().rebelSentimentPercent = 100;
        }
      } else if (opt == 1) {
        auto &units = gameState().getUnits();
        for (int i = static_cast<int>(units.size()) - 1; i >= 0; --i) {
          if (units[i].type != 0xFF && UnitActionSystem::isREFUnit(gameState(), units[i])) {
            gameState().removeUnit(i);
          }
        }
        for (int t = 0; t < 4; ++t) {
          gameState().setExpeditionaryForce(t, 0);
        }
      }
      _mapViewport.markMapDirty();
    };
    break;
  }
  case ActionId::CheatSoundTest: {
    spec.lines = {"Audio & Sound Test"};
    spec.options.push_back(makeOpt("Play Ship Bell SFX"));
    spec.options.push_back(makeOpt("Play Colony Founded SFX"));
    spec.options.push_back(makeOpt("Play Artillery Combat SFX"));
    spec.options.push_back(makeOpt("Play Tea Party SFX"));
    spec.options.push_back(makeOpt("Cycle Colonial Music"));
    spec.options.push_back(makeOpt(okLabel));
    spec.optionActivatedCallback = [this](Dialog &, int opt) {
      if (getSoundManager()) {
        if (opt == 0) getSoundManager()->playSound(Colonize::SoundId::NavalCombat);
        else if (opt == 1) getSoundManager()->playSound(Colonize::SoundId::ColonyFounded);
        else if (opt == 2) getSoundManager()->playSound(Colonize::SoundId::SmallCannonClose);
        else if (opt == 3) getSoundManager()->playSound(Colonize::SoundId::GoodsBoycottTeaParty);
        else if (opt == 4) {
          getSoundManager()->clearManualTrackOverride();
          getSoundManager()->updateMusicScheduler(MusicContext::Colonial);
        }
      }
      if (opt >= 5) closeActiveDialog();
    };
    break;
  }
  case ActionId::CheatMemoryCheck: {
    int activeUnits = 0;
    for (const auto &u : gameState().getUnits()) {
      if (u.type != 0xFF) activeUnits++;
    }
    const int human = std::max(0, gameState().getHumanPlayerIndex());
    spec.lines = {
        "Engine State & Memory Check",
        "Turn " + std::to_string(gameState().getTurn()) + " (" +
            std::to_string(gameState().getYear()) + ")",
        "Units: " + std::to_string(activeUnits) +
            " / " + std::to_string(gameState().getEffectiveMaxUnits()),
        "Colonies: " + std::to_string(gameState().getColonies().size()) +
            " / " + std::to_string(gameState().getEffectiveMaxColonies()),
        "Tribes: " + std::to_string(gameState().getTribes().size()) +
            ", Gold: " + std::to_string(gameState().getGold(static_cast<Colonize::Nation>(human)))};
    spec.options.push_back(makeOpt(okLabel));
    spec.optionActivatedCallback = [this](Dialog &, int) { closeActiveDialog(); };
    break;
  }
  case ActionId::CheatShowStrategy: {
    spec.lines = {"Continental Strategy Summary"};
    for (int n = 0; n < 4; ++n) {
      std::string name = "Nation " + std::to_string(n);
      if (getGameData()) {
        if (const auto *c = getGameData()->getCountryByIndex(n)) {
          name = c->name;
        }
      }
      int cols = 0, units = 0;
      for (const auto &c : gameState().getColonies()) if (c.nation == n) cols++;
      for (const auto &u : gameState().getUnits()) if (u.type != 0xFF && u.owner == n) units++;
      spec.lines.push_back(name + ": " + std::to_string(cols) + " colonies, " +
                           std::to_string(units) + " units, " +
                           std::to_string(gameState().getGold(static_cast<Colonize::Nation>(n))) + "g");
    }
    spec.options.push_back(makeOpt(okLabel));
    spec.optionActivatedCallback = [this](Dialog &, int) { closeActiveDialog(); };
    break;
  }
  case ActionId::CheatShowColonySites: {
    spec.lines = {"Top Nearby Colony Sites"};
    const SDL_Point center = _mapViewport.getSelectedTile();
    struct SiteScore { int x, y, score; };
    std::vector<SiteScore> sites;
    const int mw = gameState().getMapWidth();
    const int mh = gameState().getMapHeight();
    for (int dy = -12; dy <= 12; ++dy) {
      for (int dx = -12; dx <= 12; ++dx) {
        const int x = center.x + dx;
        const int y = center.y + dy;
        if (x <= 1 || x >= mw - 2 || y <= 1 || y >= mh - 2) continue;
        if (MovementSystem::isWaterTile(gameState(), x, y)) continue;
        int sc = 0;
        if (UnitActionSystem::isCoastalTile(gameState(), x, y)) sc += 3;
        if (Colony::getPrimeResourceAtTile(x, y, gameState(), getGameData().get()) >= 0) sc += 3;
        if ((gameState().getTile(0, x, y).full & 0x18) == 0) sc += 1;
        if (sc >= 3) sites.push_back({x, y, sc});
      }
    }
    std::sort(sites.begin(), sites.end(), [](const SiteScore &a, const SiteScore &b) {
      return a.score > b.score;
    });
    if (sites.size() > 5) sites.resize(5);
    for (const auto &s : sites) {
      spec.options.push_back(makeOpt("(" + std::to_string(s.x) + "," + std::to_string(s.y) + ") Score " + std::to_string(s.score)));
    }
    spec.options.push_back(makeOpt(cancelLabel));
    spec.optionActivatedCallback = [this, sites](Dialog &, int opt) {
      closeActiveDialog();
      if (opt >= 0 && opt < static_cast<int>(sites.size())) {
        gameState().getHeader().viewMode = 1;
        gameState().setActiveUnitIndex(-1);
        _mapViewport.setSelectedTile(sites[opt].x, sites[opt].y);
        _mapViewport.centerOnSelectedTile();
        _mapViewport.markMapDirty();
      }
    };
    break;
  }
  case ActionId::CheatTestRoutine: {
    const int score = getGameData()
        ? gameState().calculateFinalScore(gameState().getHumanNation(), *getGameData())
        : 0;
    spec.lines = {
        "System Diagnostics",
        "GameData loaded: " + std::string(getGameData() ? "Yes" : "No"),
        "Units defined: " + std::to_string(getGameData() ? getGameData()->getUnits().size() : 0),
        "Cargos defined: " + std::to_string(getGameData() ? getGameData()->getCargos().size() : 0),
        "Current Colonization Rating: " + std::to_string(score) + "%"};
    spec.options.push_back(makeOpt(okLabel));
    spec.optionActivatedCallback = [this](Dialog &, int) { closeActiveDialog(); };
    break;
  }
  default:
    return;
  }

  setActiveDialog(getDialogManager()->createDialog(spec));
  _mapViewport.markMapDirty();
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
  if (!cursorSheet || !cursorSheet->data ||
      cursorSheet->data->getSpriteCount() < 2) {
    return;
  }

  const auto &sprite = cursorSheet->data->getSprite(1);
  const int width = sprite.getWidth();
  const int height = sprite.getHeight();
  if (width <= 0 || height <= 0) {
    return;
  }

  SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32,
                                                        SDL_PIXELFORMAT_RGBA32);
  if (!surface) {
    return;
  }

  const auto &pixels = sprite.getPixels();
  uint32_t *dst = static_cast<uint32_t *>(surface->pixels);
  const auto &pal = *getPalette();

  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      uint8_t colorIdx = pixels[y * width + x];
      if (colorIdx == 0xFF) {
        dst[y * (surface->pitch / 4) + x] = 0;
      } else {
        const auto c = pal.getColor(colorIdx);
        dst[y * (surface->pitch / 4) + x] =
            SDL_MapRGBA(surface->format, c.r, c.g, c.b, 255);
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

void GameScreen::executeDragMove(int targetX, int targetY, bool goToEurope) {
  if (isUnitMoveAnimating()) {
    return;
  }
  const int activeUnit = gameState().getActiveUnitIndex();
  if (activeUnit < 0 || !getGameData()) {
    return;
  }
  auto *u = gameState().getUnit(activeUnit);
  if (!u || u->type == 0xFF) {
    return;
  }
  if (u->x == targetX && u->y == targetY) {
    return;
  }

  // Adjacent drags use the same step/combat/diplomacy/landfall handler as keyboard movement.
  if (!goToEurope &&
      std::abs(static_cast<int>(u->x) - targetX) <= 1 &&
      std::abs(static_cast<int>(u->y) - targetY) <= 1) {
    tryMoveActiveUnitStep(targetX - static_cast<int>(u->x),
                          targetY - static_cast<int>(u->y));
    return;
  }

  const bool isNaval = MovementSystem::isNavalUnit(*getGameData(), u->type);
  const bool targetIsLand =
      !MovementSystem::isWaterTile(gameState(), targetX, targetY);
  const auto *targetColony = gameState().getColonyAt(targetX, targetY);
  const bool isFriendlyColony =
      (targetColony != nullptr && targetColony->nation == u->owner);
  auto contained = isNaval ? MovementSystem::getContainedUnits(
                                 gameState(), *getGameData(), activeUnit)
                           : std::vector<int>{};

  if (isNaval && targetIsLand && !isFriendlyColony && !contained.empty() &&
      MovementSystem::canMakeLandfallAt(gameState(), targetX, targetY,
                                        u->owner)) {
    if (std::abs(static_cast<int>(u->x) - targetX) <= 1 &&
        std::abs(static_cast<int>(u->y) - targetY) <= 1) {
      promptLandfallDialog(activeUnit, targetX, targetY);
      return;
    }

    auto path = MovementSystem::findPathToAdjacentWater(
        gameState(), *getGameData(), *u, targetX, targetY);
    if (path.empty()) {
      return;
    }

    const auto dest = path.back();
    const auto firstStep = path.front();
    const CombatIntent firstIntent = CombatSystem::checkCombatIntent(
        gameState(), *getGameData(), activeUnit, firstStep.x, firstStep.y);
    if (firstIntent.status != CombatIntentStatus::None) {
      return;
    }
    u->order = UnitActionSystem::kOrderGoTo;
    u->setGoToEurope(false);
    u->setGotoTarget(static_cast<uint16_t>(dest.x),
                     static_cast<uint16_t>(dest.y));

    std::vector<SDL_Point> remainingSteps(path.begin() + 1, path.end());

    startUnitMoveAnimation(activeUnit, u->x, u->y, firstStep.x, firstStep.y,
                           remainingSteps, true, dest.x, dest.y, true, targetX,
                           targetY);
    return;
  }

  // Reachability check
  auto path = MovementSystem::findPath(gameState(), *getGameData(), *u, targetX,
                                       targetY);
  if (path.empty()) {
    return;
  }

  const auto firstStep = path.front();
  const CombatIntent firstIntent = CombatSystem::checkCombatIntent(
      gameState(), *getGameData(), activeUnit, firstStep.x, firstStep.y);
  if (firstIntent.status != CombatIntentStatus::None) {
    return;
  }

  // Set multi-turn movement order
  u->order = UnitActionSystem::kOrderGoTo;
  u->setGotoTarget(static_cast<uint16_t>(targetX),
                   static_cast<uint16_t>(targetY));
  u->setGoToEurope(goToEurope);

  std::vector<SDL_Point> remainingSteps(path.begin() + 1, path.end());

  startUnitMoveAnimation(activeUnit, u->x, u->y, firstStep.x, firstStep.y,
                         remainingSteps, true, targetX, targetY,
                         false, -1, -1, false, false, goToEurope);
}

bool GameScreen::tryMoveActiveUnitStep(int dx, int dy) {
  if (isUnitMoveAnimating()) {
    return false;
  }
  if (gameState().getHeader().viewMode != 0) {
    const SDL_Point sel = _mapViewport.getSelectedTile();
    const int nx = std::clamp(sel.x + dx, 0, gameState().getMapWidth() - 1);
    const int ny = std::clamp(sel.y + dy, 0, gameState().getMapHeight() - 1);
    _mapViewport.setSelectedTile(nx, ny);
    _mapViewport.centerOnSelectedTile();
    _mapViewport.markMapDirty();
    return true;
  }
  const int activeUnit = gameState().getActiveUnitIndex();
  if (activeUnit >= 0 && getGameData()) {
    const auto *u = gameState().getUnit(activeUnit);
    if (u && MovementSystem::hasMovesRemaining(*getGameData(), *u, gameState())) {
      const int targetX = u->x + dx;
      const int targetY = u->y + dy;
      if (targetX >= 0 && targetX < gameState().getMapWidth() &&
          targetY >= 0 && targetY < gameState().getMapHeight()) {
        const CombatIntent intent = CombatSystem::checkCombatIntent(
            gameState(), *getGameData(), activeUnit, targetX, targetY);
        if (intent.status == CombatIntentStatus::PeaceTreatyPrompt) {
          if (intent.targetColonyIndex >= 0 && _aiTurnManager && getGameData()) {
            auto focusScoutOrVisitorIfDone = [this]() {
              const int curActive = gameState().getActiveUnitIndex();
              const auto *su = (curActive >= 0) ? gameState().getUnit(curActive) : nullptr;
              const auto gd = getGameData();
              const int maxSP =
                  (su && gd)
                      ? MovementSystem::getMaxSubPoints(*gd, *su, gameState())
                      : 0;
              if (!su || su->type == 0xFF || su->moves >= maxSP) {
                focusNextMovableUnit();
              }
            };
            if (u->type == static_cast<uint8_t>(Colonize::UnitType::Scout)) {
              auto rep = _aiTurnManager->handleScoutColonyEntry(
                  gameState(), *getGameData(), activeUnit,
                  intent.targetColonyIndex);
              if (!rep.prompts.empty()) {
                auto prompt = rep.prompts.front();
                auto origOnResponse = prompt.onResponse;
                prompt.onResponse = [this, activeUnit, targetX, targetY, intent,
                                     origOnResponse,
                                     focusScoutOrVisitorIfDone](int opt) {
                  if (opt == 0 && _aiTurnManager && getGameData()) {
                    if (origOnResponse) {
                      origOnResponse(0);
                    }
                    if (gameState().isRevolution()) {
                      auto msg = getDialogManager()
                                     ? getDialogManager()->createDialog(
                                           "NOMAYORSDURINGREV")
                                     : nullptr;
                      if (msg) {
                        msg->setPortraitAsset("MSS3.SS");
                        _activeDialogOnDismiss = focusScoutOrVisitorIfDone;
                        setActiveDialog(std::move(msg));
                      } else {
                        focusScoutOrVisitorIfDone();
                      }
                      return;
                    }
                    auto aud = _aiTurnManager->openEuropeanAudience(
                        gameState(), *getGameData(), intent.targetNation,
                        gameState().getHumanPlayerIndex());
                    if (!aud.prompts.empty()) {
                      presentAIDiplomacyPrompt(aud.prompts.front(),
                                               focusScoutOrVisitorIfDone);
                    } else {
                      focusScoutOrVisitorIfDone();
                    }
                  } else if (opt == 1) {
                    if (origOnResponse) {
                      origOnResponse(1);
                    }
                    const int humanNation = gameState().getHumanPlayerIndex();
                    if (_aiTurnManager && humanNation >= 0 &&
                        intent.targetNation < 4) {
                      const auto &dlgKey =
                          _aiTurnManager->getBlackboard()
                              .nations[intent.targetNation]
                              .diplomacyWith[humanNation]
                              .lastOutcomeDialog;
                      if (dlgKey == "LOSTOURSCOUTS") {
                        AI::AIDiplomacyPrompt lost;
                        lost.kind =
                            AI::AIDiplomacyPromptKind::EuropeanTradeVisit;
                        lost.dialogName = "LOSTOURSCOUTS";
                        lost.advisorAsset = "MSS3.SS";
                        if (getGameData()) {
                          const auto *c = getGameData()->getCountryByIndex(
                              intent.targetNation);
                          const auto *col = gameState().getColony(
                              intent.targetColonyIndex);
                          lost.stringTokens = {c ? c->nationality : "",
                                               col ? col->name : ""};
                        }
                        presentAIDiplomacyPrompt(lost,
                                                 focusScoutOrVisitorIfDone);
                        return;
                      }
                    }
                    focusScoutOrVisitorIfDone();
                  } else if (opt == 2) {
                    if (gameState().isRevolution()) {
                      if (origOnResponse)
                        origOnResponse(2);
                      auto msg = getDialogManager()
                                     ? getDialogManager()->createDialog(
                                           "NOWARSDURINGREV")
                                     : nullptr;
                      if (msg) {
                        msg->setPortraitAsset("MSS3.SS");
                        _activeDialogOnDismiss = focusScoutOrVisitorIfDone;
                        setActiveDialog(std::move(msg));
                      } else {
                        focusScoutOrVisitorIfDone();
                      }
                      return;
                    }
                    CombatSystem::setWar(
                        gameState(),
                        static_cast<uint8_t>(gameState().getHumanNation()),
                        intent.targetNation, true);
                    executeCombatEncounter(activeUnit, targetX, targetY,
                                           intent);
                  } else {
                    if (origOnResponse) {
                      origOnResponse(opt);
                    } else if (auto *sc = gameState().getUnit(activeUnit)) {
                      sc->moves = 255;
                    }
                    focusScoutOrVisitorIfDone();
                  }
                };
                presentAIDiplomacyPrompt(prompt);
                return true;
              }
            } else {
              const auto ut = static_cast<Colonize::UnitType>(u->type);
              const bool isUnarmedTransport =
                  ut == Colonize::UnitType::WagonTrain ||
                  ut == Colonize::UnitType::Caravel ||
                  ut == Colonize::UnitType::Merchantman ||
                  ut == Colonize::UnitType::Galleon;
              if (isUnarmedTransport) {
                auto rep = _aiTurnManager->handleMerchantColonyEntry(
                    gameState(), *getGameData(), activeUnit,
                    intent.targetColonyIndex);
                if (!rep.prompts.empty()) {
                  presentAIDiplomacyPrompt(rep.prompts.front(),
                                           focusScoutOrVisitorIfDone);
                  return true;
                }
              }
            }
          }
          promptPeaceTreatyDialog(activeUnit, targetX, targetY, intent);
          return true;
        }
        if (intent.status == CombatIntentStatus::IndianAttackPrompt &&
            intent.targetVillageIndex < 0) {
          if (!MovementSystem::isNavalUnit(*getGameData(), u->type)) {
            auto contactRes = TurnSystem::checkMapExploreMilestonesWithContacts(
                gameState(), u->x, u->y, false, static_cast<int>(u->owner));
            if (!contactRes.newlyMetTribes.empty()) {
              const int targetNorm = static_cast<int>(
                  NativeSystem::getNormalizedNation(intent.targetNation));
              const bool metTargetTribe =
                  std::find(contactRes.newlyMetTribes.begin(),
                            contactRes.newlyMetTribes.end(),
                            targetNorm) != contactRes.newlyMetTribes.end();
              auto afterContacts = [this, activeUnit, targetX, targetY, intent,
                                    metTargetTribe]() {
                const int humanIdx = gameState().getHumanPlayerIndex();
                if (humanIdx >= 0 &&
                    CombatSystem::isAtWar(gameState(),
                                          static_cast<uint8_t>(humanIdx),
                                          intent.targetNation)) {
                  executeCombatEncounter(activeUnit, targetX, targetY, intent);
                } else if (!metTargetTribe) {
                  promptIndianAttackDialog(activeUnit, targetX, targetY,
                                           intent);
                }
              };
              if (contactRes.woodcut.has_value()) {
                _preserveActiveFocusOnResume = true;
                pushScreen(std::make_unique<WoodcutScreen>(
                    *contactRes.woodcut, "", "",
                    [this, tribes = std::move(contactRes.newlyMetTribes),
                     afterContacts]() mutable {
                      presentNativeFirstContactQueue(std::move(tribes),
                                                     afterContacts);
                    }));
              } else {
                presentNativeFirstContactQueue(
                    std::move(contactRes.newlyMetTribes), afterContacts);
              }
              return true;
            }
            if (contactRes.woodcut.has_value()) {
              _preserveActiveFocusOnResume = true;
              pushScreen(std::make_unique<WoodcutScreen>(
                  *contactRes.woodcut, "", "",
                  [this, activeUnit, targetX, targetY, intent]() {
                    promptIndianAttackDialog(activeUnit, targetX, targetY,
                                             intent);
                  }));
              return true;
            }
          }
          promptIndianAttackDialog(activeUnit, targetX, targetY, intent);
          return true;
        }
        if (intent.status == CombatIntentStatus::AttackHostileUnit ||
            intent.status == CombatIntentStatus::AttackHostileColony ||
            intent.status == CombatIntentStatus::AttackHostileVillage) {
          if ((intent.status == CombatIntentStatus::AttackHostileUnit ||
               intent.status == CombatIntentStatus::AttackHostileVillage) &&
              !MovementSystem::isNavalUnit(*getGameData(), u->type)) {
            auto contactRes = TurnSystem::checkMapExploreMilestonesWithContacts(
                gameState(), u->x, u->y, false, static_cast<int>(u->owner));
            if (!contactRes.newlyMetTribes.empty()) {
              auto afterContacts = [this, activeUnit, targetX, targetY, intent]() {
                executeCombatEncounter(activeUnit, targetX, targetY, intent);
              };
              if (contactRes.woodcut.has_value()) {
                _preserveActiveFocusOnResume = true;
                pushScreen(std::make_unique<WoodcutScreen>(
                    *contactRes.woodcut, "", "",
                    [this, tribes = std::move(contactRes.newlyMetTribes),
                     afterContacts]() mutable {
                      presentNativeFirstContactQueue(std::move(tribes),
                                                     afterContacts);
                    }));
              } else {
                presentNativeFirstContactQueue(
                    std::move(contactRes.newlyMetTribes), afterContacts);
              }
              return true;
            }
            if (contactRes.woodcut.has_value()) {
              _preserveActiveFocusOnResume = true;
              pushScreen(std::make_unique<WoodcutScreen>(
                  *contactRes.woodcut, "", "",
                  [this, activeUnit, targetX, targetY, intent]() {
                    executeCombatEncounter(activeUnit, targetX, targetY, intent);
                  }));
              return true;
            }
          }
          executeCombatEncounter(activeUnit, targetX, targetY, intent);
          return true;
        }
        if (intent.status == CombatIntentStatus::InvalidPrivateer) {
          openDialogByName("SHIPCOMBAT");
          return true;
        }
        if (intent.status == CombatIntentStatus::CannotAttack) {
          openDialogByName("CANNOTATTACK");
          return true;
        }

        if (MovementSystem::canTraverse(gameState(), *getGameData(), *u,
                                        targetX, targetY)) {
          startUnitMoveAnimation(activeUnit, u->x, u->y, targetX, targetY, {},
                                 false);
          return true;
        } else if (MovementSystem::isNavalUnit(*getGameData(), u->type) &&
                   !MovementSystem::isWaterTile(gameState(), targetX,
                                                targetY)) {
          auto contained = MovementSystem::getContainedUnits(
              gameState(), *getGameData(), activeUnit);
          if (!contained.empty() &&
              MovementSystem::canMakeLandfallAt(gameState(), targetX, targetY,
                                                u->owner)) {
            promptLandfallDialog(activeUnit, targetX, targetY);
            return true;
          }
        }
      }
    }
  }
  return false;
}

void GameScreen::getEffectiveMoveDurations(float &outTranslationSec,
                                             float &outPauseSec) const {
  const bool fastSlide = gameState().isFastPieceSlideEnabled();
  int configuredMs =
      static_cast<int>(getUnitMoveTranslationDurationMs(fastSlide));
  if (const auto *cfg = getClientConfig()) {
    configuredMs =
        fastSlide ? cfg->getUnitFastMoveSpeedMs() : cfg->getUnitMoveSpeedMs();
  }
  outTranslationSec = static_cast<float>(configuredMs) / 1000.0f;
  outPauseSec = std::min(kUnitMoveStepPauseDurationSec, outTranslationSec * 0.4f);

  if (const auto *cfg = getClientConfig()) {
    switch (cfg->getUnitAnimationSpeed()) {
    case UnitAnimationSpeed::Fast:
      outTranslationSec = std::min(outTranslationSec, 0.150f);
      outPauseSec = std::min(outPauseSec, 0.060f);
      break;
    case UnitAnimationSpeed::Instant:
      outTranslationSec = 0.001f;
      outPauseSec = 0.0f;
      break;
    case UnitAnimationSpeed::Classic:
    default:
      break;
    }
  }
}

void GameScreen::startUnitMoveAnimation(
    int unitIndex, int fromX, int fromY, int toX, int toY,
    const std::vector<SDL_Point> &remainingSteps, bool isGoTo, int gotoTargetX,
    int gotoTargetY, bool isLandfall, int landfallTargetX,
    int landfallTargetY, bool isTradeRoute, bool tradeRouteToEurope,
    bool goToEurope) {
  _moveAnim.unitIndex = unitIndex;
  _moveAnim.fromX = fromX;
  _moveAnim.fromY = fromY;
  _moveAnim.toX = toX;
  _moveAnim.toY = toY;
  _moveAnim.elapsed = 0.0f;
  getEffectiveMoveDurations(_moveAnim.translationDuration, _moveAnim.pauseDuration);
  _moveAnim.remainingSteps = remainingSteps;
  _moveAnim.isGoTo = isGoTo;
  _moveAnim.goToEurope = goToEurope;
  _moveAnim.isTradeRoute = isTradeRoute;
  _moveAnim.tradeRouteToEurope = tradeRouteToEurope;
  _moveAnim.wasBlocked = false;
  _moveAnim.gotoTargetX = (gotoTargetX >= 0) ? gotoTargetX : toX;
  _moveAnim.gotoTargetY = (gotoTargetY >= 0) ? gotoTargetY : toY;
  _moveAnim.isLandfall = isLandfall;
  _moveAnim.landfallTargetX = landfallTargetX;
  _moveAnim.landfallTargetY = landfallTargetY;
  _moveAnim.pendingRumor = {};
  _moveAnim.pendingVillageIndex = -1;
  _moveAnim.villageUnitIndex = -1;
  _moveAnim.pendingSailHome = false;
  _moveAnim.sailHomeUnitIndex = -1;
  _moveAnim.pendingAutoSailEurope = false;
  _moveAnim.pendingLandfall = false;
  _moveAnim.landfallUnitIndex = -1;
  _moveAnim.pendingTreasureUnitIndex = -1;
  _moveAnim.pendingTreasureColonyIndex = -1;
  _moveAnim.pendingBombardment = false;
  _moveAnim.pendingBombardResult = {};
  _moveAnim.pendingWoodcut.reset();
  _moveAnim.pendingNativeContacts.clear();
  _moveAnim.phase = UnitMoveAnimation::Phase::Translating;

  // Unit begins translating from current cell; do not advance selection or mark
  // map dirty yet
  _mapViewport.setAnimatingUnit(unitIndex, static_cast<float>(fromX),
                                static_cast<float>(fromY));

  if (const auto *u = gameState().getUnit(unitIndex)) {
    const auto ut = static_cast<Colonize::UnitType>(u->type);
    if (ut == Colonize::UnitType::WagonTrain) {
      playSound(Colonize::SoundId::WagonTrain, 0.7f);
    }
  }
}

void GameScreen::updateUnitMoveAnimation(float deltaTime) {
  if (!_moveAnim.isActive() || !getGameData()) {
    return;
  }
  auto *u = gameState().getUnit(_moveAnim.unitIndex);
  if (!u || u->type == 0xFF) {
    finishUnitMoveAnimation();
    return;
  }

  _moveAnim.elapsed += deltaTime;

  if (_moveAnim.phase == UnitMoveAnimation::Phase::Translating) {
    if (_moveAnim.elapsed < _moveAnim.translationDuration) {
      // Smoothly interpolate position at full 60 FPS without rebuilding static
      // map texture
      const float curX = _moveAnim.getCurrentTileX();
      const float curY = _moveAnim.getCurrentTileY();
      _mapViewport.setAnimatingUnit(_moveAnim.unitIndex, curX, curY);
    } else {
      // Arrived at destination tile: execute move and reveal tiles
      auto res = MovementSystem::executeMove(gameState(), *getGameData(),
                                             _moveAnim.unitIndex, _moveAnim.toX,
                                             _moveAnim.toY);

      if (res.status == MoveResultStatus::Success ||
          res.status == MoveResultStatus::Boarded ||
          res.status == MoveResultStatus::Disembarked ||
          res.status == MoveResultStatus::EnteredIndianVillage ||
          res.status == MoveResultStatus::LostCityDiscovered) {

        _mapViewport.setSelectedTile(_moveAnim.toX, _moveAnim.toY);
        _mapViewport.centerOnSelectedTile();

        const bool destroyedByRumor =
            (res.status == MoveResultStatus::LostCityDiscovered &&
             (res.rumor.type == RumorOutcomeType::UnitVanished ||
              res.rumor.type == RumorOutcomeType::SacredBurialAmbush));
        if (destroyedByRumor) {
          _mapViewport.clearAnimatingUnit();
          _mapViewport.markMapDirty();
          _moveAnim.pendingRumor = res.rumor;
          _moveAnim.remainingSteps.clear();
          finishUnitMoveAnimation();
          return;
        }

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
          const auto *villageUnit = gameState().getUnit(_moveAnim.unitIndex);
          if (villageUnit) {
            _moveAnim.pendingVillagePreEntryMoves =
                std::max(0, static_cast<int>(villageUnit->moves) - res.subPointsConsumed);
            _moveAnim.toX = villageUnit->x;
            _moveAnim.toY = villageUnit->y;
            _mapViewport.setSelectedTile(villageUnit->x, villageUnit->y);
            _mapViewport.setAnimatingUnit(_moveAnim.unitIndex,
                                          static_cast<float>(villageUnit->x),
                                          static_cast<float>(villageUnit->y));
          }
        }
        if (res.status == MoveResultStatus::LostCityDiscovered) {
          _moveAnim.pendingRumor = res.rumor;
        }
        if (res.reachedHighSeas) {
          const auto *muSail = gameState().getUnit(_moveAnim.unitIndex);
          const bool goToEuroActive =
              _moveAnim.goToEurope ||
              (_moveAnim.isGoTo && muSail && muSail->isGoToEurope());
          if (goToEuroActive) {
            const bool curIsPacific =
                muSail && MovementSystem::isPacificTile(gameState(), muSail->x, muSail->y);
            const bool targetIsPacific =
                !muSail || MovementSystem::isPacificTile(gameState(), muSail->getGotoX(), muSail->getGotoY());
            if (!curIsPacific || targetIsPacific || _moveAnim.remainingSteps.empty()) {
              _moveAnim.pendingAutoSailEurope = true;
              _moveAnim.remainingSteps.clear();
            }
          } else if (!(_moveAnim.isTradeRoute && _moveAnim.tradeRouteToEurope)) {
            _moveAnim.pendingSailHome = true;
            _moveAnim.sailHomeUnitIndex = _moveAnim.unitIndex;
          }
        }
        if (res.enteredColonyIndex >= 0) {
          auto *mu = gameState().getUnit(_moveAnim.unitIndex);
          if (mu &&
              mu->type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) {
            const auto &col = gameState().getColonies()[res.enteredColonyIndex];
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
        if (!res.wasBombarded) {
          const auto *mu = gameState().getUnit(_moveAnim.unitIndex);
          if (mu && mu->type != 0xFF) {
            const bool isNaval =
                MovementSystem::isNavalUnit(*getGameData(), mu->type);
            int checkX = mu->x;
            int checkY = mu->y;
            if (res.status == MoveResultStatus::EnteredIndianVillage &&
                res.villageIndex >= 0 &&
                res.villageIndex <
                    static_cast<int>(gameState().getTribes().size())) {
              const auto &village = gameState().getTribes()[res.villageIndex];
              checkX = village.x;
              checkY = village.y;
            }
            auto contactRes = TurnSystem::checkMapExploreMilestonesWithContacts(
                gameState(), checkX, checkY, isNaval,
                static_cast<int>(mu->owner));
            if (contactRes.woodcut.has_value()) {
              if (!_moveAnim.pendingWoodcut.has_value()) {
                _moveAnim.pendingWoodcut = *contactRes.woodcut;
              } else {
                _queuedWoodcuts.push_back(*contactRes.woodcut);
              }
              _moveAnim.remainingSteps.clear();
            }
            for (int tId : contactRes.newlyMetTribes) {
              if (std::find(_moveAnim.pendingNativeContacts.begin(),
                            _moveAnim.pendingNativeContacts.end(),
                            tId) == _moveAnim.pendingNativeContacts.end()) {
                _moveAnim.pendingNativeContacts.push_back(tId);
              }
              _moveAnim.remainingSteps.clear();
            }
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
        _moveAnim.wasBlocked = true;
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
      if (u && MovementSystem::hasMovesRemaining(*getGameData(), *u, gameState()) &&
          !_moveAnim.remainingSteps.empty()) {
        SDL_Point nextStep = _moveAnim.remainingSteps.front();
        _moveAnim.remainingSteps.erase(_moveAnim.remainingSteps.begin());

        bool stepAllowed = MovementSystem::canTraverse(
            gameState(), *getGameData(), *u, nextStep.x, nextStep.y);
        if (stepAllowed && (_moveAnim.isGoTo || _moveAnim.isTradeRoute)) {
          const CombatIntent intent = CombatSystem::checkCombatIntent(
              gameState(), *getGameData(), _moveAnim.unitIndex, nextStep.x,
              nextStep.y);
          if (intent.status != CombatIntentStatus::None) {
            stepAllowed = false;
          }
        }
        if (stepAllowed) {
          _moveAnim.fromX = _moveAnim.toX;
          _moveAnim.fromY = _moveAnim.toY;
          _moveAnim.toX = nextStep.x;
          _moveAnim.toY = nextStep.y;
          _moveAnim.elapsed = 0.0f;
          getEffectiveMoveDurations(_moveAnim.translationDuration,
                                    _moveAnim.pauseDuration);
          _moveAnim.phase = UnitMoveAnimation::Phase::Translating;

          _mapViewport.setAnimatingUnit(_moveAnim.unitIndex,
                                        static_cast<float>(_moveAnim.fromX),
                                        static_cast<float>(_moveAnim.fromY));
          return;
        }
        _moveAnim.wasBlocked = true;
      }

      finishUnitMoveAnimation();
    }
  }
}

void GameScreen::cancelUnitMoveAnimation() {
  _moveAnim = UnitMoveAnimation{};
  _mapViewport.clearAnimatingUnit();
}

void GameScreen::finishUnitMoveAnimation() {
  if (!_moveAnim.isActive()) {
    _mapViewport.clearAnimatingUnit();
    return;
  }

  std::optional<WoodcutEvent> pendingWoodcut = _moveAnim.pendingWoodcut;
  _moveAnim.pendingWoodcut.reset();
  std::vector<int> pendingNativeContacts =
      std::move(_moveAnim.pendingNativeContacts);
  _moveAnim.pendingNativeContacts.clear();

  _mapViewport.clearAnimatingUnit();

  auto rumor = _moveAnim.pendingRumor;
  _moveAnim.pendingRumor = {};
  const int villageIdx = _moveAnim.pendingVillageIndex;
  const int villageUnit = _moveAnim.villageUnitIndex;
  const int villagePreEntryMoves = _moveAnim.pendingVillagePreEntryMoves;
  _moveAnim.pendingVillageIndex = -1;
  _moveAnim.villageUnitIndex = -1;
  _moveAnim.pendingVillagePreEntryMoves = -1;
  const bool sailHome = _moveAnim.pendingSailHome;
  const int sailHomeUnit = _moveAnim.sailHomeUnitIndex;
  _moveAnim.pendingSailHome = false;
  _moveAnim.sailHomeUnitIndex = -1;
  const bool autoSailEurope = _moveAnim.pendingAutoSailEurope;
  _moveAnim.pendingAutoSailEurope = false;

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

  const bool isGoTo = _moveAnim.isGoTo;
  const bool isTradeRoute = _moveAnim.isTradeRoute;
  const bool wasBlocked = _moveAnim.wasBlocked;
  const int gotoTargetX = _moveAnim.gotoTargetX;
  const int gotoTargetY = _moveAnim.gotoTargetY;
  const int finishedUnitIndex = _moveAnim.unitIndex;

  _moveAnim.phase = UnitMoveAnimation::Phase::None;
  _moveAnim.unitIndex = -1;
  _moveAnim.remainingSteps.clear();
  _moveAnim.isGoTo = false;
  _moveAnim.goToEurope = false;
  _moveAnim.isTradeRoute = false;
  _moveAnim.tradeRouteToEurope = false;
  _moveAnim.wasBlocked = false;

  bool shouldFocusNext = false;
  TradeRouteExecResult tradeRouteRes;

  const bool unitDestroyed =
      (bombarded && bombardResult.defenderLoss == CombatLossType::SunkPrivateer) ||
      rumor.type == RumorOutcomeType::UnitVanished ||
      rumor.type == RumorOutcomeType::SacredBurialAmbush;
  auto *u = unitDestroyed ? nullptr : gameState().getUnit(finishedUnitIndex);
  if (u) {
    if (bombarded) {
      if (bombardResult.defenderLoss != CombatLossType::DamagedShip) {
        u->order = UnitActionSystem::kOrderNone;
        u->setGotoTarget(0, 0);
        u->setGoToEurope(false);
      }
    }

    if (!bombarded && !pendingWoodcut.has_value()) {
      const bool isNaval = getGameData()
          ? MovementSystem::isNavalUnit(*getGameData(), u->type)
          : (u->type >= 13 && u->type <= 18);
      int checkX = u->x;
      int checkY = u->y;
      if (villageIdx >= 0 &&
          villageIdx < static_cast<int>(gameState().getTribes().size())) {
        const auto &village = gameState().getTribes()[villageIdx];
        checkX = village.x;
        checkY = village.y;
      }
      auto contactRes = TurnSystem::checkMapExploreMilestonesWithContacts(
          gameState(), checkX, checkY, isNaval, static_cast<int>(u->owner));
      pendingWoodcut = contactRes.woodcut;
      for (int tId : contactRes.newlyMetTribes) {
        if (std::find(pendingNativeContacts.begin(),
                      pendingNativeContacts.end(),
                      tId) == pendingNativeContacts.end()) {
          pendingNativeContacts.push_back(tId);
        }
      }
    }

    if (landfall) {
      u->order = UnitActionSystem::kOrderNone;
      u->setGotoTarget(0, 0);
      u->setGoToEurope(false);
    }

    const bool interrupted = sailHome || autoSailEurope || landfall || bombarded ||
                             villageIdx >= 0 ||
                             !pendingNativeContacts.empty() ||
                             rumor.type != RumorOutcomeType::None ||
                             treasureUnit >= 0 || wasBlocked;

    if (isTradeRoute) {
      if (getGameData()) {
        tradeRouteRes = TradeRouteSystem::completeUnitTradeRouteArrival(
            gameState(), *getGameData(), finishedUnitIndex,
            wasBlocked || bombarded);
      }
    } else if (!sailHome && !autoSailEurope && !landfall && !bombarded) {
      if (isGoTo) {
        if (interrupted) {
          u->order = UnitActionSystem::kOrderNone;
          u->setGotoTarget(0, 0);
          u->setGoToEurope(false);
          if (!_processingAutoMoves && villageIdx < 0 &&
              rumor.type == RumorOutcomeType::None && treasureUnit < 0 &&
              !MovementSystem::hasMovesRemaining(*getGameData(), *u,
                                                 gameState())) {
            shouldFocusNext = true;
          }
        } else if (u->x == gotoTargetX && u->y == gotoTargetY) {
          // Reached destination within turn!
          u->order = UnitActionSystem::kOrderNone;
          u->setGotoTarget(0, 0);
          u->setGoToEurope(false);
          if (!_processingAutoMoves &&
              !MovementSystem::hasMovesRemaining(*getGameData(), *u,
                                                 gameState())) {
            shouldFocusNext = true;
          }
        } else {
          // Did not reach destination within turn: spend all remaining move
          // points
          if (u->order == UnitActionSystem::kOrderGoTo) {
            const int maxSub =
                MovementSystem::getMaxSubPoints(*getGameData(), *u, gameState());
            u->moves = static_cast<uint8_t>(maxSub);
          }
          if (!_processingAutoMoves) {
            shouldFocusNext = true;
          }
        }
      } else {
        // Single-step keyboard move
        if (!_processingAutoMoves &&
            !MovementSystem::hasMovesRemaining(*getGameData(), *u,
                                               gameState())) {
          shouldFocusNext = true;
        }
      }
    } else if (isGoTo && interrupted) {
      u->order = UnitActionSystem::kOrderNone;
      u->setGotoTarget(0, 0);
      u->setGoToEurope(false);
    }
  } else {
    // Unit vanished or was disbanded
    if (!sailHome && !landfall && !bombarded && !_processingAutoMoves) {
      shouldFocusNext = true;
    }
  }

  auto runPostMoveEncounters = [this, tradeRouteRes, finishedUnitIndex,
                                shouldFocusNext, isTradeRoute]() -> bool {
    if (tradeRouteRes.routeLoopTriggered ||
        tradeRouteRes.revolutionBlockedEurope) {
      presentTradeRouteAlert(
          tradeRouteRes,
          _processingAutoMoves
              ? std::function<void()>()
              : std::function<void()>([this]() { focusNextMovableUnit(); }),
          false);
      return true;
    }
    if (_aiTurnManager && finishedUnitIndex >= 0 && getGameData()) {
      const auto enc = _aiTurnManager->handleEuropeanLandEncounter(
          gameState(), *getGameData(), finishedUnitIndex);
      if (!enc.prompts.empty()) {
        auto presentNext = std::make_shared<std::function<void(size_t)>>();
        std::weak_ptr<std::function<void(size_t)>> weakNext = presentNext;
        std::function<void()> onEncountersDone;
        if (_processingAutoMoves) {
          onEncountersDone = [this]() { processNextAutoMoveUnit(); };
        } else if (!_aiPlayback.active && (shouldFocusNext || isTradeRoute)) {
          onEncountersDone = [this]() { focusNextMovableUnit(); };
        }
        *presentNext = [this, prompts = enc.prompts, weakNext,
                        onEncountersDone](size_t idx) {
          if (idx >= prompts.size()) {
            if (onEncountersDone) {
              onEncountersDone();
            }
            return;
          }
          const size_t next = idx + 1;
          auto lockedNext = weakNext.lock();
          presentAIDiplomacyPrompt(
              prompts[idx],
              (next < prompts.size() && lockedNext)
                  ? std::function<void()>(
                        [lockedNext, next]() { (*lockedNext)(next); })
                  : onEncountersDone);
        };
        (*presentNext)(0);
        return true;
      }
    }
    return false;
  };

  bool openedOtherModal = false;
  bool handledVillageWithWoodcut = false;
  if (bombarded) {
    openedOtherModal = true;
    presentCombatResultDialog(bombardResult);
  } else if (autoSailEurope && u && getGameData()) {
    u->setGoToEurope(false);
    u->order = UnitActionSystem::kOrderNone;
    u->setGotoTarget(0, 0);
    if (gameState().isRevolution()) {
      if (getDialogManager()) {
        if (auto dlg = getDialogManager()->createDialog("EUROPENOTLEAVE")) {
          openedOtherModal = true;
          _activeDialogOnDismiss = [this]() {
            if (_processingAutoMoves) {
              processNextAutoMoveUnit();
            } else if (!_aiPlayback.active) {
              focusNextMovableUnit();
            }
          };
          setActiveDialog(std::move(dlg));
          _mapViewport.markMapDirty();
        }
      }
    } else {
      MovementSystem::sendShipToEurope(gameState(), *getGameData(),
                                       finishedUnitIndex);
      _mapViewport.markMapDirty();
      shouldFocusNext = true;
    }
  } else if (sailHome && sailHomeUnit >= 0) {
    openedOtherModal = true;
    promptSailHomeDialog(sailHomeUnit);
  } else if (landfall && landfallUnit >= 0) {
    openedOtherModal = true;
    promptLandfallDialog(landfallUnit, landfallTargetX, landfallTargetY);
  } else if (!pendingNativeContacts.empty()) {
    auto afterContacts = [this, villageIdx, villageUnit, villagePreEntryMoves,
                          treasureUnit, treasureColony, rumor, shouldFocusNext,
                          isTradeRoute, runPostMoveEncounters]() {
      if (villageIdx >= 0 && villageUnit >= 0) {
        _pendingVillagePreEntryMoves = villagePreEntryMoves;
        promptIndianVillageDialog(villageUnit, villageIdx);
      } else if (treasureUnit >= 0 && treasureColony >= 0) {
        promptKingGalleonTreasureDialog(treasureUnit, treasureColony);
      } else if (rumor.type != RumorOutcomeType::None) {
        presentRumorDialog(rumor);
      } else if (gameState().hasPendingNewWorldDiscovery()) {
        triggerNewWorldDiscovery();
      } else if (runPostMoveEncounters()) {
        return;
      } else if (_processingAutoMoves) {
        processNextAutoMoveUnit();
      } else if (!_aiPlayback.active && (shouldFocusNext || isTradeRoute)) {
        focusNextMovableUnit();
      }
    };
    if (pendingWoodcut.has_value()) {
      handledVillageWithWoodcut = true;
      const WoodcutEvent wc = *pendingWoodcut;
      pendingWoodcut.reset();
      _preserveActiveFocusOnResume = true;
      pushScreen(std::make_unique<WoodcutScreen>(
          wc, "", "",
          [this, contacts = std::move(pendingNativeContacts),
           afterContacts]() mutable {
            presentNativeFirstContactQueue(std::move(contacts), afterContacts);
          }));
    } else {
      openedOtherModal = true;
      presentNativeFirstContactQueue(std::move(pendingNativeContacts),
                                     afterContacts);
    }
  } else if (villageIdx >= 0 && villageUnit >= 0) {
    if (pendingWoodcut.has_value()) {
      handledVillageWithWoodcut = true;
      const WoodcutEvent wc = *pendingWoodcut;
      pendingWoodcut.reset();
      _preserveActiveFocusOnResume = true;
      pushScreen(std::make_unique<WoodcutScreen>(
          wc, "", "",
          [this, villageUnit, villageIdx, villagePreEntryMoves]() {
            _pendingVillagePreEntryMoves = villagePreEntryMoves;
            promptIndianVillageDialog(villageUnit, villageIdx);
          }));
    } else {
      openedOtherModal = true;
      _pendingVillagePreEntryMoves = villagePreEntryMoves;
      promptIndianVillageDialog(villageUnit, villageIdx);
    }
  } else if (treasureUnit >= 0 && treasureColony >= 0) {
    openedOtherModal = true;
    promptKingGalleonTreasureDialog(treasureUnit, treasureColony);
  } else if (rumor.type != RumorOutcomeType::None) {
    openedOtherModal = true;
    presentRumorDialog(rumor);
  } else if (gameState().hasPendingNewWorldDiscovery()) {
    openedOtherModal = true;
    triggerNewWorldDiscovery();
  } else if (runPostMoveEncounters()) {
    openedOtherModal = true;
  }

  bool openedModal = openedOtherModal || handledVillageWithWoodcut;
  if (pendingWoodcut.has_value()) {
    openedModal = true;
    const bool advanceFocusOnDismiss =
        _processingAutoMoves ||
        ((shouldFocusNext || isTradeRoute) && !_aiPlayback.active);
    if (!openedOtherModal && advanceFocusOnDismiss) {
      pushScreen(std::make_unique<WoodcutScreen>(
          *pendingWoodcut, "", "", [this]() {
            if (_processingAutoMoves) {
              processNextAutoMoveUnit();
            } else if (!_aiPlayback.active) {
              focusNextMovableUnit();
            }
          }));
    } else {
      pushScreen(std::make_unique<WoodcutScreen>(*pendingWoodcut));
    }
  }

  if (_processingAutoMoves) {
    if (!openedModal) {
      processNextAutoMoveUnit();
    }
  } else if (!openedModal && !_aiPlayback.active &&
             (shouldFocusNext || isTradeRoute)) {
    focusNextMovableUnit();
  }
}

void GameScreen::focusAdviserUnitOrEurope(int unitIdx) {
  if (unitIdx < 0 ||
      unitIdx >= static_cast<int>(gameState().getUnits().size())) {
    return;
  }
  const auto &u = gameState().getUnits()[unitIdx];
  if (u.type == 0xFF) {
    return;
  }
  if (u.isInEuropeOrTransit()) {
    pushScreen(std::make_unique<EuropeScreen>(&gameState()));
    return;
  }
  _mapViewport.centerOnTile(u.x, u.y);
  gameState().setActiveUnitIndex(unitIdx);
  _preserveActiveFocusOnResume = true;
  syncEndOfTurnState();
}

void GameScreen::setAwaitingEndOfTurn(bool awaiting) {
  if (awaiting && !_awaitingEndOfTurn) {
    _mapViewport.resetSelectionBlink();
  }
  _awaitingEndOfTurn = awaiting;
  _sidePanel.setAwaitingEndOfTurn(awaiting);
}

void GameScreen::syncEndOfTurnState() {
  const int active = gameState().getActiveUnitIndex();
  const auto *u = (active >= 0) ? gameState().getUnit(active) : nullptr;
  if (u && u->type != 0xFF && !u->isInEuropeOrTransit()) {
    setAwaitingEndOfTurn(false);
    if (UnitActionSystem::isUnitMovable(gameState(), active)) {
      _canAutoEndTurn = true;
    }
  } else if (!TurnSystem::hasMovableUnits(gameState(), getGameData().get())) {
    setAwaitingEndOfTurn(true);
  } else {
    setAwaitingEndOfTurn(false);
  }
}

void GameScreen::presentTradeRouteAlert(
    const TradeRouteExecResult &res, std::function<void()> onDone,
    bool usePendingDialog) {
  if (!getDialogManager()) {
    if (onDone) {
      onDone();
    }
    return;
  }

  std::unique_ptr<Dialog> dlg;
  if (res.routeLoopTriggered) {
    dlg = getDialogManager()->createDialog("ROUTELOOP");
    if (dlg) {
      dlg->setPlaceholder("%STRING0", res.routeName);
    }
  } else if (res.revolutionBlockedEurope) {
    dlg = getDialogManager()->createDialog("EUROPENOTLEAVE");
  }

  if (!dlg) {
    if (onDone) {
      onDone();
    }
    return;
  }

  dlg->setOptionActivatedCallback([this, onDone](Dialog &, int) {
    _activeDialogOnDismiss = nullptr;
    closeActiveDialog();
    if (onDone) {
      onDone();
    }
  });
  _activeDialogOnDismiss = onDone;
  if (usePendingDialog && _activeDialog) {
    _pendingDialog = std::move(dlg);
  } else {
    setActiveDialog(std::move(dlg));
  }
  _mapViewport.markMapDirty();
}

bool GameScreen::startTradeRouteUnitMove(int unitIndex, bool forceUpdateTarget,
                                         bool usePendingDialog) {
  if (!getGameData()) {
    return false;
  }

  TradeRouteMovePlan plan = TradeRouteSystem::prepareUnitTradeRouteMove(
      gameState(), *getGameData(), unitIndex, forceUpdateTarget);
  if (plan.execResult.routeLoopTriggered ||
      plan.execResult.revolutionBlockedEurope) {
    presentTradeRouteAlert(
        plan.execResult,
        _processingAutoMoves
            ? std::function<void()>()
            : std::function<void()>([this]() { focusNextMovableUnit(); }),
        usePendingDialog);
    return true;
  }

  auto *u = gameState().getUnit(unitIndex);
  if (!u || u->type == 0xFF) {
    return false;
  }

  if (!plan.path.empty() && !u->isInEuropeOrTransit() &&
      MovementSystem::hasMovesRemaining(*getGameData(), *u, gameState())) {
    const auto firstStep = plan.path.front();
    const CombatIntent intent = CombatSystem::checkCombatIntent(
        gameState(), *getGameData(), unitIndex, firstStep.x, firstStep.y);
    if (intent.status != CombatIntentStatus::None) {
      u->order = UnitActionSystem::kOrderNone;
      return false;
    }

    std::vector<SDL_Point> remainingSteps(plan.path.begin() + 1, plan.path.end());
    gameState().setActiveUnitIndex(unitIndex);
    gameState().setActiveUnitMapPosition(u->x, u->y);
    _mapViewport.setSelectedTile(u->x, u->y);
    _mapViewport.centerOnSelectedTile();
    setAwaitingEndOfTurn(false);
    _mapViewport.markMapDirty();

    startUnitMoveAnimation(unitIndex, u->x, u->y, firstStep.x, firstStep.y,
                           remainingSteps, false, plan.targetX, plan.targetY,
                           false, -1, -1, true, plan.sailingToEurope);
    return true;
  }

  if (u->order == UnitActionSystem::kOrderTradeRoute &&
      !u->isInEuropeOrTransit()) {
    u->moves = static_cast<uint8_t>(
        MovementSystem::getMaxSubPoints(*getGameData(), *u, gameState()));
  }
  return false;
}

void GameScreen::processNextAutoMoveUnit() {
  if (!_processingAutoMoves || !getGameData() || isUnitMoveAnimating() ||
      _activeDialog || _pendingDialog || _menu.isOpen()) {
    return;
  }

  const int humanNation = gameState().getHumanPlayerIndex();
  const size_t unitCount = gameState().getUnits().size();

  for (size_t i = 0; i < unitCount; ++i) {
    auto *u = gameState().getUnit(static_cast<int>(i));
    if (!u || u->type == 0xFF || UnitActionSystem::isREFUnit(gameState(), *u)) {
      continue;
    }
    if (humanNation >= 0 && u->owner != static_cast<uint8_t>(humanNation)) {
      continue;
    }

    if (u->order == UnitActionSystem::kOrderGoTo) {
      if (u->isInEuropeOrTransit() ||
          !MovementSystem::hasMovesRemaining(*getGameData(), *u, gameState())) {
        continue;
      }

      const int targetX = u->getGotoX();
      const int targetY = u->getGotoY();
      const bool unitGoToEurope = u->isGoToEurope();
      if (unitGoToEurope && MovementSystem::isSeaLane(gameState(), u->x, u->y)) {
        u->setGoToEurope(false);
        u->order = UnitActionSystem::kOrderNone;
        u->setGotoTarget(0, 0);
        if (!gameState().isRevolution()) {
          MovementSystem::sendShipToEurope(gameState(), *getGameData(),
                                           static_cast<int>(i));
          _mapViewport.markMapDirty();
        }
        continue;
      }
      if (u->x == targetX && u->y == targetY) {
        u->order = UnitActionSystem::kOrderNone;
        u->setGotoTarget(0, 0);
        u->setGoToEurope(false);
        continue;
      }

      auto path = MovementSystem::findPath(gameState(), *getGameData(), *u,
                                           targetX, targetY);
      if (path.empty()) {
        u->order = UnitActionSystem::kOrderNone;
        u->setGotoTarget(0, 0);
        u->setGoToEurope(false);
        continue;
      }

      const auto firstStep = path.front();
      const CombatIntent intent = CombatSystem::checkCombatIntent(
          gameState(), *getGameData(), static_cast<int>(i), firstStep.x,
          firstStep.y);
      if (intent.status != CombatIntentStatus::None) {
        u->order = UnitActionSystem::kOrderNone;
        u->setGotoTarget(0, 0);
        u->setGoToEurope(false);
        continue;
      }

      std::vector<SDL_Point> remainingSteps(path.begin() + 1, path.end());
      gameState().setActiveUnitIndex(static_cast<int>(i));
      gameState().setActiveUnitMapPosition(u->x, u->y);
      _mapViewport.setSelectedTile(u->x, u->y);
      _mapViewport.centerOnSelectedTile();
      setAwaitingEndOfTurn(false);
      _mapViewport.markMapDirty();

      startUnitMoveAnimation(static_cast<int>(i), u->x, u->y, firstStep.x,
                             firstStep.y, remainingSteps, true, targetX,
                             targetY, false, -1, -1, false, false,
                             unitGoToEurope);
      return;
    }

    if (u->order == UnitActionSystem::kOrderTradeRoute) {
      const bool readyInPort =
          (u->getEuropeTransitState() == Colonize::EuropeTransitState::InPort &&
           !u->isDamaged());
      const bool readyOnMap =
          (!u->isInEuropeOrTransit() &&
           MovementSystem::hasMovesRemaining(*getGameData(), *u, gameState()));
      if (!readyInPort && !readyOnMap) {
        continue;
      }

      if (startTradeRouteUnitMove(static_cast<int>(i), false, false)) {
        return;
      }
    }
  }

  _processingAutoMoves = false;
  const int curActive = gameState().getActiveUnitIndex();
  if (curActive >= 0 &&
      UnitActionSystem::isUnitMovable(gameState(), curActive)) {
    _canAutoEndTurn = true;
    setAwaitingEndOfTurn(false);
    if (const auto *au = gameState().getUnit(curActive)) {
      _mapViewport.setSelectedTile(au->x, au->y);
      _mapViewport.centerOnSelectedTile();
    }
    _mapViewport.markMapDirty();
  } else {
    focusNextMovableUnit();
  }
  updateMenuItemState();
}

void GameScreen::focusNextMovableUnit() {
  if (_processingAutoMoves) {
    processNextAutoMoveUnit();
    return;
  }
  const int nextUnit = UnitActionSystem::focusNextMovableUnit(gameState());
  if (nextUnit >= 0) {
    _canAutoEndTurn = true;
    setAwaitingEndOfTurn(false);
    const auto *u = gameState().getUnit(nextUnit);
    if (u) {
      _mapViewport.setSelectedTile(u->x, u->y);
      _mapViewport.centerOnSelectedTile();
      if (!_activeDialog) {
        checkContextualTutorials(nextUnit);
      }
    }
  } else {
    if (_canAutoEndTurn && !gameState().isEndOfTurnEnabled()) {
      _canAutoEndTurn = false;
      setAwaitingEndOfTurn(false);
      endTurn();
      return;
    }
    setAwaitingEndOfTurn(true);
  }
  _mapViewport.markMapDirty();
}

void GameScreen::cancelAITurnPhase() {
  _aiPlayback.active = false;
  _aiPlayback.advancing = false;
  _aiPlayback.skipAnimations = false;
  _aiPlayback.animatingMove = false;
  _aiPlayback.movesConsumed = 0;
  _aiPlayback.pendingFactions.clear();
  _aiPlayback.pendingMoves.clear();
  _aiPlayback.pendingPrompts.clear();
  _aiPlayback.playbackUnits.clear();
  _aiPlayback.hiddenPlaybackIdx = -1;
  _sidePanel.clearForeignTurnOwner();
  _sidePanel.setCanSkipForeignTurn(false);
  _mapViewport.setUnitRenderOverride(nullptr);
  _mapViewport.clearAnimatingUnit();
}

void GameScreen::skipAITurnAnimations() {
  if (!_aiPlayback.active) {
    return;
  }
  _aiPlayback.skipAnimations = true;
  if (_aiPlayback.animatingMove) {
    if (!_aiPlayback.currentMove.isCombat) {
      applyAIPlaybackMoveUpdate(_aiPlayback.hiddenPlaybackIdx,
                                _aiPlayback.currentMove);
    }
    _aiPlayback.animatingMove = false;
    _aiPlayback.hiddenPlaybackIdx = -1;
    _mapViewport.clearAnimatingUnit();
    _mapViewport.markMapDirty();
  }
  advanceAITurnPhase();
}

void GameScreen::startAITurnPhase() {
  cancelAITurnPhase();
  if (!_aiTurnManager || !getGameData()) {
    _processingTurnAlerts = true;
    processNextTurnAlert();
    return;
  }
  _sidePanel.setCanSkipForeignTurn(true);

  for (int t = 0; t < Colonize::NUM_INDIAN_NATIONS; ++t) {
    _aiPlayback.pendingFactions.push_back(
        {AIPlaybackState::AIFactionKind::NativeTribe, t});
  }
  for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
    _aiPlayback.pendingFactions.push_back(
        {AIPlaybackState::AIFactionKind::EuropeanNation, n});
  }
  if (gameState().isRevolution()) {
    _aiPlayback.pendingFactions.push_back(
        {AIPlaybackState::AIFactionKind::REF, 0});
  }
  _aiPlayback.pendingFactions.push_back(
      {AIPlaybackState::AIFactionKind::MacroEvents, 0});

  gameState().setActiveUnitIndex(-1);
  setAwaitingEndOfTurn(false);
  _aiPlayback.active = true;
  advanceAITurnPhase();
}

void GameScreen::advanceAITurnPhase() {
  if (!_aiPlayback.active || _aiPlayback.advancing ||
      _aiPlayback.animatingMove || _activeDialog || _pendingDialog ||
      !getGameData() || !_aiTurnManager) {
    return;
  }

  struct AdvanceGuard {
    bool &flag;
    ~AdvanceGuard() { flag = false; }
  } guard{_aiPlayback.advancing};
  _aiPlayback.advancing = true;

  auto findPlaybackUnitIndex = [this](const AI::AIMoveEvent &ev) -> int {
    auto &units = _aiPlayback.playbackUnits;
    for (int i = 0; i < static_cast<int>(units.size()); ++i) {
      const auto &u = units[i];
      if (u.type != 0xFF && !u.isInEuropeOrTransit() && u.owner == ev.owner &&
          u.type == ev.unitSnapshot.type && u.x == ev.fromX && u.y == ev.fromY) {
        return i;
      }
    }
    if (ev.unitIndex >= 0 && ev.unitIndex < static_cast<int>(units.size())) {
      auto &u = units[ev.unitIndex];
      if (u.type != 0xFF && !u.isInEuropeOrTransit() && u.owner == ev.owner &&
          u.x == ev.fromX && u.y == ev.fromY) {
        u.type = ev.unitSnapshot.type;
        return ev.unitIndex;
      }
    }
    for (int i = 0; i < static_cast<int>(units.size()); ++i) {
      auto &u = units[i];
      if (u.type != 0xFF && !u.isInEuropeOrTransit() && u.owner == ev.owner &&
          u.x == ev.fromX && u.y == ev.fromY) {
        u.type = ev.unitSnapshot.type;
        return i;
      }
    }
    if (ev.unitIndex >= 0 && ev.unitIndex < static_cast<int>(units.size())) {
      const auto &u = units[ev.unitIndex];
      if (u.type != 0xFF && u.owner == ev.owner &&
          u.type == ev.unitSnapshot.type) {
        return ev.unitIndex;
      }
    }
    return -1;
  };

  auto dispatchPrompt = [this](const AI::AIDiplomacyPrompt &prompt) -> bool {
    if (prompt.colonyIndex >= 0) {
      if (const auto *col = gameState().getColony(prompt.colonyIndex)) {
        _mapViewport.setSelectedTile(col->x, col->y);
        _mapViewport.centerOnSelectedTile();
      }
    } else if (prompt.unitIndex >= 0) {
      if (const auto *u = gameState().getUnit(prompt.unitIndex)) {
        if (!u->isInEuropeOrTransit()) {
          _mapViewport.setSelectedTile(u->x, u->y);
          _mapViewport.centerOnSelectedTile();
        }
      }
    } else if (prompt.villageIndex >= 0 &&
               prompt.villageIndex <
                   static_cast<int>(gameState().getTribes().size())) {
      const auto &tr = gameState().getTribes()[prompt.villageIndex];
      _mapViewport.setSelectedTile(tr.x, tr.y);
      _mapViewport.centerOnSelectedTile();
    }

    auto resumeAI = [this]() {
      if (!_aiPlayback.advancing) {
        advanceAITurnPhase();
      }
    };

    if (prompt.kind == AI::AIDiplomacyPromptKind::NativeFirstContact &&
        !_queuedWoodcuts.empty()) {
      const auto expectedWoodcut =
          (prompt.tribeId == 0)
              ? std::optional<WoodcutEvent>(WoodcutEvent::TheIncaNation)
          : (prompt.tribeId == 1)
              ? std::optional<WoodcutEvent>(WoodcutEvent::TheAztecEmpire)
          : (prompt.tribeId >= 2 && prompt.tribeId < Colonize::NUM_INDIAN_NATIONS)
              ? std::optional<WoodcutEvent>(WoodcutEvent::MeetingTheNatives)
              : std::nullopt;
      if (expectedWoodcut.has_value()) {
        for (auto it = _queuedWoodcuts.begin(); it != _queuedWoodcuts.end(); ++it) {
          if (*it == *expectedWoodcut) {
            const WoodcutEvent wc = *it;
            _queuedWoodcuts.erase(it);
            if (getScreenManager()) {
              _preserveActiveFocusOnResume = true;
              pushScreen(std::make_unique<WoodcutScreen>(
                  wc, "", "", [this, prompt, resumeAI]() {
                    presentAIDiplomacyPrompt(prompt, resumeAI);
                  }));
              return true;
            }
            break;
          }
        }
      }
    }

    presentAIDiplomacyPrompt(prompt, resumeAI);
    return (_activeDialog != nullptr || _pendingDialog != nullptr);
  };

  while (_aiPlayback.active) {
    auto readyPromptIt = std::find_if(
        _aiPlayback.pendingPrompts.begin(), _aiPlayback.pendingPrompts.end(),
        [&](const AI::AIDiplomacyPrompt &p) {
          return p.afterMoveIndex >= 0 &&
                 p.afterMoveIndex <= _aiPlayback.movesConsumed;
        });
    if (readyPromptIt != _aiPlayback.pendingPrompts.end()) {
      if (_aiPlayback.pendingMoves.empty()) {
        _mapViewport.setUnitRenderOverride(nullptr);
      }
      _mapViewport.clearAnimatingUnit();
      AI::AIDiplomacyPrompt prompt = std::move(*readyPromptIt);
      _aiPlayback.pendingPrompts.erase(readyPromptIt);
      if (dispatchPrompt(prompt)) {
        return;
      }
      continue;
    }

    if (!_aiPlayback.pendingMoves.empty()) {
      AI::AIMoveEvent ev = std::move(_aiPlayback.pendingMoves.front());
      _aiPlayback.pendingMoves.pop_front();
      ++_aiPlayback.movesConsumed;

      const int matchIdx = findPlaybackUnitIndex(ev);
      auto applyPlaybackPositionUpdate = [this](int idx, const AI::AIMoveEvent &moveEv) {
        applyAIPlaybackMoveUpdate(idx, moveEv);
      };

      if (_aiPlayback.skipAnimations || !ev.visibleToHuman) {
        if (!ev.isCombat) {
          applyPlaybackPositionUpdate(matchIdx, ev);
        }
        continue;
      }

      _mapViewport.setUnitRenderOverride(&_aiPlayback.playbackUnits);
      _mapViewport.ensureMoveVisibleInViewport(ev.fromX, ev.fromY, ev.toX,
                                               ev.toY);
      _aiPlayback.animatingMove = true;
      _aiPlayback.currentMove = ev;
      _aiPlayback.hiddenPlaybackIdx = matchIdx;
      _aiPlayback.elapsed = 0.0f;
      float unusedPause = 0.0f;
      getEffectiveMoveDurations(_aiPlayback.duration, unusedPause);

      _mapViewport.setAnimatingUnitSnapshot(ev.unitSnapshot,
                                            static_cast<float>(ev.fromX),
                                            static_cast<float>(ev.fromY),
                                            matchIdx);
      _mapViewport.markMapDirty();
      return;
    }

    _mapViewport.setUnitRenderOverride(nullptr);
    _mapViewport.clearAnimatingUnit();

    if (!_aiPlayback.pendingPrompts.empty()) {
      AI::AIDiplomacyPrompt prompt =
          std::move(_aiPlayback.pendingPrompts.front());
      _aiPlayback.pendingPrompts.pop_front();
      if (dispatchPrompt(prompt)) {
        return;
      }
      continue;
    }

    if (_aiPlayback.pendingFactions.empty()) {
      _aiPlayback.active = false;
      _aiPlayback.skipAnimations = false;
      _aiPlayback.playbackUnits.clear();
      _sidePanel.clearForeignTurnOwner();
      _sidePanel.setCanSkipForeignTurn(false);
      _mapViewport.setUnitRenderOverride(nullptr);
      _mapViewport.clearAnimatingUnit();
      gameState().markDosStatsDirty(true);
      gameState().refreshDosSummaryTables(getGameData().get());
      _processingTurnAlerts = true;
      processNextTurnAlert();
      return;
    }

    const auto step = _aiPlayback.pendingFactions.front();
    _aiPlayback.pendingFactions.pop_front();

    _aiPlayback.movesConsumed = 0;
    _aiPlayback.playbackUnits = gameState().getUnits();
    const bool cheatReveal = _mapViewport.isShowingHiddenTerrain();
    AI::AITurnReport rep;
    switch (step.kind) {
    case AIPlaybackState::AIFactionKind::NativeTribe:
      _sidePanel.setForeignTurnOwner(4 + step.id);
      rep = _aiTurnManager->executeNativeTribeTurn(
          gameState(), *getGameData(), step.id, nullptr, cheatReveal);
      break;
    case AIPlaybackState::AIFactionKind::EuropeanNation:
      _sidePanel.setForeignTurnOwner(step.id);
      rep = _aiTurnManager->executeEuropeanNationTurn(
          gameState(), *getGameData(), step.id, nullptr, cheatReveal);
      break;
    case AIPlaybackState::AIFactionKind::REF:
      _sidePanel.setForeignTurnOwner(gameState().getHumanPlayerIndex());
      rep = _aiTurnManager->executeREFTurn(gameState(), *getGameData(), nullptr,
                                           cheatReveal);
      break;
    case AIPlaybackState::AIFactionKind::MacroEvents:
      _sidePanel.clearForeignTurnOwner();
      rep = _aiTurnManager->executeMacroEvents(gameState(), *getGameData(),
                                               nullptr, cheatReveal);
      break;
    }

    const bool anyVisibleMove =
        !_aiPlayback.skipAnimations &&
        std::any_of(rep.visibleMoves.begin(), rep.visibleMoves.end(),
                    [](const AI::AIMoveEvent &ev) { return ev.visibleToHuman; });
    if (anyVisibleMove) {
      for (const auto &ev : rep.visibleMoves) {
        _aiPlayback.pendingMoves.push_back(ev);
      }
    }
    for (const auto &p : rep.prompts) {
      _aiPlayback.pendingPrompts.push_back(p);
    }
    for (const auto wc : rep.woodcutEvents) {
      _queuedWoodcuts.push_back(wc);
    }
  }
}

void GameScreen::updateAIMoveAnimation(float deltaTime) {
  if (!_aiPlayback.active || !_aiPlayback.animatingMove) {
    return;
  }

  _aiPlayback.elapsed += std::min(deltaTime, 0.05f);
  if (_aiPlayback.elapsed < _aiPlayback.duration &&
      _aiPlayback.duration > 0.0f) {
    const float alpha =
        std::clamp(_aiPlayback.elapsed / _aiPlayback.duration, 0.0f, 1.0f);
    const float curX =
        static_cast<float>(_aiPlayback.currentMove.fromX) +
        alpha * static_cast<float>(_aiPlayback.currentMove.toX -
                                   _aiPlayback.currentMove.fromX);
    const float curY =
        static_cast<float>(_aiPlayback.currentMove.fromY) +
        alpha * static_cast<float>(_aiPlayback.currentMove.toY -
                                   _aiPlayback.currentMove.fromY);
    _mapViewport.setAnimatingUnitSnapshot(_aiPlayback.currentMove.unitSnapshot,
                                          curX, curY,
                                          _aiPlayback.hiddenPlaybackIdx);
    return;
  }

  if (!_aiPlayback.currentMove.isCombat) {
    applyAIPlaybackMoveUpdate(_aiPlayback.hiddenPlaybackIdx, _aiPlayback.currentMove);
  }

  _aiPlayback.animatingMove = false;
  _aiPlayback.hiddenPlaybackIdx = -1;
  _mapViewport.clearAnimatingUnit();
  _mapViewport.markMapDirty();
  advanceAITurnPhase();
}

void GameScreen::applyAIPlaybackMoveUpdate(int idx, const AI::AIMoveEvent &moveEv) {
  auto &pbUnits = _aiPlayback.playbackUnits;
  const int count = static_cast<int>(pbUnits.size());
  const auto *gd = getGameData().get();
  if (idx >= 0 && idx < count) {
    auto &mover = pbUnits[idx];
    const bool moverIsNaval = gd
        ? MovementSystem::isNavalUnit(*gd, mover.type)
        : (mover.type >= static_cast<uint8_t>(Colonize::UnitType::Caravel) &&
           mover.type <= static_cast<uint8_t>(Colonize::UnitType::ManOWar));
    const uint16_t oldX = mover.x;
    const uint16_t oldY = mover.y;
    const bool moverIsRef = UnitActionSystem::isREFUnit(gameState(), mover);
    const bool inColonyBeforeMove = (gameState().getColonyAt(oldX, oldY) != nullptr);
    mover.setMapPosition(static_cast<uint16_t>(moveEv.toX),
                         static_cast<uint16_t>(moveEv.toY));
    if (moverIsNaval) {
      std::vector<uint8_t> visited(count, 0);
      std::vector<int> stack{idx};
      visited[idx] = 1;
      while (!stack.empty()) {
        const int cur = stack.back();
        stack.pop_back();
        const int16_t neighbors[2] = {
            pbUnits[cur].transportChain.prevUnitIdx,
            pbUnits[cur].transportChain.nextUnitIdx};
        for (int16_t n : neighbors) {
          if (n < 0 || n >= count || visited[n]) continue;
          visited[n] = 1;
          auto &nu = pbUnits[n];
          if (nu.type == 0xFF || nu.isInEuropeOrTransit() ||
              nu.owner != mover.owner ||
              nu.x != oldX || nu.y != oldY ||
              UnitActionSystem::isREFUnit(gameState(), nu) != moverIsRef ||
              nu.order == UnitActionSystem::kOrderFortify ||
              nu.order == UnitActionSystem::kOrderFortified) {
            continue;
          }
          if (inColonyBeforeMove && nu.order != UnitActionSystem::kOrderSentry) {
            continue;
          }
          const bool nNaval = gd
              ? MovementSystem::isNavalUnit(*gd, nu.type)
              : (nu.type >= static_cast<uint8_t>(Colonize::UnitType::Caravel) &&
                 nu.type <= static_cast<uint8_t>(Colonize::UnitType::ManOWar));
          if (nNaval) continue;
          nu.setMapPosition(static_cast<uint16_t>(moveEv.toX),
                            static_cast<uint16_t>(moveEv.toY));
          if (nu.type != static_cast<uint8_t>(Colonize::UnitType::WagonTrain)) {
            stack.push_back(n);
          }
        }
      }
      for (int j = 0; j < count; ++j) {
        if (visited[j]) continue;
        auto &pu = pbUnits[j];
        if (pu.type == 0xFF || pu.isInEuropeOrTransit() ||
            pu.owner != mover.owner ||
            UnitActionSystem::isREFUnit(gameState(), pu) != moverIsRef) {
          continue;
        }
        const bool pNaval = gd
            ? MovementSystem::isNavalUnit(*gd, pu.type)
            : (pu.type >= static_cast<uint8_t>(Colonize::UnitType::Caravel) &&
               pu.type <= static_cast<uint8_t>(Colonize::UnitType::ManOWar));
        if (!pNaval && pu.type != static_cast<uint8_t>(Colonize::UnitType::WagonTrain) &&
            pu.x == oldX && pu.y == oldY &&
            pu.transportChain.prevUnitIdx < 0 && pu.transportChain.nextUnitIdx < 0 &&
            pu.order == UnitActionSystem::kOrderSentry) {
          pu.setMapPosition(static_cast<uint16_t>(moveEv.toX),
                            static_cast<uint16_t>(moveEv.toY));
        }
      }
    } else if (!MovementSystem::isWaterTile(gameState(), moveEv.toX, moveEv.toY) &&
               (mover.transportChain.prevUnitIdx >= 0 ||
                mover.transportChain.nextUnitIdx >= 0)) {
      const int16_t prevI = mover.transportChain.prevUnitIdx;
      const int16_t nextI = mover.transportChain.nextUnitIdx;
      if (prevI >= 0 && prevI < count) {
        if (pbUnits[prevI].transportChain.nextUnitIdx == idx) {
          pbUnits[prevI].transportChain.nextUnitIdx = nextI;
        } else if (pbUnits[prevI].transportChain.prevUnitIdx == idx) {
          pbUnits[prevI].transportChain.prevUnitIdx = nextI;
        }
      }
      if (nextI >= 0 && nextI < count) {
        if (pbUnits[nextI].transportChain.prevUnitIdx == idx) {
          pbUnits[nextI].transportChain.prevUnitIdx = prevI;
        } else if (pbUnits[nextI].transportChain.nextUnitIdx == idx) {
          pbUnits[nextI].transportChain.nextUnitIdx = prevI;
        }
      }
      mover.transportChain.prevUnitIdx = -1;
      mover.transportChain.nextUnitIdx = -1;
    }
  } else if (moveEv.unitSnapshot.type != 0xFF) {
    auto copy = moveEv.unitSnapshot;
    copy.transportChain.prevUnitIdx = -1;
    copy.transportChain.nextUnitIdx = -1;
    copy.setMapPosition(static_cast<uint16_t>(moveEv.toX),
                        static_cast<uint16_t>(moveEv.toY));
    pbUnits.push_back(copy);
  }
}

void GameScreen::endTurn() {
  if (!isLocalTurn()) {
    return;
  }

  _canAutoEndTurn = false;
  _processingAutoMoves = false;
  _processingTurnAlerts = false;
  _currentTurnAlert.reset();
  _turnAlerts.clear();
  _queuedWoodcuts.clear();
  _activeDialogOnDismiss = nullptr;
  _pendingDialog.reset();
  closeActiveDialog();
  cancelAITurnPhase();
  setAwaitingEndOfTurn(false);
  cancelUnitMoveAnimation();

  if (!getGameData()) {
    gameState().advanceTurn();
    focusNextMovableUnit();
    _mapViewport.markMapDirty();
    updateMenuItemState();
    return;
  }

  if (!_aiTurnManager) {
    _aiTurnManager = std::make_unique<AI::AITurnManager>();
    _aiTurnManager->initializeDefaults(gameState(), *getGameData());
  }

  TurnExecutionResult result = TurnSystem::advanceTurn(
      gameState(), *getGameData(), nullptr,
      /*deferHumanAutoMoves=*/true, /*deferAITurn=*/true);

  if (gameState().isAutosaveEnabled()) {
    if (gameState().requiresNativeSaveFormat()) {
      const int ringSlots =
          getClientConfig() ? getClientConfig()->getVsvAutosaveSlots() : 5;
      const std::string autosaveName =
          buildVsvAutosaveFilename(gameState(), ringSlots);
      const std::string autosaveDir = getEffectiveVsvSavesPath();
      if (!autosaveDir.empty()) {
        const std::filesystem::path fullPath =
            std::filesystem::path(autosaveDir) / autosaveName;
        saveGameToFile(gameState(), fullPath.string(), getGameData().get(),
                       getLabelManager());
      }
    } else if (getAssetManager()) {
      const bool isDecadeSpring = (gameState().getYear() % 10 == 0) &&
                                  !gameState().isAutumn() &&
                                  (gameState().getTurn() > 2);
      // DOS 0x05638: COLONY08.SAV every decade in Spring (turn > 2), COLONY09.SAV every turn
      const char *autosaveName = isDecadeSpring ? "COLONY08.SAV" : "COLONY09.SAV";
      saveGameToFile(gameState(),
                     getAssetManager()->getFullPath(autosaveName),
                     getGameData().get(), getLabelManager());
    }
  }

  for (auto wc : result.woodcutEvents) {
    _queuedWoodcuts.push_back(wc);
  }
  for (const auto &alert : result.alerts) {
    _turnAlerts.push_back(alert);
  }
  enqueueStatusMessages(result.statusMessages);

  startAITurnPhase();
}

void GameScreen::presentAIDiplomacyPrompt(
    const AI::AIDiplomacyPrompt &prompt, std::function<void()> onDone) {
  auto invokeDone = [this, onDone]() {
    if (_currentTurnAlert && _currentTurnAlert->kind == TurnAlertKind::AIEvent) {
      _currentTurnAlert.reset();
    }
    if (onDone) {
      onDone();
    }
  };

  if (prompt.kind == AI::AIDiplomacyPromptKind::NativeFirstContact) {
    presentNativeFirstContactQueue({prompt.tribeId}, invokeDone);
    return;
  }

  if (!getDialogManager() || prompt.dialogName.empty()) {
    if (prompt.onResponse) {
      prompt.onResponse(0);
    }
    invokeDone();
    return;
  }

  auto dlg = getDialogManager()->createDialog(prompt.dialogName);
  if (!dlg) {
    if (prompt.onResponse) {
      prompt.onResponse(0);
    }
    invokeDone();
    return;
  }

  if (!prompt.advisorAsset.empty()) {
    dlg->setPortraitAsset(prompt.advisorAsset);
  }
  for (size_t i = 0; i < prompt.stringTokens.size(); ++i) {
    dlg->setPlaceholder("%STRING" + std::to_string(i), prompt.stringTokens[i]);
  }
  for (size_t i = 0; i < prompt.numberTokens.size(); ++i) {
    const std::string valStr = std::to_string(prompt.numberTokens[i]);
    dlg->setPlaceholder("%NUMBER" + std::to_string(i) + "$", valStr);
    dlg->setPlaceholder("%NUMBER" + std::to_string(i), valStr);
  }

  auto cb = prompt.onResponse;
  Dialog *promptDlgPtr = dlg.get();
  dlg->setOptionActivatedCallback(
      [this, cb, invokeDone, promptDlgPtr](Dialog &, int optIdx) {
        _activeDialogOnDismiss = nullptr;
        if (_activeDialog.get() == promptDlgPtr) {
          closeActiveDialog();
        }
        if (cb) {
          cb(optIdx);
        }
        _mapViewport.markMapDirty();
        if (!_activeDialog && !_pendingDialog) {
          invokeDone();
        }
      });

  const int dismissOpt =
      dlg->getOptions().empty() ? 0 : prompt.dismissOptionIndex;
  _activeDialogOnDismiss = [this, cb, invokeDone, dismissOpt]() {
    if (cb) {
      cb(dismissOpt);
    }
    if (!_activeDialog && !_pendingDialog) {
      invokeDone();
    }
  };
  setActiveDialog(std::move(dlg));
  _mapViewport.markMapDirty();
}

void GameScreen::processNextTurnAlert() {
  if (!_queuedWoodcuts.empty()) {
    WoodcutEvent event = _queuedWoodcuts.front();
    _queuedWoodcuts.erase(_queuedWoodcuts.begin());
    pushScreen(std::make_unique<WoodcutScreen>(
        event, "", "", [this]() { processNextTurnAlert(); }));
    return;
  }

  if (!_turnAlerts.empty()) {
    TurnAlert alert = _turnAlerts.front();
    _turnAlerts.erase(_turnAlerts.begin());
    _currentTurnAlert = alert;

    if (alert.kind == TurnAlertKind::RebelMajority ||
        alert.kind == TurnAlertKind::RebelUnanimous) {
      playSound(Colonize::SoundId::SonsOfLibertyCheering);
    } else if (alert.kind == TurnAlertKind::ColonyVanished) {
      playSound(Colonize::SoundId::ColonyDestroyed);
    } else if (alert.kind == TurnAlertKind::BuildingCompleted) {
      playSound(Colonize::SoundId::ColonyFounded);
    }

    if (alert.tileX >= 0 && alert.tileY >= 0) {
      _mapViewport.setSelectedTile(alert.tileX, alert.tileY);
      _mapViewport.centerOnSelectedTile();
    }

    std::unique_ptr<Dialog> dlg;
    if (alert.kind == TurnAlertKind::ShipArrivedEurope) {
      std::weak_ptr<bool> alive = _aliveToken;
      auto euroScreen = std::make_unique<EuropeScreen>(
          &gameState(), [this, alive]() {
            auto guard = alive.lock();
            if (guard && *guard && _processingTurnAlerts) {
              processNextTurnAlert();
            }
          });
      if (alert.targetUnitIndex >= 0) {
        euroScreen->selectShip(alert.targetUnitIndex);
      }
      pushScreen(std::move(euroScreen));
      return;
    } else if (alert.kind == TurnAlertKind::TaxHikeDemand) {
      std::unordered_map<std::string, std::string> placeholders = {
          {"%STRING0", alert.extraString0},
          {"%STRING1", alert.extraString1},
          {"%STRING2", alert.extraString2},
          {"%STRING3", alert.placeholderString3},
          {"%NUMBER0%", std::to_string(alert.placeholderNumber0) + "%"},
          {"%NUMBER0%%", std::to_string(alert.placeholderNumber0) + "%"},
          {"%NUMBER0", std::to_string(alert.placeholderNumber0)},
          {"%NUMBER1%", std::to_string(alert.placeholderNumber1) + "%"},
          {"%NUMBER1%%", std::to_string(alert.placeholderNumber1) + "%"},
          {"%NUMBER1", std::to_string(alert.placeholderNumber1)}};

      std::vector<std::string> taxOptions;
      if (getDialogManager()) {
        if (const auto *optEntry = getDialogManager()->getEntry("TAXOPTIONS")) {
          for (const auto &line : optEntry->lines) {
            std::string optText = line.getFormattedText();
            size_t pos = 0;
            while ((pos = optText.find("%STRING3", pos)) != std::string::npos) {
              optText.replace(pos, 8, alert.placeholderString3);
              pos += alert.placeholderString3.length();
            }
            if (!optText.empty()) {
              taxOptions.push_back(std::move(optText));
            }
          }
        }
      }

      const std::string kingDlg =
          alert.dialogName.empty() ? "KINGTAX" : alert.dialogName;
      pushScreen(std::make_unique<KingAudienceScreen>(
          KingAudienceType::TaxDemand, kingDlg, std::move(placeholders),
          std::move(taxOptions), [this, alert](int optionIndex) {
            const auto nation = gameState().getHumanNation();
            if (optionIndex == 0) {
              gameState().setTaxRate(
                  nation, static_cast<uint8_t>(alert.placeholderNumber1));
              processNextTurnAlert();
              return;
            }

            const int cargoType = alert.targetUnitIndex;
            int dumpedTons = 100;
            if (alert.colonyIndex >= 0 &&
                alert.colonyIndex <
                    static_cast<int>(gameState().getColonies().size()) &&
                cargoType >= 0 && cargoType < 16) {
              auto &col = gameState().getColonies()[alert.colonyIndex];
              int available = col.stock[cargoType];
              dumpedTons = std::min(100, available > 0 ? available : 100);
              col.stock[cargoType] = std::max<int16_t>(
                  0, static_cast<int16_t>(col.stock[cargoType] - dumpedTons));
            }
            if (cargoType >= 0 && cargoType < 16) {
              gameState().setCargoBoycotted(
                  nation, static_cast<Colonize::CargoType>(cargoType), true);
            }

            auto teaDlg = getDialogManager()
                              ? getDialogManager()->createDialog("TEAPARTY")
                              : nullptr;
            if (teaDlg) {
              teaDlg->setPlaceholder("%STRING0", alert.placeholderString0);
              teaDlg->setPlaceholder("%STRING1", alert.placeholderString1);
              teaDlg->setPlaceholder("%STRING2", alert.placeholderString2);
              teaDlg->setPlaceholder("%STRING3", alert.placeholderString3);
              teaDlg->setPlaceholder("%NUMBER0", std::to_string(dumpedTons));
              teaDlg->setOptionActivatedCallback([this](Dialog &, int) {
                closeActiveDialog();
                processNextTurnAlert();
              });
              setActiveDialog(std::move(teaDlg));
              _mapViewport.markMapDirty();
            } else {
              processNextTurnAlert();
            }
          }));
      return;
    } else if (alert.kind == TurnAlertKind::BrewsterRecruitChoice) {
      if (!gameState().canCreateUnit()) {
        processNextTurnAlert();
        return;
      }
      const auto nat = gameState().getHumanNation();
      auto recruitDlg = getDialogManager()
                            ? getDialogManager()->createDialog("RECRUITCHOOSE")
                            : nullptr;
      if (recruitDlg && getGameData()) {
        recruitDlg->setPlaceholder("%STRING0", alert.placeholderString0);
        recruitDlg->setPlaceholder("%COUNTRY", alert.placeholderString1);
        const auto &professions = getGameData()->getProfessions();
        std::vector<DialogOption> opts;
        for (int s = 0; s < 3; ++s) {
          const uint8_t prof = gameState().getRecruit(nat, s);
          std::string pName = !professions.empty() ? professions[0].name : "";
          if (prof < professions.size()) {
            pName = professions[prof].expertTitle.empty()
                        ? professions[prof].name
                        : professions[prof].expertTitle;
          }
          DialogOption opt;
          opt.text = pName;
          opts.push_back(std::move(opt));
        }
        recruitDlg->setOptions(std::move(opts));
        recruitDlg->setOptionActivatedCallback([this, nat](Dialog &, int opt) {
          closeActiveDialog();
          if (opt >= 0 && opt < 3 && gameState().canCreateUnit()) {
            Colonize::UnitData u{};
            u.owner = static_cast<uint8_t>(nat);
            UnitActionSystem::configureEuropeDockUnitType(
                u, gameState().getRecruit(nat, opt));
            u.order = UnitActionSystem::kOrderSentry;
            u.setEuropeTransitState(Colonize::EuropeTransitState::Docks,
                                    static_cast<uint8_t>(nat));
            gameState().addUnit(u);

            const uint8_t replacement =
                getGameData()
                    ? ExplorationSystem::rollRecruitProfession(
                          gameState(), *getGameData(), nat)
                    : static_cast<uint8_t>(Colonize::Profession::FreeColonist);
            gameState().setRecruit(nat, opt, replacement);
          }
          processNextTurnAlert();
        });
        setActiveDialog(std::move(recruitDlg));
        _mapViewport.markMapDirty();
        return;
      }
      processNextTurnAlert();
      return;
    } else if (alert.kind == TurnAlertKind::RoyalEvent) {
      KingAudienceType aType = KingAudienceType::RoyalPraise;
      if (alert.dialogName == "KINGFUND") {
        aType = KingAudienceType::RoyalGrant;
      } else if (alert.dialogName == "KINGFRIGATE") {
        aType = KingAudienceType::RoyalFrigate;
      } else if (alert.dialogName == "KINGRAISE") {
        aType = KingAudienceType::WarDeclaration;
      }
      std::unordered_map<std::string, std::string> placeholders = {
          {"%STRING0", alert.placeholderString0},
          {"%STRING1", alert.placeholderString1},
          {"%STRING2", alert.placeholderString2},
          {"%NUMBER0%", std::to_string(alert.placeholderNumber0) + "%"},
          {"%NUMBER0%%", std::to_string(alert.placeholderNumber0) + "%"},
          {"%NUMBER0$", std::to_string(alert.placeholderNumber0)},
          {"%NUMBER0", std::to_string(alert.placeholderNumber0)},
          {"%NUMBER1%", std::to_string(alert.placeholderNumber1) + "%"},
          {"%NUMBER1%%", std::to_string(alert.placeholderNumber1) + "%"},
          {"%NUMBER1", std::to_string(alert.placeholderNumber1)}};

      pushScreen(std::make_unique<KingAudienceScreen>(
          aType, alert.dialogName, std::move(placeholders),
          std::vector<std::string>{}, [this, alert](int opt) {
            const auto nation = gameState().getHumanNation();
            if (alert.dialogName == "KINGVICTORY" ||
                alert.dialogName == "KINGMERCY" ||
                alert.dialogName == "KINGLOWER" ||
                alert.dialogName == "KINGRAISE") {
              gameState().setTaxRate(
                  nation, static_cast<uint8_t>(alert.placeholderNumber1));
            } else if (alert.dialogName == "KINGFUND") {
              if (opt == 0) {
                gameState().setGold(nation,
                                    gameState().getGold(nation) +
                                        alert.placeholderNumber0);
                if (alert.placeholderNumber1 > 0) {
                  gameState().setTaxRate(
                      nation, static_cast<uint8_t>(alert.placeholderNumber1));
                }
                auto &natData =
                    gameState().getNation(static_cast<int>(nation));
                if (natData.taxIncreaseCount < 255) {
                  natData.taxIncreaseCount++;
                }
              }
            } else if (alert.dialogName == "KINGFRIGATE") {
              if (opt == 0 && gameState().canCreateUnit()) {
                Colonize::UnitData frigate{};
                frigate.owner = static_cast<uint8_t>(nation);
                frigate.type = static_cast<uint8_t>(Colonize::UnitType::Frigate);
                frigate.moves = 0;
                frigate.setEuropeTransitState(Colonize::EuropeTransitState::InPort,
                                              static_cast<uint8_t>(nation));
                gameState().addUnit(frigate);
              }
            }
            processNextTurnAlert();
          }));
      return;
    } else if (alert.kind == TurnAlertKind::MercenaryOffer) {
      auto mercDlg = getDialogManager()
                         ? getDialogManager()->createDialog("MERCENARIES")
                         : nullptr;
      if (!mercDlg) {
        DialogSpec spec;
        spec.name = "MERCENARIES";
        spec.width = 190;
        DialogSpec::Option opt0;
        opt0.text = "No thank you.";
        spec.options.push_back(opt0);
        DialogSpec::Option opt1;
        opt1.text = "Pay {" + std::to_string(alert.placeholderNumber0) + "$}.";
        spec.options.push_back(opt1);
        mercDlg = std::make_unique<Dialog>(spec);
      }
      mercDlg->setPlaceholder("%STRING0", alert.placeholderString0);
      mercDlg->setPlaceholder("%STRING1", alert.placeholderString1);
      mercDlg->setPlaceholder("%NUMBER0$",
                              std::to_string(alert.placeholderNumber0));
      mercDlg->setPlaceholder("%NUMBER0",
                              std::to_string(alert.placeholderNumber0));

      mercDlg->setOptionActivatedCallback([this, alert](Dialog &, int optIdx) {
        closeActiveDialog();
        if (optIdx == 1) { // Pay
          const auto nation = gameState().getHumanNation();
          if (!gameState().canCreateUnit(3)) {
            auto capDlg = getDialogManager()
                              ? getDialogManager()->createDialog("TOOMANYUNITS")
                              : nullptr;
            if (capDlg) {
              capDlg->setOptionActivatedCallback([this](Dialog &, int) {
                closeActiveDialog();
                processNextTurnAlert();
              });
              setActiveDialog(std::move(capDlg));
              _mapViewport.markMapDirty();
              return;
            }
            processNextTurnAlert();
            return;
          }
          if (getGameData()) {
            CombatSystem::executeMercenaryPurchase(gameState(), *getGameData(),
                                                   static_cast<uint8_t>(nation),
                                                   alert.mercenaryPackage);
          }
          auto confirmDlg = getDialogManager()
                                ? getDialogManager()->createDialog("MERCS")
                                : nullptr;
          if (!confirmDlg) {
            DialogSpec cspec;
            cspec.name = "MERCS";
            cspec.width = 190;
            DialogSpec::Option okOpt;
            okOpt.text = "~OK";
            cspec.options.push_back(okOpt);
            confirmDlg = std::make_unique<Dialog>(cspec);
          }
          confirmDlg->setPlaceholder("%STRING0", alert.placeholderString2);
          confirmDlg->setPlaceholder("%STRING1", alert.placeholderString1);
          confirmDlg->setOptionActivatedCallback([this](Dialog &, int) {
            closeActiveDialog();
            processNextTurnAlert();
          });
          setActiveDialog(std::move(confirmDlg));
          _mapViewport.markMapDirty();
        } else {
          processNextTurnAlert();
        }
      });
      dlg = std::move(mercDlg);
    } else if (alert.kind == TurnAlertKind::FoundingFatherNomination) {
      const auto nation = gameState().getHumanNation();
      auto candidates = getGameData()
                            ? CongressSystem::getEligibleCandidates(
                                  gameState(), nation, *getGameData())
                            : std::vector<Colonize::FoundingFatherId>{};
      _whichFreedomCandidates = candidates;
      DialogSpec spec;
      spec.name = "WHICHFREEDOM";
      spec.width = 240;
      if (getGameData() && getGameData()->hasGameEntry("WHICHFREEDOM")) {
        const auto *entry = getGameData()->getGameEntry("WHICHFREEDOM");
        for (const auto &line : entry->lines) {
          std::string t = line.getPlainText();
          if (!t.empty() && t[0] != ';')
            spec.lines.push_back(t);
        }
      }
      if (spec.lines.empty()) {
        spec.lines = {"The Continental Congress will expand during its next "
                      "session, Your Excellency.  Which Founding Father shall "
                      "we appoint as its next member?"};
      }
      static const char *kCategoryNames[5] = {
          "Trade", "Exploration", "Military", "Political", "Religious"};
      for (auto cand : candidates) {
        DialogSpec::Option opt;
        int fid = static_cast<int>(cand);
        std::string name =
            (getGameData() &&
             fid < static_cast<int>(getGameData()->getFoundingFathers().size()))
                ? getGameData()->getFoundingFathers()[fid].name
                : ("Father " + std::to_string(fid));
        int cat = CongressSystem::getFatherCategory(cand);
        std::string catName = (cat >= 0 && cat < 5) ? kCategoryNames[cat] : "";
        opt.text = name + " (" + catName + ")";
        spec.options.push_back(opt);
      }
      spec.optionActivatedCallback = [this, candidates,
                                      nation](Dialog &, int optionIndex) {
        if (optionIndex >= 0 &&
            optionIndex < static_cast<int>(candidates.size())) {
          CongressSystem::nominateCandidate(gameState(), nation,
                                            candidates[optionIndex]);
        }
        closeActiveDialog();
        processNextTurnAlert();
      };
      dlg =
          getDialogManager() ? getDialogManager()->createDialog(spec) : nullptr;
      if (!dlg) {
        dlg = std::make_unique<Dialog>(spec);
      }
    } else if (alert.kind == TurnAlertKind::FoundingFatherElected) {
      if (getDialogManager() && getDialogManager()->hasDialog("FREEDOM")) {
        dlg = getDialogManager()->createDialog("FREEDOM");
      } else {
        DialogSpec spec;
        spec.name = "FREEDOM";
        spec.width = 190;
        spec.lines = {alert.placeholderString1 +
                      " Founding Fathers announce that {" +
                      alert.placeholderString0 +
                      "} has joined the Continental Congress!"};
        dlg = getDialogManager() ? getDialogManager()->createDialog(spec)
                                 : std::make_unique<Dialog>(spec);
      }
    } else if (alert.kind == TurnAlertKind::RevolutionVictory) {
      dlg = getDialogManager() ? getDialogManager()->createDialog("WINNING")
                               : nullptr;
      if (dlg) {
        dlg->setPlaceholder("%STRING0", alert.placeholderString0);
        dlg->setPlaceholder("%STRING1", alert.placeholderString1);
        auto onWin = [this]() {
          pushScreen(std::make_unique<ClosingCelebrationScreen>(
              [this]() { presentEndgameScoreAndExit(true, true); }));
        };
        _activeDialogOnDismiss = onWin;
        dlg->setOptionActivatedCallback([this, onWin](Dialog &, int) {
          closeActiveDialog();
          onWin();
        });
      } else {
        presentEndgameScoreAndExit(true, true);
        return;
      }
    } else if (alert.kind == TurnAlertKind::MandatoryRetirement) {
      playEventMusic(MusicTrack::DefeatLoss);
      dlg = getDialogManager() ? getDialogManager()->createDialog(alert.dialogName)
                               : nullptr;
      if (dlg) {
        auto onRetire = [this]() { presentEndgameScoreAndExit(false, true); };
        _activeDialogOnDismiss = onRetire;
        dlg->setOptionActivatedCallback([this, onRetire](Dialog &, int) {
          closeActiveDialog();
          onRetire();
        });
      } else {
        presentEndgameScoreAndExit(false, true);
        return;
      }
    } else if (alert.kind == TurnAlertKind::RevolutionDefeatColonies ||
               alert.kind == TurnAlertKind::RevolutionDefeatPorts ||
               alert.kind == TurnAlertKind::RevolutionDefeatPopulation ||
               alert.kind == TurnAlertKind::LoseNoColonies) {
      playEventMusic(MusicTrack::DefeatLoss);
      dlg = getDialogManager() ? getDialogManager()->createDialog(alert.dialogName)
                               : nullptr;
      if (dlg) {
        auto onLose = [this]() { presentEndgameScoreAndExit(false, false); };
        _activeDialogOnDismiss = onLose;
        dlg->setOptionActivatedCallback([this, onLose](Dialog &, int) {
          closeActiveDialog();
          onLose();
        });
      } else {
        presentEndgameScoreAndExit(false, false);
        return;
      }
    } else if (alert.kind == TurnAlertKind::AIEvent && alert.aiPrompt.has_value()) {
      presentAIDiplomacyPrompt(*alert.aiPrompt,
                               [this]() { processNextTurnAlert(); });
      return;
    } else if (!alert.dialogName.empty() && getDialogManager()) {
      dlg = getDialogManager()->createDialog(alert.dialogName);
      if (dlg) {
        dlg->setOptionActivatedCallback([this](Dialog &, int) {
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
      if (!alert.extraString0.empty()) {
        dlg->setPlaceholder("%COUNTRY", alert.extraString0);
      }
      dlg->setPlaceholder("%NUMBER0%%",
                          std::to_string(alert.placeholderNumber0) + "%");
      dlg->setPlaceholder("%NUMBER0%",
                          std::to_string(alert.placeholderNumber0) + "%");
      dlg->setPlaceholder("%NUMBER0$",
                          std::to_string(alert.placeholderNumber0));
      dlg->setPlaceholder("%NUMBER0",
                          std::to_string(alert.placeholderNumber0));
      dlg->setPlaceholder("%NUMBER1%%",
                          std::to_string(alert.placeholderNumber1) + "%");
      dlg->setPlaceholder("%NUMBER1%",
                          std::to_string(alert.placeholderNumber1) + "%");
      dlg->setPlaceholder("%NUMBER1$",
                          std::to_string(alert.placeholderNumber1));
      dlg->setPlaceholder("%NUMBER1",
                          std::to_string(alert.placeholderNumber1));
      dlg->setPlaceholder("%NUMBER2%%",
                          std::to_string(alert.placeholderNumber2) + "%");
      dlg->setPlaceholder("%NUMBER2%",
                          std::to_string(alert.placeholderNumber2) + "%");
      dlg->setPlaceholder("%NUMBER2$",
                          std::to_string(alert.placeholderNumber2));
      dlg->setPlaceholder("%NUMBER2",
                          std::to_string(alert.placeholderNumber2));
      setActiveDialog(std::move(dlg));
      _mapViewport.markMapDirty();
      return;
    }
  }

  _processingTurnAlerts = false;
  _processingAutoMoves = true;
  processNextAutoMoveUnit();
  _mapViewport.markMapDirty();
  updateMenuItemState();
}

void GameScreen::presentEndgameScoreAndExit(bool wonIndependence,
                                            bool allowContinue) {
  if (!_gameState) {
    if (getScreenManager()) {
      getScreenManager()->popScreen();
    }
    return;
  }

  const auto nat = gameState().getHumanNation();
  const int natIdx = static_cast<int>(nat);
  const auto diff = gameState().getDifficulty();
  const int score =
      getGameData() ? gameState().calculateFinalScore(nat, *getGameData()) : 0;
  const int ratingPercent = GameState::calculateColonizationRating(score, diff);
  const int rankIdx = GameState::calculateEpitaphRank(score, diff);

  const auto &player = gameState().getPlayer(natIdx);
  const std::string leaderName = player.name;
  const std::string countryName = player.country;

  HallOfFameEntry entry{};
  std::snprintf(entry.name, sizeof(entry.name), "%s", leaderName.c_str());
  entry.nation = static_cast<int16_t>(natIdx);
  entry.inRevolution = gameState().isIndependenceSigned() ? 1 : 0;
  entry.wonIndependence = wonIndependence ? 1 : 0;
  entry.year = static_cast<int16_t>(gameState().getYear());
  entry.season = gameState().isAutumn() ? 1 : 0;
  entry.difficulty = static_cast<int16_t>(diff);
  entry.score = static_cast<int16_t>(std::min(score, 32767));
  entry.ratingPercent = static_cast<int16_t>(std::min(ratingPercent, 32767));
  entry.rankIndex = static_cast<int16_t>(rankIdx);

  int insertedSlot = -1;
  if (getAssetManager()) {
    const std::string hfPath = getAssetManager()->getFullPath("HALLFAME.DAT");
    HallOfFame hof;
    hof.loadFromFile(hfPath);
    insertedSlot = hof.recordEntryWithIndex(entry);
    if (insertedSlot >= 0 && insertedSlot < static_cast<int>(HallOfFame::kMaxEntries)) {
      hof.saveToFile(hfPath);
    }
  }

  auto afterHofDismiss = [this, allowContinue]() {
    if (allowContinue && getDialogManager()) {
      auto scoredDlg = getDialogManager()->createDialog("SCORED");
      if (scoredDlg) {
        scoredDlg->setOptionActivatedCallback([this](Dialog &, int opt) {
          closeActiveDialog();
          if (opt == 0) {
            if (getScreenManager()) {
              getScreenManager()->setRootScreen(
                  std::make_unique<MainMenuScreen>());
            }
          } else {
            processNextTurnAlert();
          }
        });
        setActiveDialog(std::move(scoredDlg));
        _mapViewport.markMapDirty();
        return;
      }
    }
    if (getScreenManager()) {
      getScreenManager()->setRootScreen(std::make_unique<MainMenuScreen>());
    }
  };

  auto pushHof = [this, insertedSlot, entry, afterHofDismiss]() {
    if (!getScreenManager()) {
      afterHofDismiss();
      return;
    }
    const HallOfFameEntry *overflowPtr =
        (insertedSlot >= static_cast<int>(HallOfFame::kMaxEntries)) ? &entry : nullptr;
    getScreenManager()->replaceScreen(
        std::make_unique<HallOfFameScreen>(insertedSlot, overflowPtr, afterHofDismiss));
  };

  auto pushRank = [this, ratingPercent, rankIdx, countryName, leaderName, pushHof]() {
    if (!getScreenManager()) {
      pushHof();
      return;
    }
    getScreenManager()->replaceScreen(
        std::make_unique<RankScreen>(ratingPercent, rankIdx, countryName, leaderName, pushHof));
  };

  if (getScreenManager()) {
    pushScreen(std::make_unique<ScoreScreen>(gameState(), getGameData().get(), pushRank));
  } else {
    afterHofDismiss();
  }
}

void GameScreen::triggerTutorialHint(
    int tutorialId,
    const std::unordered_map<std::string, std::string> &placeholders) {
  if (!_gameState || _activeDialog) {
    return;
  }
  auto dlg = createTutorialDialog(gameState(), tutorialId, placeholders);
  if (!dlg) {
    return;
  }
  dlg->setOptionActivatedCallback([this](Dialog &, int) {
    closeActiveDialog();
  });
  setActiveDialog(std::move(dlg));
  _mapViewport.markMapDirty();
}

void GameScreen::checkContextualTutorials(int activeUnitIndex) {
  if (!_gameState || _activeDialog || !gameState().isTutorialHintsEnabled() ||
      !getGameData()) {
    return;
  }
  const auto *u = gameState().getUnit(activeUnitIndex);
  if (!u || u->type == 0xFF) {
    return;
  }
  const auto *gd = getGameData().get();
  const int humanNation = gameState().getHumanPlayerIndex();
  if (humanNation < 0) {
    return;
  }
  const auto *cInfo = gd->getCountryByIndex(humanNation);
  const std::string homePort = cInfo ? cInfo->homePort : "";
  auto cargoName = [gd](int idx) -> std::string {
    return (idx >= 0 && idx < static_cast<int>(gd->getCargos().size()))
               ? gd->getCargos()[static_cast<size_t>(idx)].name
               : "";
  };

  const bool onMap = !u->isInEuropeOrTransit();
  const auto ut = static_cast<Colonize::UnitType>(u->type);

  // T19: Native Convert unit
  if (ut == Colonize::UnitType::Colonist &&
      u->profession == static_cast<uint8_t>(Colonize::Profession::IndianConvert)) {
    triggerTutorialHint(19);
    if (_activeDialog) return;
  }

  // T13: Pioneers first active on New World map
  if (ut == Colonize::UnitType::Pioneer && onMap) {
    triggerTutorialHint(13);
    if (_activeDialog) return;
  }

  // T14: Soldiers / Dragoons on map
  if ((ut == Colonize::UnitType::Soldier || ut == Colonize::UnitType::Dragoon) &&
      onMap) {
    triggerTutorialHint(14);
    if (_activeDialog) return;
  }

  // T11: Ship exploring New World waters
  if (MovementSystem::isNavalUnit(*gd, u->type) && onMap &&
      (gameState().getTurn() > 1 || gameState().isTutorialShown(2))) {
    const auto *uInfo = gd->getUnitByIndex(u->type);
    triggerTutorialHint(
        11, {{"%STRING0", uInfo ? uInfo->name : ""}, {"%STRING1", homePort}});
    if (_activeDialog) return;
  }

  // T15: New colonist standing on own colony
  if (ut == Colonize::UnitType::Colonist && onMap) {
    if (const auto *col = gameState().getColonyAt(u->x, u->y)) {
      if (col->nation == u->owner) {
        triggerTutorialHint(15, {{"%STRING0", std::string(col->name)}});
        if (_activeDialog) return;
      }
    }
  }

  // Count human colonies once for site / docks / stockade hints
  int humanColonies = 0;
  for (const auto &col : gameState().getColonies()) {
    if (col.nation == static_cast<uint8_t>(humanNation)) {
      ++humanColonies;
    }
  }

  // T03: Good site for first colony
  if (humanColonies == 0 && onMap && !MovementSystem::isNavalUnit(*gd, u->type)) {
    const auto chk =
        UnitActionSystem::checkColonyFoundingEligibility(gameState(), activeUnitIndex, gd);
    if (chk.status == UnitActionSystem::FoundColonyStatus::Ok) {
      int bestJob = 0;
      int bestYield = -1;
      const int eastDir = Colony::getTileIndexFromOffset(1, 0);
      if (eastDir >= 0 && u->x > 0) {
        Colonize::ColonyData probe{};
        probe.x = static_cast<uint16_t>(u->x - 1);
        probe.y = u->y;
        probe.nation = u->owner;
        for (uint8_t job = 0; job <= 6; ++job) {
          const int y =
              Colony::calculatePotentialWorkedTileYield(
                  probe, eastDir, job,
                  static_cast<uint8_t>(Colonize::Profession::FreeColonist),
                  gameState(), gd)
                  .count;
          if (y > bestYield) {
            bestYield = y;
            bestJob = job;
          }
        }
      }
      const int cargoIdx = static_cast<int>(Colony::getCargoForJob(static_cast<uint8_t>(bestJob)));
      triggerTutorialHint(3, {{"%STRING0", cargoName(cargoIdx)}});
      if (_activeDialog) return;
    }
  }

  // T08: Free Colonist near friendly native village
  if (ut == Colonize::UnitType::Colonist &&
      u->profession == static_cast<uint8_t>(Colonize::Profession::FreeColonist) &&
      onMap) {
    bool nearVillage = false;
    for (const auto &tr : gameState().getTribes()) {
      if (std::max(std::abs(static_cast<int>(tr.x) - static_cast<int>(u->x)),
                   std::abs(static_cast<int>(tr.y) - static_cast<int>(u->y))) <= 3) {
        nearVillage = true;
        break;
      }
    }
    if (nearVillage) {
      const size_t freeProfIdx = static_cast<size_t>(Colonize::Profession::FreeColonist);
      const std::string profName = (freeProfIdx < gd->getProfessions().size())
                                       ? gd->getProfessions()[freeProfIdx].name
                                       : "";
      triggerTutorialHint(8, {{"%STRING0", profName}});
      if (_activeDialog) return;
    }
  }

  // T10 (plow/clear) & T09 (road) for active Pioneer on unimproved land
  if (ut == Colonize::UnitType::Pioneer && onMap) {
    if (UnitActionSystem::canPlowField(gameState(), u->x, u->y) ||
        UnitActionSystem::canClearForest(gameState(), u->x, u->y)) {
      triggerTutorialHint(10);
      if (_activeDialog) return;
    } else if (u->order == UnitActionSystem::kOrderNone &&
               (gameState().getTile(1, u->x, u->y).full & 0x08) == 0 &&
               !MovementSystem::isWaterTile(gameState(), u->x, u->y)) {
      triggerTutorialHint(9);
      if (_activeDialog) return;
    }
  }

  // T05: Recruits waiting on European docks after founding a colony
  if (humanColonies > 0) {
    for (const auto &unit : gameState().getUnits()) {
      if (unit.type != 0xFF && unit.owner == static_cast<uint8_t>(humanNation) &&
          unit.getEuropeTransitState() == Colonize::EuropeTransitState::Docks &&
          !MovementSystem::isNavalUnit(*gd, unit.type)) {
        const size_t pIdx = unit.profession;
        std::string recName = "Colonist";
        if (pIdx < gd->getProfessions().size()) {
          const auto &pr = gd->getProfessions()[pIdx];
          recName = pr.expertTitle.empty() ? pr.name : pr.expertTitle;
        }
        triggerTutorialHint(
            5, {{"%STRING0", homePort}, {"%STRING1", recName}});
        if (_activeDialog) return;
        break;
      }
    }
  }

  // T06 (cargo ready to ship) & T07 (stockade advice) across human colonies
  for (const auto &col : gameState().getColonies()) {
    if (col.nation != static_cast<uint8_t>(humanNation)) continue;
    for (int c = 1; c < 16; ++c) {
      if (col.stock[c] >= 50) {
        triggerTutorialHint(6, {{"%NUMBER0", std::to_string(col.stock[c])},
                                {"%STRING0", cargoName(c)},
                                {"%STRING1", std::string(col.name)},
                                {"%STRING2", homePort}});
        if (_activeDialog) return;
      }
    }
    if (col.population >= 3 && col.buildings.stockade == 0) {
      triggerTutorialHint(7, {{"%STRING0", std::string(col.name)}});
      if (_activeDialog) return;
    }
  }
}

void GameScreen::startCombatAnimation(int attackerUnitIndex, int fromX, int fromY,
                                      int targetX, int targetY,
                                      const CombatResult &result) {
  if (!getScreenManager() || !getAssetManager() ||
      gameState().isFastPieceSlideEnabled()) {
    presentCombatResultDialog(result);
    return;
  }
  const auto *u = gameState().getUnit(attackerUnitIndex);
  if (!u || u->type == 0xFF || u->isInEuropeOrTransit()) {
    presentCombatResultDialog(result);
    return;
  }
  _combatAnim.active = true;
  _combatAnim.attackerUnitIndex = attackerUnitIndex;
  _combatAnim.fromX = fromX;
  _combatAnim.fromY = fromY;
  _combatAnim.toX = targetX;
  _combatAnim.toY = targetY;
  _combatAnim.elapsed = 0.0f;
  _combatAnim.duration = 0.30f;
  _combatAnim.pendingResult = result;
  _mapViewport.setAnimatingUnit(attackerUnitIndex, static_cast<float>(fromX),
                                static_cast<float>(fromY));
  _mapViewport.markMapDirty();
}

} // namespace Viceroy
