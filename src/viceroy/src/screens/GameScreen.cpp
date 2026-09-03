#include "screens/GameScreen.h"

#include "screens/EuropeScreen.h"
#include "screens/StaticBackgroundScreen.h"
#include "screens/StubScreen.h"

#include <cassert>
#include <cmath>
#include <iostream>

namespace Viceroy {

GameScreen::GameScreen(std::unique_ptr<GameState> gameState)
    : _gameState(std::move(gameState))
{
    assert(_gameState && "GameScreen requires a valid GameState");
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

    _mapViewport.bindGameState(gameState());
    _mapViewport.setAssetsPath(getAssetsPath());
    _mapViewport.initialize();
    _miniMap.bindGameState(gameState());
    registerDialogCallbacks();

    updateMenuItemState();
}

void GameScreen::onExit() {
    _miniMap.cancelDrag();
    unregisterDialogCallbacks();
    closeActiveDialog();
    std::cout << "Exiting game screen" << std::endl;
}

ScreenResult GameScreen::handleEvent(const SDL_Event& event) {

    if (_activeDialog && getDialogRenderer()) {
        if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
            auto optionIndex = getDialogRenderer()->getOptionIndexAtPoint(*_activeDialog, event.button.x, event.button.y);
            if (optionIndex.has_value()) {
                _activeDialog->setSelectedIndex(*optionIndex);
            }
            return ScreenResult::Continue;
        }

        if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
            if (_activeDialog->getOptions().empty()) {
                closeActiveDialog();
                return ScreenResult::Continue;
            }

            auto optionIndex = getDialogRenderer()->getOptionIndexAtPoint(*_activeDialog, event.button.x, event.button.y);
            if (optionIndex.has_value()) {
                Dialog* currentDialogPtr = _activeDialog.get();
                _activeDialog->activateOption(*optionIndex);
                if (_activeDialog && _activeDialog.get() == currentDialogPtr && !isPersistentOptionsDialog(*_activeDialog)) {
                    closeActiveDialog();
                }
            } else if (!getDialogRenderer()->isPointInDialog(*_activeDialog, event.button.x, event.button.y)) {
                closeActiveDialog();
            }
            return ScreenResult::Continue;
        }

        if (event.type == SDL_KEYDOWN) {
            switch (event.key.keysym.sym) {
                case SDLK_ESCAPE:
                    closeActiveDialog();
                    return ScreenResult::Continue;
                case SDLK_RETURN:
                case SDLK_KP_ENTER:
                case SDLK_SPACE:
                    if (_activeDialog->isCheckbox()) {
                        _activeDialog->activateSelectedOption();
                        return ScreenResult::Continue;
                    }
                    if (!_activeDialog->getOptions().empty()) {
                        Dialog* currentDialogPtr = _activeDialog.get();
                        if (_activeDialog->activateSelectedOption()) {
                            if (_activeDialog && _activeDialog.get() == currentDialogPtr && !isPersistentOptionsDialog(*_activeDialog)) {
                                closeActiveDialog();
                            }
                            return ScreenResult::Continue;
                        }
                    }
                    closeActiveDialog();
                    return ScreenResult::Continue;
                case SDLK_UP:
                    _activeDialog->selectPrevious();
                    return ScreenResult::Continue;
                case SDLK_DOWN:
                    _activeDialog->selectNext();
                    return ScreenResult::Continue;
                default:
                    if (_activeDialog->isCheckbox() &&
                        event.key.keysym.sym >= SDLK_a && event.key.keysym.sym <= SDLK_z) {
                        char key = static_cast<char>('a' + (event.key.keysym.sym - SDLK_a));
                        _activeDialog->handleHotkey(key);
                        return ScreenResult::Continue;
                    }
                    break;
            }
        }

        return ScreenResult::Continue;
    }

    auto menuResult = _menu.handleEvent(*this, event);
    if (menuResult.action.has_value()) {
        dispatch(Action::fromMenu(*menuResult.action));
        updateMenuItemState();
    }
    if (menuResult.consumed) {
        return ScreenResult::Continue;
    }

    if (isLocalTurn() && _miniMap.handleEvent(event, getScaleX(), getScaleY(), _mapViewport)) {
        return ScreenResult::Continue;
    }

    if (event.type == SDL_MOUSEMOTION) {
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
        if (event.button.button == SDL_BUTTON_LEFT) {
            _mapViewport.handleMouseClick(event.button.x, event.button.y);
            return ScreenResult::Continue;
        }
        if (event.button.button == SDL_BUTTON_RIGHT) {
            _mapViewport.handleRightClick(event.button.x, event.button.y);
            return ScreenResult::Continue;
        }
    }

    if (event.type != SDL_KEYDOWN) {
        return ScreenResult::Continue;
    }

    switch (event.key.keysym.sym) {
        case SDLK_ESCAPE:
            openExitToDosDialog();
        case SDLK_a:
            _mapViewport.nudgeScroll(-32, 0);
            break;
        case SDLK_RIGHT:
        case SDLK_d:
            _mapViewport.nudgeScroll(32, 0);
            break;
        case SDLK_UP:
        case SDLK_w:
            _mapViewport.nudgeScroll(0, -32);
            break;
        case SDLK_DOWN:
        case SDLK_s:
            _mapViewport.nudgeScroll(0, 32);
            break;
        case SDLK_f:
            dispatch(Action::fromShortcut(ActionId::FocusNextMovableUnit));
            break;
        case SDLK_F1:
            openRuntimeToolsDialog();
            break;
        default:
            break;
    }

    updateMenuItemState();
    return ScreenResult::Continue;
}

ScreenResult GameScreen::update(float deltaTime) {
    if (_activeDialog || _menu.isOpen()) {
        return ScreenResult::Continue;
    }

    _mapViewport.updateAutoScroll(deltaTime);

    return ScreenResult::Continue;
}

void GameScreen::render(SDL_Renderer* renderer) {
    Screen::render(renderer);

    int screenWidth = 320;
    int screenHeight = 200;
    getScreenSize(screenWidth, screenHeight);
    const float scaleX = getScaleX();
    const float scaleY = getScaleY();
    const SDL_Rect viewportRect = _mapViewport.getViewportRect(screenWidth, screenHeight);

    if (getAssetManager()) {
        _mapViewport.render(renderer, *getAssetManager(), getFontManager().get());
    }

    SDL_Rect dividerRect{
        static_cast<int>(std::lround(240.0f * scaleX)),
        viewportRect.y,
        std::max(1, static_cast<int>(std::lround(scaleX))),
        std::max(1, screenHeight - viewportRect.y)
    };
    drawFilledRect(dividerRect, getColor(PaletteIndex::Black), false);

    // Render Mini-Map widget on the right sidebar (virtual 251,8 to 308,48)
    _miniMap.render(renderer, scaleX, scaleY, _mapViewport);

    const SDL_Color headerColor = getColor(PaletteIndex::GoldEmphasis);
    const SDL_Color valueColor = getColor(PaletteIndex::TextGreen);

    auto drawPanelText = [&](const std::string& text, int virtualX, int virtualY, SDL_Color color) {
        drawText(text, static_cast<int>(virtualX * scaleX), static_cast<int>(virtualY * scaleY), color, FontType::Tiny);
    };

    drawPanelText("Turn", 247, 54, headerColor);
    drawPanelText(std::to_string(gameState().getTurn()), 247, 64, valueColor);
    drawPanelText("Year", 247, 78, headerColor);
    drawPanelText(std::to_string(gameState().getYear()), 247, 88, valueColor);
    drawPanelText(gameState().isAutumn() ? "Autumn" : "Spring", 247, 98, valueColor);
    drawPanelText("Zoom", 247, 116, headerColor);
    drawPanelText(std::to_string(15 << gameState().getZoomLevel()) + "x" + std::to_string(12 << gameState().getZoomLevel()), 247, 126, valueColor);
    const SDL_Point selectedTile = _mapViewport.getSelectedTile();
    drawPanelText("Tile", 247, 144, headerColor);
    drawPanelText(std::to_string(selectedTile.x) + "," + std::to_string(selectedTile.y), 247, 154, valueColor);
    drawPanelText(_mapViewport.isShowingHiddenTerrain() ? "Hidden: on" : "Hidden: off", 247, 172, valueColor);

    _menu.render(*this, renderer);

    if (_activeDialog && getDialogRenderer()) {
        getDialogRenderer()->renderDialog(*_activeDialog);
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
        case ActionId::FocusNextMovableUnit:
            std::cout << "Focus next movable unit" << std::endl;
            break;
        case ActionId::ViewPieces:
            std::cout << "View pieces" << std::endl;
            break;
        case ActionId::OpenEuropeScreen:
            pushScreen(std::make_unique<EuropeScreen>());
            break;
        case ActionId::OpenTerrainInfoScreen:
            pushScreen(std::make_unique<TerrainInfoScreen>());
            break;
        case ActionId::OpenReligiousAdviserScreen:
            pushScreen(std::make_unique<ReligiousAdviserScreen>());
            break;
        case ActionId::OpenCongressScreen:
            pushScreen(std::make_unique<CongressScreen>());
            break;
        case ActionId::OpenLaborAdviserScreen:
            pushScreen(std::make_unique<LaborAdviserScreen>());
            break;
        case ActionId::OpenEconomicAdviserScreen:
            pushScreen(std::make_unique<EconomicAdviserScreen>());
            break;
        case ActionId::OpenColonyAdviserScreen:
            pushScreen(std::make_unique<ColonyAdviserScreen>());
            break;
        case ActionId::OpenNavalAdviserScreen:
            pushScreen(std::make_unique<NavalAdviserScreen>());
            break;
        case ActionId::OpenForeignAffairsScreen:
            pushScreen(std::make_unique<ForeignAffairsScreen>());
            break;
        case ActionId::OpenIndianAdviserScreen:
            pushScreen(std::make_unique<IndianAdviserScreen>());
            break;
        case ActionId::OpenScoreScreen:
            pushScreen(std::make_unique<ScoreScreen>());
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
        case ActionId::OpenCargoPediaScreen: pushStubScreen("Cargo Types"); break;
        case ActionId::OpenUnitPediaScreen: pushStubScreen("Unit Types"); break;
        case ActionId::OpenTerrainPediaScreen: pushStubScreen("Terrain Types"); break;
        case ActionId::OpenSkillPediaScreen: pushStubScreen("Colonist Skills"); break;
        case ActionId::OpenBuildingPediaScreen: pushStubScreen("Colony Buildings"); break;
        case ActionId::OpenFatherPediaScreen: pushStubScreen("Founding Fathers"); break;
        case ActionId::OpenMiscPediaScreen: pushStubScreen("Miscellaneous"); break;
        case ActionId::OpenCompletePediaScreen: pushStubScreen("Complete Colonizopedia"); break;
        case ActionId::CheatRevealMap:
            std::cout << "Reveal map" << std::endl;
            break;
        case ActionId::EndTurn:
            gameState().advanceTurn();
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

} // namespace Viceroy
