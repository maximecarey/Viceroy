#include "screens/GameScreen.h"

#include "ExplorationSystem.h"
#include "FogOfWarSystem.h"
#include "MovementSystem.h"
#include "UnitActionSystem.h"
#include "game/ai/AITurnManager.h"
#include "colonize/SpriteSheet.h"
#include "game/CongressSystem.h"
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
#include "screens/IndianAdviserScreen.h"
#include "screens/LaborAdviserScreen.h"
#include "screens/NavalAdviserScreen.h"
#include "screens/ReligiousAdviserScreen.h"
#include "screens/ScoreScreen.h"
#include "screens/StaticBackgroundScreen.h"
#include "screens/StubScreen.h"
#include "screens/TerrainInfoScreen.h"

#include <cassert>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <iostream>

namespace Viceroy {

GameScreen::GameScreen(std::unique_ptr<GameState> gameState)
    : _gameState(std::move(gameState)), _menu(*this), _mapViewport(*this),
      _sidePanel(*this, _mapViewport) {
  assert(_gameState && "GameScreen requires a valid GameState");
}

GameScreen::~GameScreen() { cleanupCursors(); }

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
}

void GameScreen::onResume() {
  if (!_processingTurnAlerts && !_processingAutoMoves && !_aiPlayback.active) {
    syncEndOfTurnState();
  }
  _mapViewport.markMapDirty();
  updateMenuItemState();
}

void GameScreen::onExit() {
  _processingAutoMoves = false;
  cancelAITurnPhase();
  finishUnitMoveAnimation();
  cleanupCursors();
  _sidePanel.getMiniMap().cancelDrag();
  unregisterDialogCallbacks();
  closeActiveDialog();
  std::cout << "Exiting game screen" << std::endl;
}

ScreenResult GameScreen::handleEvent(const SDL_Event &event) {

  if (_activeDialog && _activeDialog->getName() == "COMBAT ANALYSIS") {
    if (event.type == SDL_MOUSEBUTTONUP) {
      if (event.button.button == SDL_BUTTON_LEFT) {
        if (_activeCombatOdds.has_value() && getGameData()) {
          CombatOdds odds = *_activeCombatOdds;
          _activeDialog.reset();
          _activeCombatOdds.reset();
          _activeCombatIntent.reset();
          CombatResult result =
              CombatSystem::resolveCombat(gameState(), *getGameData(), odds);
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
          CombatResult result =
              CombatSystem::resolveCombat(gameState(), *getGameData(), odds);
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

    if (_activeDialog) {
        Dialog* currentDialogPtr = _activeDialog.get();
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
      }
      if (_pendingDialog) {
        _activeDialog = std::move(_pendingDialog);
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
    auto onActivated = [this, currentDialogPtr,
                        handleAlertClose](int /*optionIndex*/) {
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

  if (_aiPlayback.active) {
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

  if (event.type == SDL_WINDOWEVENT &&
      (event.window.event == SDL_WINDOWEVENT_LEAVE ||
       event.window.event == SDL_WINDOWEVENT_FOCUS_LOST)) {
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
      const auto *u =
          (activeUnit >= 0) ? gameState().getUnit(activeUnit) : nullptr;
      const bool hasActiveUnit = (u != nullptr && u->type != 0xFF);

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

  auto moveActiveUnitStep = [this](int dx, int dy) -> bool {
    if (isUnitMoveAnimating()) {
      return false;
    }
    const int activeUnit = gameState().getActiveUnitIndex();
    if (activeUnit >= 0 && getGameData()) {
      const auto *u = gameState().getUnit(activeUnit);
      if (u && MovementSystem::hasMovesRemaining(*getGameData(), *u)) {
        const int targetX = u->x + dx;
        const int targetY = u->y + dy;
        if (targetX >= 0 && targetX < gameState().getMapWidth() &&
            targetY >= 0 && targetY < gameState().getMapHeight()) {
          const CombatIntent intent = CombatSystem::checkCombatIntent(
              gameState(), *getGameData(), activeUnit, targetX, targetY);
          if (intent.status == CombatIntentStatus::PeaceTreatyPrompt) {
            if (intent.targetColonyIndex >= 0 && _aiTurnManager && getGameData()) {
              auto focusScoutOrVisitorIfDone = [this, activeUnit]() {
                const auto *su = gameState().getUnit(activeUnit);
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
                    gameState(), *getGameData(), activeUnit, intent.targetColonyIndex);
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
                                       ? getDialogManager()->createDialog("NOMAYORSDURINGREV")
                                       : nullptr;
                        if (msg) {
                          msg->setPortraitAsset("MSS3.SS");
                          _activeDialog = std::move(msg);
                        }
                        focusScoutOrVisitorIfDone();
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
                        const auto& dlgKey =
                            _aiTurnManager->getBlackboard()
                                .nations[intent.targetNation]
                                .diplomacyWith[humanNation]
                                .lastOutcomeDialog;
                        if (dlgKey == "LOSTOURSCOUTS") {
                          AI::AIDiplomacyPrompt lost;
                          lost.kind = AI::AIDiplomacyPromptKind::EuropeanTradeVisit;
                          lost.dialogName = "LOSTOURSCOUTS";
                          lost.advisorAsset = "MSS3.SS";
                          if (getGameData()) {
                            const auto* c = getGameData()->getCountryByIndex(
                                intent.targetNation);
                            const auto* col = gameState().getColony(
                                intent.targetColonyIndex);
                            lost.stringTokens = {
                                c ? c->nationality : "",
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
                        if (origOnResponse) origOnResponse(2);
                        auto msg = getDialogManager()
                                       ? getDialogManager()->createDialog("NOWARSDURINGREV")
                                       : nullptr;
                        if (msg) {
                          msg->setPortraitAsset("MSS3.SS");
                          _activeDialog = std::move(msg);
                        }
                        focusScoutOrVisitorIfDone();
                        return;
                      }
                      CombatSystem::setWar(gameState(),
                                           static_cast<uint8_t>(gameState().getHumanNation()),
                                           intent.targetNation, true);
                      executeCombatEncounter(activeUnit, targetX, targetY, intent);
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
                      gameState(), *getGameData(), activeUnit, intent.targetColonyIndex);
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
    if (gameState().getActiveUnitIndex() >= 0) {
      dispatch(Action::fromShortcut(ActionId::WaitForNextUnit));
    } else {
      _mapViewport.nudgeScroll(0, -32);
    }
    break;
  case SDLK_DOWN:
    if (!moveActiveUnitStep(0, 1)) {
      _mapViewport.nudgeScroll(0, 32);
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
  if (auto *assetManager = getAssetManager()) {
    assetManager->updateWaterColorCycle(
        deltaTime, gameState().isWaterColorCyclingEnabled());
  }

  if (_activeDialog || _menu.isOpen()) {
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
  _sidePanel.render(renderer);
  _menu.render(renderer);

  if (!_activeStatusMessage.empty() && !_menu.isOpen()) {
    drawFilledRect({0, 0, 320, 9}, getColor(PaletteIndex::Black));
    drawLineVirtual(0, 9, 319, 9, getColor(PaletteIndex::BrownBorder));
    drawTextVirtual(_activeStatusMessage, 160, 1,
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

void GameScreen::pushStubScreen(const std::string &title) {
  pushScreen(std::make_unique<StubScreen>(title));
}

void GameScreen::openColonyScreen(int colonyIndex, int initialViewMode,
                                  std::function<void()> onClose,
                                  int initialSelectedUnit) {
  if (!_gameState)
    return;
  pushScreen(std::make_unique<ColonyScreen>(_gameState.get(), colonyIndex,
                                            initialViewMode, std::move(onClose),
                                            initialSelectedUnit));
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
  case ActionId::ViewPieces:
    std::cout << "View pieces" << std::endl;
    break;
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
    pushStubScreen("Create Unit");
    break;
  case ActionId::CheatDebugInfoFlags:
    pushStubScreen("Debug Info Flags");
    break;
  case ActionId::CheatSetHumanPlayer:
    pushStubScreen("Set Human Player");
    break;
  case ActionId::CheatKillIndians:
    pushStubScreen("Kill Indians");
    break;
  case ActionId::CheatAdvanceRevolutionStatus:
    pushStubScreen("Advance Revolution Status");
    break;
  case ActionId::CheatSoundTest:
    pushStubScreen("Sound Test");
    break;
  case ActionId::CheatMemoryCheck:
    pushStubScreen("Memory Check");
    break;
  case ActionId::CheatShowStrategy:
    pushStubScreen("Show Strategy");
    break;
  case ActionId::CheatShowColonySites:
    pushStubScreen("Show Colony Sites");
    break;
  case ActionId::CheatTestRoutine:
    pushStubScreen("Test Routine");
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
      const uint8_t mask = static_cast<uint8_t>(1 << humanNation);
      const int mapW = gameState().getMapWidth();
      const int mapH = gameState().getMapHeight();
      for (int ty = 0; ty < mapH; ++ty) {
        for (int tx = 0; tx < mapW; ++tx) {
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
  spec.options = {
      {"~T Toggle Hidden Terrain"},
      {"~C Close"},
  };
  spec.defaultOption = 1;
  spec.smallFont = true;
  spec.optionActivatedCallback = [this](Dialog &, int optionIndex) {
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

void GameScreen::executeDragMove(int targetX, int targetY) {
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
    u->order = UnitActionSystem::kOrderGoTo;
    u->setGotoTarget(static_cast<uint8_t>(dest.x),
                     static_cast<uint8_t>(dest.y));

    const auto firstStep = path.front();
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

  // Set multi-turn movement order
  u->order = UnitActionSystem::kOrderGoTo;
  u->setGotoTarget(static_cast<uint8_t>(targetX),
                   static_cast<uint8_t>(targetY));

  // First step
  const auto firstStep = path.front();
  std::vector<SDL_Point> remainingSteps(path.begin() + 1, path.end());

  startUnitMoveAnimation(activeUnit, u->x, u->y, firstStep.x, firstStep.y,
                         remainingSteps, true, targetX, targetY);
}

void GameScreen::startUnitMoveAnimation(
    int unitIndex, int fromX, int fromY, int toX, int toY,
    const std::vector<SDL_Point> &remainingSteps, bool isGoTo, int gotoTargetX,
    int gotoTargetY, bool isLandfall, int landfallTargetX,
    int landfallTargetY, bool isTradeRoute, bool tradeRouteToEurope) {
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
  _moveAnim.pendingLandfall = false;
  _moveAnim.landfallUnitIndex = -1;
  _moveAnim.pendingTreasureUnitIndex = -1;
  _moveAnim.pendingTreasureColonyIndex = -1;
  _moveAnim.pendingBombardment = false;
  _moveAnim.pendingBombardResult = {};
  _moveAnim.phase = UnitMoveAnimation::Phase::Translating;

  // Unit begins translating from current cell; do not advance selection or mark
  // map dirty yet
  _mapViewport.setAnimatingUnit(unitIndex, static_cast<float>(fromX),
                                static_cast<float>(fromY));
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
          const auto *u = gameState().getUnit(_moveAnim.unitIndex);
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
        if (res.reachedHighSeas &&
            !(_moveAnim.isTradeRoute && _moveAnim.tradeRouteToEurope)) {
          _moveAnim.pendingSailHome = true;
          _moveAnim.sailHomeUnitIndex = _moveAnim.unitIndex;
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
          const bool fastSlide = gameState().isFastPieceSlideEnabled();
          _moveAnim.translationDuration =
              getUnitMoveTranslationDurationSec(fastSlide);
          _moveAnim.pauseDuration = kUnitMoveStepPauseDurationSec;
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

void GameScreen::finishUnitMoveAnimation() {
  if (!_moveAnim.isActive()) {
    _mapViewport.clearAnimatingUnit();
    return;
  }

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
  _moveAnim.isTradeRoute = false;
  _moveAnim.tradeRouteToEurope = false;
  _moveAnim.wasBlocked = false;

  bool shouldFocusNext = false;
  bool pushedWoodcut = false;
  TradeRouteExecResult tradeRouteRes;

  auto *u =
      (bombarded && bombardResult.defenderLoss == CombatLossType::SunkPrivateer)
          ? nullptr
          : gameState().getUnit(finishedUnitIndex);
  if (u) {
    if (bombarded) {
      if (bombardResult.defenderLoss != CombatLossType::DamagedShip) {
        u->order = UnitActionSystem::kOrderNone;
        u->setGotoTarget(0, 0);
      }
    }

    if (!bombarded) {
      auto optWc =
          TurnSystem::checkMapExploreMilestones(gameState(), u->x, u->y);
      if (optWc.has_value()) {
        pushScreen(std::make_unique<WoodcutScreen>(*optWc));
        pushedWoodcut = true;
      }
    }

    if (landfall) {
      u->order = UnitActionSystem::kOrderNone;
      u->setGotoTarget(0, 0);
    }

    const bool interrupted = sailHome || landfall || bombarded ||
                             villageIdx >= 0 ||
                             rumor.type != RumorOutcomeType::None ||
                             treasureUnit >= 0 || wasBlocked;

    if (isTradeRoute) {
      if (getGameData()) {
        tradeRouteRes = TradeRouteSystem::completeUnitTradeRouteArrival(
            gameState(), *getGameData(), finishedUnitIndex,
            wasBlocked || bombarded);
      }
    } else if (!sailHome && !landfall && !bombarded) {
      if (isGoTo) {
        if (interrupted) {
          u->order = UnitActionSystem::kOrderNone;
          u->setGotoTarget(0, 0);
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
    }
  } else {
    // Unit vanished or was disbanded
    if (!sailHome && !landfall && !bombarded && !_processingAutoMoves) {
      shouldFocusNext = true;
    }
  }

  bool openedModal = pushedWoodcut;
  if (bombarded) {
    openedModal = true;
    presentCombatResultDialog(bombardResult);
  } else if (sailHome && sailHomeUnit >= 0) {
    openedModal = true;
    promptSailHomeDialog(sailHomeUnit);
  } else if (landfall && landfallUnit >= 0) {
    openedModal = true;
    promptLandfallDialog(landfallUnit, landfallTargetX, landfallTargetY);
  } else if (villageIdx >= 0 && villageUnit >= 0) {
    openedModal = true;
    promptIndianVillageDialog(villageUnit, villageIdx);
  } else if (treasureUnit >= 0 && treasureColony >= 0) {
    openedModal = true;
    promptKingGalleonTreasureDialog(treasureUnit, treasureColony);
  } else if (rumor.type != RumorOutcomeType::None) {
    openedModal = true;
    presentRumorDialog(rumor);
  } else if (gameState().hasPendingNewWorldDiscovery()) {
    openedModal = true;
    triggerNewWorldDiscovery();
  } else if (tradeRouteRes.routeLoopTriggered ||
             tradeRouteRes.revolutionBlockedEurope) {
    openedModal = true;
    presentTradeRouteAlert(
        tradeRouteRes,
        _processingAutoMoves
            ? std::function<void()>()
            : std::function<void()>([this]() { focusNextMovableUnit(); }),
        false);
  } else if (_aiTurnManager && finishedUnitIndex >= 0 && getGameData()) {
    const auto enc = _aiTurnManager->handleEuropeanLandEncounter(
        gameState(), *getGameData(), finishedUnitIndex);
    if (!enc.prompts.empty()) {
      openedModal = true;
      auto presentNext = std::make_shared<std::function<void(size_t)>>();
      *presentNext = [this, prompts = enc.prompts, presentNext](size_t idx) {
        if (idx >= prompts.size()) {
          return;
        }
        const size_t next = idx + 1;
        presentAIDiplomacyPrompt(
            prompts[idx],
            (next < prompts.size())
                ? std::function<void()>([presentNext, next]() { (*presentNext)(next); })
                : std::function<void()>());
      };
      (*presentNext)(0);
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
    _activeDialog = std::move(dlg);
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
      if (u->x == targetX && u->y == targetY) {
        u->order = UnitActionSystem::kOrderNone;
        u->setGotoTarget(0, 0);
        continue;
      }

      auto path = MovementSystem::findPath(gameState(), *getGameData(), *u,
                                           targetX, targetY);
      if (path.empty()) {
        u->order = UnitActionSystem::kOrderNone;
        u->setGotoTarget(0, 0);
        continue;
      }

      const auto firstStep = path.front();
      const CombatIntent intent = CombatSystem::checkCombatIntent(
          gameState(), *getGameData(), static_cast<int>(i), firstStep.x,
          firstStep.y);
      if (intent.status != CombatIntentStatus::None) {
        u->order = UnitActionSystem::kOrderNone;
        u->setGotoTarget(0, 0);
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
                             targetY);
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
  _aiPlayback.animatingMove = false;
  _aiPlayback.pendingFactions.clear();
  _aiPlayback.pendingMoves.clear();
  _aiPlayback.pendingPrompts.clear();
  _aiPlayback.playbackUnits.clear();
  _aiPlayback.hiddenPlaybackIdx = -1;
  _mapViewport.setUnitRenderOverride(nullptr);
  _mapViewport.clearAnimatingUnit();
}

void GameScreen::startAITurnPhase() {
  cancelAITurnPhase();
  if (!_aiTurnManager || !getGameData()) {
    _processingTurnAlerts = true;
    processNextTurnAlert();
    return;
  }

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
    const auto &units = _aiPlayback.playbackUnits;
    for (int i = 0; i < static_cast<int>(units.size()); ++i) {
      const auto &u = units[i];
      if (u.type != 0xFF && !u.isInEuropeOrTransit() && u.owner == ev.owner &&
          u.type == ev.unitSnapshot.type && u.x == ev.fromX && u.y == ev.fromY) {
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

  while (_aiPlayback.active) {
    if (!_aiPlayback.pendingMoves.empty()) {
      AI::AIMoveEvent ev = std::move(_aiPlayback.pendingMoves.front());
      _aiPlayback.pendingMoves.pop_front();

      const int matchIdx = findPlaybackUnitIndex(ev);
      if (!ev.visibleToHuman) {
        if (!ev.isCombat) {
          if (matchIdx >= 0) {
            _aiPlayback.playbackUnits[matchIdx].x = static_cast<uint8_t>(ev.toX);
            _aiPlayback.playbackUnits[matchIdx].y = static_cast<uint8_t>(ev.toY);
          } else if (ev.unitSnapshot.type != 0xFF) {
            auto copy = ev.unitSnapshot;
            copy.x = static_cast<uint8_t>(ev.toX);
            copy.y = static_cast<uint8_t>(ev.toY);
            _aiPlayback.playbackUnits.push_back(copy);
          }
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
      _aiPlayback.duration = getUnitMoveTranslationDurationSec(
          gameState().isFastPieceSlideEnabled());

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

      presentAIDiplomacyPrompt(prompt, [this]() {
        if (!_aiPlayback.advancing) {
          advanceAITurnPhase();
        }
      });
      if (!_activeDialog && !_pendingDialog) {
        continue;
      }
      return;
    }

    if (_aiPlayback.pendingFactions.empty()) {
      _aiPlayback.active = false;
      _aiPlayback.playbackUnits.clear();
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

    _aiPlayback.playbackUnits = gameState().getUnits();
    const bool cheatReveal = _mapViewport.isShowingHiddenTerrain();
    AI::AITurnReport rep;
    switch (step.kind) {
    case AIPlaybackState::AIFactionKind::NativeTribe:
      rep = _aiTurnManager->executeNativeTribeTurn(
          gameState(), *getGameData(), step.id, nullptr, cheatReveal);
      break;
    case AIPlaybackState::AIFactionKind::EuropeanNation:
      rep = _aiTurnManager->executeEuropeanNationTurn(
          gameState(), *getGameData(), step.id, nullptr, cheatReveal);
      break;
    case AIPlaybackState::AIFactionKind::REF:
      rep = _aiTurnManager->executeREFTurn(gameState(), *getGameData(), nullptr,
                                           cheatReveal);
      break;
    case AIPlaybackState::AIFactionKind::MacroEvents:
      rep = _aiTurnManager->executeMacroEvents(gameState(), *getGameData(),
                                               nullptr, cheatReveal);
      break;
    }

    const bool anyVisibleMove = std::any_of(
        rep.visibleMoves.begin(), rep.visibleMoves.end(),
        [](const AI::AIMoveEvent &ev) { return ev.visibleToHuman; });
    if (anyVisibleMove) {
      for (const auto &ev : rep.visibleMoves) {
        _aiPlayback.pendingMoves.push_back(ev);
      }
    }
    for (const auto &p : rep.prompts) {
      _aiPlayback.pendingPrompts.push_back(p);
    }
  }
}

void GameScreen::updateAIMoveAnimation(float deltaTime) {
  if (!_aiPlayback.active || !_aiPlayback.animatingMove) {
    return;
  }

  _aiPlayback.elapsed += deltaTime;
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
    if (_aiPlayback.hiddenPlaybackIdx >= 0 &&
        _aiPlayback.hiddenPlaybackIdx <
            static_cast<int>(_aiPlayback.playbackUnits.size())) {
      _aiPlayback.playbackUnits[_aiPlayback.hiddenPlaybackIdx].x =
          static_cast<uint8_t>(_aiPlayback.currentMove.toX);
      _aiPlayback.playbackUnits[_aiPlayback.hiddenPlaybackIdx].y =
          static_cast<uint8_t>(_aiPlayback.currentMove.toY);
    } else if (_aiPlayback.currentMove.unitSnapshot.type != 0xFF) {
      auto copy = _aiPlayback.currentMove.unitSnapshot;
      copy.x = static_cast<uint8_t>(_aiPlayback.currentMove.toX);
      copy.y = static_cast<uint8_t>(_aiPlayback.currentMove.toY);
      _aiPlayback.playbackUnits.push_back(copy);
    }
  }

  _aiPlayback.animatingMove = false;
  _aiPlayback.hiddenPlaybackIdx = -1;
  _mapViewport.clearAnimatingUnit();
  _mapViewport.markMapDirty();
  advanceAITurnPhase();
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
  finishUnitMoveAnimation();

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

  _activeDialogOnDismiss = [this, cb, invokeDone]() {
    if (cb) {
      cb(0);
    }
    if (!_activeDialog && !_pendingDialog) {
      invokeDone();
    }
  };
  _activeDialog = std::move(dlg);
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

    if (alert.tileX >= 0 && alert.tileY >= 0) {
      _mapViewport.setSelectedTile(alert.tileX, alert.tileY);
      _mapViewport.centerOnSelectedTile();
    }

    std::unique_ptr<Dialog> dlg;
    if (alert.kind == TurnAlertKind::TaxHikeDemand) {
      DialogSpec spec;
      spec.name = "KINGTAX";
      spec.width = 190;
      spec.lines = {"\"It is essential that the Crown receive proper "
                    "recompense for its efforts on your behalf. Therefore we "
                    "have graciously decided to raise your tax rate by {" +
                    std::to_string(alert.placeholderNumber0) +
                    "%}. The tax rate is now {" +
                    std::to_string(alert.placeholderNumber1) +
                    "%}. If you wish, you may kiss our royal pinky ring.\""};

      DialogSpec::Option opt0;
      opt0.text = "Kiss pinky ring.";
      spec.options.push_back(opt0);

      DialogSpec::Option opt1;
      opt1.text = "Hold '" + alert.placeholderString3 + " Party.'";
      spec.options.push_back(opt1);

      spec.optionActivatedCallback = [this, alert](Dialog &, int optionIndex) {
        const auto nation = gameState().getHumanNation();
        if (optionIndex == 0) {
          gameState().setTaxRate(
              nation, static_cast<uint8_t>(alert.placeholderNumber1));
          closeActiveDialog();
          processNextTurnAlert();
        } else {
          const int cargoType = alert.targetUnitIndex;
          int dumpedTons = 100;
          if (alert.colonyIndex >= 0 &&
              alert.colonyIndex <
                  static_cast<int>(gameState().getColonies().size())) {
            auto &col = gameState().getColonies()[alert.colonyIndex];
            int available = col.stock[cargoType];
            dumpedTons = std::min(100, available > 0 ? available : 100);
            col.stock[cargoType] = std::max<int16_t>(
                0, static_cast<int16_t>(col.stock[cargoType] - dumpedTons));
          }
          gameState().setCargoBoycotted(
              nation, static_cast<Colonize::CargoType>(cargoType), true);

          if (getSoundManager()) {
            getSoundManager()->playSound(
                Colonize::SoundId::GoodsBoycottTeaParty);
          }

          DialogSpec teaSpec;
          teaSpec.name = "TEAPARTY";
          teaSpec.width = 220;
          teaSpec.lines = {
              "{" + alert.placeholderString3 +
              " Party}!  Sons of Liberty throw {" + std::to_string(dumpedTons) +
              "} tons of " + alert.placeholderString0 + " into the sea at " +
              alert.placeholderString1 +
              "!  Colonists refuse to pay new tax.  Parliament announces "
              "boycott of " +
              alert.placeholderString0 + ".  " + alert.placeholderString0 +
              " cannot be traded in " + alert.placeholderString2 +
              " until boycott is lifted."};
          DialogSpec::Option okOpt;
          okOpt.text = "~OK";
          teaSpec.options.push_back(okOpt);
          teaSpec.optionActivatedCallback = [this](Dialog &, int) {
            closeActiveDialog();
            processNextTurnAlert();
          };

          _activeDialog = getDialogManager()
                              ? getDialogManager()->createDialog(teaSpec)
                              : nullptr;
          if (!_activeDialog) {
            _activeDialog = std::make_unique<Dialog>(teaSpec);
          }
          _mapViewport.markMapDirty();
        }
      };

      dlg =
          getDialogManager() ? getDialogManager()->createDialog(spec) : nullptr;
      if (!dlg) {
        dlg = std::make_unique<Dialog>(spec);
      }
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
          _activeDialog = std::move(confirmDlg);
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
      DialogSpec spec;
      spec.name = "FREEDOM";
      spec.width = 220;
      if (getGameData() && getGameData()->hasGameEntry("FREEDOM")) {
        const auto *entry = getGameData()->getGameEntry("FREEDOM");
        std::unordered_map<std::string, std::string> replacements = {
            {"%STRING0", alert.placeholderString0},
            {"%STRING1", alert.placeholderString1}};
        for (const auto &line : entry->lines) {
          std::string t = line.getPlainText();
          if (!t.empty() && t[0] != ';') {
            for (const auto &[k, v] : replacements) {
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
        spec.lines = {alert.placeholderString1 +
                      " Founding Fathers announce that {" +
                      alert.placeholderString0 +
                      "} has joined the Continental Congress!"};
      }
      DialogSpec::Option okOpt;
      okOpt.text = "~OK";
      spec.options.push_back(okOpt);
      spec.optionActivatedCallback = [this](Dialog &, int) {
        closeActiveDialog();
        processNextTurnAlert();
      };
      dlg =
          getDialogManager() ? getDialogManager()->createDialog(spec) : nullptr;
      if (!dlg) {
        dlg = std::make_unique<Dialog>(spec);
      }
    } else if (alert.kind == TurnAlertKind::RevolutionVictory) {
      dlg = getDialogManager() ? getDialogManager()->createDialog("WINNING")
                               : nullptr;
      if (dlg) {
        dlg->setPlaceholder("%STRING0", alert.placeholderString0);
        dlg->setPlaceholder("%STRING1", alert.placeholderString1);
        dlg->setOptionActivatedCallback([this](Dialog &, int) {
          closeActiveDialog();
          // Push ClosingCelebrationScreen
          pushScreen(std::make_unique<ClosingCelebrationScreen>([this]() {
            // After celebration, calculate score and show EXPLOITS
            const auto nat = gameState().getHumanNation();
            const int score =
                getGameData()
                    ? gameState().calculateFinalScore(nat, *getGameData())
                    : 100;
            const int rankIdx = gameState().calculateEpitaphRank(score);
            std::string rankTitle =
                "A Prestigious Award, %STRING0 Medal of Honor";
            if (getDialogManager()) {
              if (const auto *scoreEntry =
                      getDialogManager()->getEntry("SCORE")) {
                if (rankIdx >= 0 &&
                    rankIdx < static_cast<int>(scoreEntry->lines.size())) {
                  rankTitle = scoreEntry->lines[rankIdx].getFormattedText();
                }
              }
            }
            const std::string leader =
                gameState().getPlayer(static_cast<int>(nat)).name;
            size_t pos = 0;
            while ((pos = rankTitle.find("%STRING0", pos)) !=
                   std::string::npos) {
              rankTitle.replace(pos, 8, leader);
              pos += leader.length();
            }

            auto expDlg = getDialogManager()
                              ? getDialogManager()->createDialog("EXPLOITS")
                              : nullptr;
            if (expDlg) {
              expDlg->setPlaceholder("%NUMBER0%", std::to_string(score) + "%");
              expDlg->setPlaceholder("%NUMBER0", std::to_string(score));
              expDlg->setPlaceholder(
                  "%STRING0",
                  gameState().getPlayer(static_cast<int>(nat)).country);
              expDlg->addLine("");
              expDlg->addLine(rankTitle);
              expDlg->setOptionActivatedCallback([this](Dialog &, int) {
                closeActiveDialog();
                auto scoredDlg =
                    getDialogManager()
                        ? getDialogManager()->createDialog("SCORED")
                        : nullptr;
                if (scoredDlg) {
                  scoredDlg->setOptionActivatedCallback(
                      [this](Dialog &, int opt) {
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
      if (alert.placeholderNumber0 > 0 ||
          alert.kind == TurnAlertKind::FoodDepleting ||
          alert.kind == TurnAlertKind::WarehouseExceeded ||
          alert.kind == TurnAlertKind::NeedTools ||
          alert.kind == TurnAlertKind::CargoReady ||
          alert.kind == TurnAlertKind::NoMoreWagons) {
        dlg->setPlaceholder("%NUMBER0",
                            std::to_string(alert.placeholderNumber0));
        dlg->setPlaceholder("%NUMBER0%",
                            std::to_string(alert.placeholderNumber0) + "%");
        dlg->setPlaceholder("%NUMBER0$",
                            std::to_string(alert.placeholderNumber0));
      }
      if (alert.placeholderNumber1 > 0 ||
          alert.kind == TurnAlertKind::NeedTools) {
        dlg->setPlaceholder("%NUMBER1",
                            std::to_string(alert.placeholderNumber1));
        dlg->setPlaceholder("%NUMBER1%",
                            std::to_string(alert.placeholderNumber1) + "%");
      }
      if (alert.placeholderNumber2 > 0) {
        dlg->setPlaceholder("%NUMBER2",
                            std::to_string(alert.placeholderNumber2));
        dlg->setPlaceholder("%NUMBER2%",
                            std::to_string(alert.placeholderNumber2) + "%");
      }
      _activeDialog = std::move(dlg);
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

} // namespace Viceroy
