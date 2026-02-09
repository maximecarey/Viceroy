#include "NewGameScreen.h"
#include "GameScreen.h"
#include "GameState.h"
#include "AssetManager.h"
#include "DialogRenderer.h"
#include <iostream>

namespace Viceroy {

// ============================================================================
// DifficultySubScreen
// ============================================================================

void DifficultySubScreen::onEnter() {
    if (_dialogManager) {
        _dialog = _dialogManager->createDialog("DIFFICULTY");
    }
}

SubScreenResult DifficultySubScreen::handleEvent(const SDL_Event& event) {
    if (event.type != SDL_KEYDOWN || !_dialog) {
        return SubScreenResult::Continue;
    }
    
    SDL_Keycode key = event.key.keysym.sym;
    
    switch (key) {
        case SDLK_UP:
            _dialog->selectPrevious();
            break;
        case SDLK_DOWN:
            _dialog->selectNext();
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            _selectedDifficulty = static_cast<Colonize::Difficulty>(_dialog->getSelectedIndex());
            return SubScreenResult::Complete;
        case SDLK_ESCAPE:
            return SubScreenResult::Cancel;
        default:
            // Check for hotkey (1-5 for difficulty levels)
            if (key >= SDLK_1 && key <= SDLK_5) {
                int index = key - SDLK_1;
                _dialog->setSelectedIndex(index);
                _selectedDifficulty = static_cast<Colonize::Difficulty>(index);
                return SubScreenResult::Complete;
            }
            break;
    }
    
    return SubScreenResult::Continue;
}

void DifficultySubScreen::render(SDL_Renderer* renderer) {
    if (_dialog && _dialogRenderer) {
        _dialogRenderer->renderDialog(*_dialog);
    }
}

// ============================================================================
// NationSubScreen
// ============================================================================

constexpr const char* NationSubScreen::FLAG_FILES[];

void NationSubScreen::onEnter() {
    if (_dialogManager) {
        _dialog = _dialogManager->createDialog("PICKNATION");
    }
    
    // Pre-load flag sprites
    if (_assetManager) {
        for (int i = 0; i < 4; i++) {
            _flagSprites[i] = _assetManager->loadSpriteSheet(FLAG_FILES[i]);
        }
    }
}

SubScreenResult NationSubScreen::handleEvent(const SDL_Event& event) {
    if (event.type != SDL_KEYDOWN || !_dialog) {
        return SubScreenResult::Continue;
    }
    
    SDL_Keycode key = event.key.keysym.sym;
    
    switch (key) {
        case SDLK_UP:
            _dialog->selectPrevious();
            break;
        case SDLK_DOWN:
            _dialog->selectNext();
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            _selectedNation = static_cast<Colonize::Nation>(_dialog->getSelectedIndex());
            return SubScreenResult::Complete;
        case SDLK_ESCAPE:
            return SubScreenResult::Cancel;
        default:
            // Check for hotkey
            if (key >= SDLK_a && key <= SDLK_z) {
                char c = static_cast<char>(key);
                if (_dialog->handleHotkey(c)) {
                    _selectedNation = static_cast<Colonize::Nation>(_dialog->getSelectedIndex());
                    return SubScreenResult::Complete;
                }
            }
            break;
    }
    
    return SubScreenResult::Continue;
}

void NationSubScreen::render(SDL_Renderer* renderer) {
    // Render the dialog
    if (_dialog && _dialogRenderer) {
        _dialogRenderer->renderDialog(*_dialog);
    }
    
    // Render the flag for currently selected nation
    if (_dialog) {
        int selectedIndex = _dialog->getSelectedIndex();
        if (selectedIndex >= 0 && selectedIndex < 4 && _flagSprites[selectedIndex]) {
            SDL_Texture* flagTexture = _flagSprites[selectedIndex]->getSprite(0);
            if (flagTexture) {
                // Get flag dimensions
                int flagW, flagH;
                SDL_QueryTexture(flagTexture, nullptr, nullptr, &flagW, &flagH);
                
                // Get screen dimensions for scaling
                int screenW, screenH;
                SDL_GetRendererOutputSize(renderer, &screenW, &screenH);
                
                // Scale flag (original 320x200 -> current resolution)
                float scaleX = static_cast<float>(screenW) / 320.0f;
                float scaleY = static_cast<float>(screenH) / 200.0f;
                
                // Position flag on the right side of the screen
                // Original position approximately x=200, y=40
                SDL_Rect dst;
                dst.w = static_cast<int>(flagW * scaleX);
                dst.h = static_cast<int>(flagH * scaleY);
                dst.x = static_cast<int>(200 * scaleX);
                dst.y = static_cast<int>(40 * scaleY);
                
                SDL_RenderCopy(renderer, flagTexture, nullptr, &dst);
            }
        }
    }
}

// ============================================================================
// LeaderNameSubScreen
// ============================================================================

const char* LeaderNameSubScreen::getDefaultLeaderName(Colonize::Nation nation) {
    switch (nation) {
        case Colonize::Nation::English: return "Walter Raleigh";
        case Colonize::Nation::French: return "Jacques Cartier";
        case Colonize::Nation::Spanish: return "Christopher Columbus";
        case Colonize::Nation::Dutch: return "Michiel De Ruyter";
        default: return "Unknown";
    }
}

void LeaderNameSubScreen::onEnter() {
    if (_dialogManager) {
        _dialog = _dialogManager->createDialog("LEADERNAME");
        if (_dialog) {
            // Pre-fill with default leader name for the selected nation
            _leaderName = getDefaultLeaderName(_nation);
            _dialog->setInputText(_leaderName);
        }
    }
}

SubScreenResult LeaderNameSubScreen::handleEvent(const SDL_Event& event) {
    if (!_dialog) {
        return SubScreenResult::Continue;
    }
    
    if (event.type == SDL_TEXTINPUT) {
        // Append each character from the text input
        for (const char* c = event.text.text; *c; ++c) {
            _dialog->appendInputChar(*c);
        }
        _leaderName = _dialog->getInputText();
        return SubScreenResult::Continue;
    }
    
    if (event.type != SDL_KEYDOWN) {
        return SubScreenResult::Continue;
    }
    
    SDL_Keycode key = event.key.keysym.sym;
    
    switch (key) {
        case SDLK_BACKSPACE:
            _dialog->backspaceInput();
            _leaderName = _dialog->getInputText();
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            _leaderName = _dialog->getInputText();
            if (_leaderName.empty()) {
                _leaderName = getDefaultLeaderName(_nation);
            }
            return SubScreenResult::Complete;
        case SDLK_ESCAPE:
            return SubScreenResult::Cancel;
        default:
            break;
    }
    
    return SubScreenResult::Continue;
}

void LeaderNameSubScreen::render(SDL_Renderer* renderer) {
    if (_dialog && _dialogRenderer) {
        _dialogRenderer->renderDialog(*_dialog);
    }
}

// ============================================================================
// CustomizeSubScreen (stub)
// ============================================================================

void CustomizeSubScreen::onEnter() {
    // TODO: Create custom UI for map generation parameters
    // For now, just use default params
    _params = MapGenParams{};
}

SubScreenResult CustomizeSubScreen::handleEvent(const SDL_Event& event) {
    if (event.type != SDL_KEYDOWN) {
        return SubScreenResult::Continue;
    }
    
    SDL_Keycode key = event.key.keysym.sym;
    
    switch (key) {
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            // Accept default params for now
            return SubScreenResult::Complete;
        case SDLK_ESCAPE:
            return SubScreenResult::Cancel;
        default:
            break;
    }
    
    return SubScreenResult::Continue;
}

void CustomizeSubScreen::render(SDL_Renderer* renderer) {
    // TODO: Render customize UI
    // For now, just show a placeholder message
}

// ============================================================================
// NewGameScreen
// ============================================================================

NewGameScreen::NewGameScreen(NewGameType gameType)
    : _gameType(gameType)
    , _phase(Phase::SelectDifficulty)
{
}

void NewGameScreen::onEnter() {
    _phase = getFirstPhase();
    createSubScreenForPhase();
}

void NewGameScreen::onExit() {
    _currentSubScreen.reset();
}

NewGameScreen::Phase NewGameScreen::getFirstPhase() const {
    if (_gameType == NewGameType::CustomWorld) {
        return Phase::Customize;
    }
    return Phase::SelectDifficulty;
}

NewGameScreen::Phase NewGameScreen::getNextPhase(Phase current) const {
    switch (current) {
        case Phase::Customize:
            return Phase::SelectDifficulty;
        case Phase::SelectDifficulty:
            return Phase::SelectNation;
        case Phase::SelectNation:
            return Phase::EnterName;
        case Phase::EnterName:
            return Phase::Done;
        case Phase::Done:
            return Phase::Done;
    }
    return Phase::Done;
}

const char* NewGameScreen::getBackgroundForPhase() const {
    switch (_phase) {
        case Phase::Customize:
            return "CUSTOMIZ.PIK";
        case Phase::SelectDifficulty:
            return "DIFFICUL.PIK";
        case Phase::SelectNation:
            return "NATIONS.PIK";
        case Phase::EnterName:
            return "WOODPANL.PIK"; 
        default:
            return nullptr;
    }
}

void NewGameScreen::createSubScreenForPhase() {
    _currentSubScreen.reset();
    
    const char* background = getBackgroundForPhase();
    if (background) {
        setBackgroundPicture(background);
    }
    
    switch (_phase) {
        case Phase::Customize: {
            auto subScreen = std::make_unique<CustomizeSubScreen>();
            subScreen->setResources(_assetManager, _dialogManager, _dialogRenderer);
            subScreen->onEnter();
            _currentSubScreen = std::move(subScreen);
            break;
        }
        case Phase::SelectDifficulty: {
            auto subScreen = std::make_unique<DifficultySubScreen>();
            subScreen->setResources(_assetManager, _dialogManager, _dialogRenderer);
            subScreen->onEnter();
            _currentSubScreen = std::move(subScreen);
            break;
        }
        case Phase::SelectNation: {
            auto subScreen = std::make_unique<NationSubScreen>();
            subScreen->setResources(_assetManager, _dialogManager, _dialogRenderer);
            subScreen->onEnter();
            _currentSubScreen = std::move(subScreen);
            break;
        }
        case Phase::EnterName: {
            auto subScreen = std::make_unique<LeaderNameSubScreen>();
            subScreen->setNation(_nation);
            subScreen->setResources(_assetManager, _dialogManager, _dialogRenderer);
            subScreen->onEnter();
            _currentSubScreen = std::move(subScreen);
            break;
        }
        case Phase::Done:
            break;
    }
}

void NewGameScreen::advancePhase() {
    // Collect result from current sub-screen
    switch (_phase) {
        case Phase::Customize:
            if (auto* customize = dynamic_cast<CustomizeSubScreen*>(_currentSubScreen.get())) {
                _mapGenParams = customize->getResult();
            }
            break;
        case Phase::SelectDifficulty:
            if (auto* difficulty = dynamic_cast<DifficultySubScreen*>(_currentSubScreen.get())) {
                _difficulty = difficulty->getResult();
            }
            break;
        case Phase::SelectNation:
            if (auto* nation = dynamic_cast<NationSubScreen*>(_currentSubScreen.get())) {
                _nation = nation->getResult();
            }
            break;
        case Phase::EnterName:
            if (auto* name = dynamic_cast<LeaderNameSubScreen*>(_currentSubScreen.get())) {
                _leaderName = name->getResult();
            }
            break;
        case Phase::Done:
            break;
    }
    
    // Move to next phase
    _phase = getNextPhase(_phase);
    
    if (_phase == Phase::Done) {
        completeSetup();
    } else {
        createSubScreenForPhase();
    }
}

void NewGameScreen::completeSetup() {
    std::cout << "Creating new game:" << std::endl;
    std::cout << "  Type: " << static_cast<int>(_gameType) << std::endl;
    std::cout << "  Difficulty: " << static_cast<int>(_difficulty) << std::endl;
    std::cout << "  Nation: " << static_cast<int>(_nation) << std::endl;
    std::cout << "  Leader: " << _leaderName << std::endl;
    
    // Create the game state
    auto gameState = GameState::createNewGame(_difficulty, _nation, _leaderName);
    
    // TODO: For America game type, load AMER2.MP instead of generating ocean map
    
    // Push the game screen - it takes ownership of the game state
    _pendingGameScreen = std::make_unique<GameScreen>(std::move(gameState));
}

ScreenResult NewGameScreen::handleEvent(const SDL_Event& event) {
    if (!_currentSubScreen) {
        return ScreenResult::PopScreen;
    }
    
    SubScreenResult result = _currentSubScreen->handleEvent(event);
    
    switch (result) {
        case SubScreenResult::Complete:
            advancePhase();
            if (_phase == Phase::Done && _pendingGameScreen) {
                // Replace this screen with the game screen
                if (_screenManager) {
                    _screenManager->replaceScreen(std::move(_pendingGameScreen));
                }
                return ScreenResult::Continue;
            }
            break;
        case SubScreenResult::Cancel:
            return ScreenResult::PopScreen;
        case SubScreenResult::Continue:
            break;
    }
    
    return ScreenResult::Continue;
}

void NewGameScreen::render(SDL_Renderer* renderer) {
    // Render background
    Screen::render(renderer);
    
    // Render current sub-screen
    if (_currentSubScreen) {
        _currentSubScreen->render(renderer);
    }
}

} // namespace Viceroy
