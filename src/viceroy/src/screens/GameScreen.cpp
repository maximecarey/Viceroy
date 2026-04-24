#include "screens/GameScreen.h"

#include "screens/StubScreen.h"

#include <algorithm>
#include <iostream>

namespace Viceroy {

GameScreen::GameScreen(std::unique_ptr<GameState> gameState)
    : _gameState(std::move(gameState))
{
}

void GameScreen::onEnter() {
    std::cout << "Entering game screen" << std::endl;
    
    if (_gameState) {
        std::cout << "  Turn: " << _gameState->getTurn() << std::endl;
        std::cout << "  Year: " << _gameState->getYear() << std::endl;
        std::cout << "  Season: " << (_gameState->isAutumn() ? "Autumn" : "Spring") << std::endl;
    }
    
    // Use wood tile background for now
    setBackgroundTiledSprite("WOODTILE.SS", 0);

    if (auto* menuText = getMenuText()) {
        _menu.initialize(*menuText);
    }

    if (_gameState) {
        _selectedTileX = _gameState->getViewportX();
        _selectedTileY = _gameState->getViewportY();
    }

    updateMenuItemState();
}

void GameScreen::onExit() {
    std::cout << "Exiting game screen" << std::endl;
}

ScreenResult GameScreen::handleEvent(const SDL_Event& event) {
    if (_activeDialog && getDialogRenderer()) {
        if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
            auto optionIndex = getDialogRenderer()->getOptionIndexAtPoint(*_activeDialog, event.button.x, event.button.y);
            _activeDialog->setSelectedIndex(optionIndex.has_value() ? *optionIndex : -1);
            return ScreenResult::Continue;
        }

        if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
            auto optionIndex = getDialogRenderer()->getOptionIndexAtPoint(*_activeDialog, event.button.x, event.button.y);
            if (optionIndex.has_value()) {
                _activeDialog->activateOption(*optionIndex);
            }
            _activeDialog.reset();
            return ScreenResult::Continue;
        }

        if (event.type == SDL_KEYDOWN) {
            switch (event.key.keysym.sym) {
                case SDLK_ESCAPE:
                case SDLK_RETURN:
                case SDLK_KP_ENTER:
                    _activeDialog.reset();
                    return ScreenResult::Continue;
                case SDLK_UP:
                    _activeDialog->selectPrevious();
                    return ScreenResult::Continue;
                case SDLK_DOWN:
                    _activeDialog->selectNext();
                    return ScreenResult::Continue;
                default:
                    break;
            }
        }

        return ScreenResult::Continue;
    }

    auto menuResult = _menu.handleEvent(*this, event);
    if (menuResult.action.has_value()) {
        dispatchAction(*menuResult.action);
        updateMenuItemState();
    }
    if (menuResult.consumed) {
        return ScreenResult::Continue;
    }

    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT && isLocalTurn()) {
        _selectedTileX = event.button.x;
        _selectedTileY = event.button.y;
        return ScreenResult::Continue;
    }

    if (event.type != SDL_KEYDOWN) {
        return ScreenResult::Continue;
    }

    switch (event.key.keysym.sym) {
        case SDLK_ESCAPE:
            return ScreenResult::PopScreen;
        case SDLK_f:
            dispatchAction(ActionId::FocusNextMovableUnit);
            break;
        default:
            break;
    }

    updateMenuItemState();
    return ScreenResult::Continue;
}

ScreenResult GameScreen::update(float deltaTime) {
    // TODO: Game logic updates
    return ScreenResult::Continue;
}

void GameScreen::render(SDL_Renderer* renderer) {
    // Render background
    Screen::render(renderer);

    drawText(renderer, "Game screen placeholder", 6, 20, SDL_Color{204, 148, 52, 255});
    drawText(renderer, _showHiddenTerrain ? "Hidden terrain: on" : "Hidden terrain: off", 6, 34, SDL_Color{84, 148, 52, 255});

    _menu.render(*this, renderer);

    if (_activeDialog && getDialogRenderer()) {
        getDialogRenderer()->renderDialog(*_activeDialog);
    }
}

bool GameScreen::isLocalTurn() const {
    return true;
}

SDL_Point GameScreen::getFocusTile() const {
    return SDL_Point{_selectedTileX, _selectedTileY};
}

void GameScreen::openDialogByName(const std::string& dialogName) {
    if (!getDialogManager()) {
        return;
    }

    _activeDialog = getDialogManager()->createDialog(dialogName);
    if (_activeDialog) {
        _activeDialog->useSmallFont(false);
    }
}

void GameScreen::pushStubScreen(const std::string& title) {
    pushScreen(std::make_unique<StubScreen>(title));
}

void GameScreen::dispatchAction(ActionId action) {
    switch (action) {
        case ActionId::OpenGameOptionsDialog: openDialogByName("GAMEOPTIONS"); break;
        case ActionId::OpenColonyReportOptionsDialog: openDialogByName("COLONYOPTIONS"); break;
        case ActionId::OpenSoundOptionsDialog: openDialogByName("SOUNDOPTIONS"); break;
        case ActionId::OpenPickMusicDialog: openDialogByName("PICKMUSIC"); break;
        case ActionId::OpenSaveGameDialog: openDialogByName("SAVEGAME"); break;
        case ActionId::OpenLoadGameDialog: openDialogByName("LOADGAME"); break;
        case ActionId::DeclareIndependence: openDialogByName("DECLARE"); break;
        case ActionId::OpenRetireDialog: openDialogByName("RETIRE"); break;
        case ActionId::OpenExitToDosDialog: openDialogByName("DOS"); break;
        case ActionId::OpenFindColonyDialog: openDialogByName("FINDCITY"); break;
        case ActionId::OpenBuildColonyDialog: openDialogByName("COLONY"); break;
        case ActionId::OpenSailToPortDialog: openDialogByName("SAILPORT"); break;
        case ActionId::OpenTravelPlaceDialog: openDialogByName("TRAVELPLACE"); break;
        case ActionId::OpenTradeStartDialog: openDialogByName("TRADESTART"); break;
        case ActionId::OpenTradeSelectDialog: openDialogByName("TRADESELECT"); break;
        case ActionId::OpenTradeDeleteDialog: openDialogByName("TRADEDELETE"); break;
        case ActionId::OpenSureDisbandDialog: openDialogByName("SUREDISBAND"); break;
        case ActionId::ZoomIn:
            if (_gameState) {
                _gameState->setZoomLevel(std::min(_gameState->getZoomLevel() + 1, 3));
            }
            break;
        case ActionId::ZoomOut:
            if (_gameState) {
                _gameState->setZoomLevel(std::max(_gameState->getZoomLevel() - 1, 0));
            }
            break;
        case ActionId::SetZoom120x96:
            if (_gameState) _gameState->setZoomLevel(3);
            break;
        case ActionId::SetZoom60x48:
            if (_gameState) _gameState->setZoomLevel(2);
            break;
        case ActionId::SetZoom30x24:
            if (_gameState) _gameState->setZoomLevel(1);
            break;
        case ActionId::SetZoom15x12:
            if (_gameState) _gameState->setZoomLevel(0);
            break;
        case ActionId::ToggleHiddenTerrain:
            _showHiddenTerrain = !_showHiddenTerrain;
            break;
        case ActionId::CenterView:
            if (_gameState) {
                _gameState->setViewport(_selectedTileX, _selectedTileY);
            }
            break;
        case ActionId::FocusNextMovableUnit:
            std::cout << "Focus next movable unit" << std::endl;
            break;
        case ActionId::ViewPieces:
            std::cout << "View pieces" << std::endl;
            break;
        case ActionId::OpenEuropeScreen: pushStubScreen("Europe"); break;
        case ActionId::OpenTerrainInfoScreen: pushStubScreen("Terrain Information"); break;
        case ActionId::OpenReligiousAdviserScreen: pushStubScreen("Religious Adviser"); break;
        case ActionId::OpenCongressScreen: pushStubScreen("Continental Congress"); break;
        case ActionId::OpenLaborAdviserScreen: pushStubScreen("Labor Adviser"); break;
        case ActionId::OpenEconomicAdviserScreen: pushStubScreen("Economic Adviser"); break;
        case ActionId::OpenColonyAdviserScreen: pushStubScreen("Colony Adviser"); break;
        case ActionId::OpenNavalAdviserScreen: pushStubScreen("Naval Adviser"); break;
        case ActionId::OpenForeignAffairsScreen: pushStubScreen("Foreign Affairs Adviser"); break;
        case ActionId::OpenIndianAdviserScreen: pushStubScreen("Indian Adviser"); break;
        case ActionId::OpenScoreScreen: pushStubScreen("Colonization Score"); break;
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
            if (_gameState) {
                _gameState->advanceTurn();
            }
            break;
        default:
            std::cout << "Action not yet implemented: " << static_cast<int>(action) << std::endl;
            break;
    }
}

void GameScreen::updateMenuItemState() {
}

} // namespace Viceroy
