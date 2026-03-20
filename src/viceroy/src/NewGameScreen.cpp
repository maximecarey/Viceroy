#include "NewGameScreen.h"
#include "GameScreen.h"
#include "GameState.h"
#include "AssetManager.h"
#include "DialogRenderer.h"
#include <iostream>
#include <algorithm>
#include <cctype>

namespace Viceroy {

// ============================================================================
// DifficultySubScreen
// ============================================================================

void DifficultySubScreen::onEnter() {
    if (getDialogManager()) {
        _dialog = getDialogManager()->createDialog("DIFFICULTY");
        _dialog->setSelectedIndex(static_cast<int>(0));
    } else {
        std::cerr << "DialogManager not set for DifficultySubScreen." << std::endl;
    }
}

SubScreenResult DifficultySubScreen::handleSubScreenEvent(const SDL_Event& event) {
    if (event.type != SDL_KEYDOWN || !_dialog) {
        return SubScreenResult::Continue;
    }
    
    SDL_Keycode key = event.key.keysym.sym;
    
    switch (key) {
        case SDLK_UP:
        case SDLK_LEFT:
            _dialog->selectPrevious();
            break;
        case SDLK_DOWN:
        case SDLK_RIGHT:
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
    // Background picture contains all graphics - just draw selection rectangle
    if (!_dialog) return;
    
    float scaleX, scaleY;
    getScaleFactors(renderer, scaleX, scaleY);
    
    // Draw title text
    SDL_Color textColor = {101, 147, 66, 255};  // Dark green color
    const std::string &choose = getLabelManager()->getLabel("MISC", 162);
    drawText(renderer, choose, 
             static_cast<int>(42 * scaleX), static_cast<int>(16 * scaleY),
             textColor, Viceroy::FontType::Normal, TextAlign::Left);
    const std::string &difficultyLevel = getLabelManager()->getLabel("MISC", 163);
    drawText(renderer, difficultyLevel, 
             static_cast<int>(25 * scaleX), static_cast<int>(32 * scaleY),
             textColor, Viceroy::FontType::Normal, TextAlign::Left);

    const std::string &clickHere = "(" + getLabelManager()->getLabel("MISC", 161) + ")";
    drawText(renderer, clickHere, 
             static_cast<int>(14 * scaleX), static_cast<int>(81 * scaleY),
             textColor, Viceroy::FontType::Tiny, TextAlign::Left);
    
    int selectedIndex = _dialog->getSelectedIndex();
    
    // Selection rectangle positions for each difficulty (in original 320x200 coords)
    // These positions correspond to the difficulty options in DIFFICUL.PIK
    // TODO: Adjust these positions based on actual background layout
    static const SDL_Rect difficultyRects[5] = {
        {128, 7, 68, 91},   // Discoverer
        {233, 7, 68, 91},   // Explorer
        {24, 103, 68, 91},   // Conquistador
        {128, 103, 68, 91},  // Governor
        {233, 103, 68, 91}   // Viceroy
    };

    static const SDL_Color rectangleColors[5] = {
        {82, 178, 55, 255}, // Green for Discoverer
        {58, 138, 220, 255}, // Blue for Explorer
        {218, 186, 62, 255}, // Yellow for Conquistador
        {238, 121, 48, 255}, // Orange for Governor
        {220, 48, 34, 255}  // Red for Viceroy
    };

    const auto &options = _dialog->getOptions();
    
    if (selectedIndex >= 0 && selectedIndex < 5) {
        const SDL_Rect& orig = difficultyRects[selectedIndex];
        const SDL_Color& color = rectangleColors[selectedIndex];
        std::string difficultyName = options[selectedIndex].text + ":";
        std::transform(difficultyName.begin(), difficultyName.end(), difficultyName.begin(), ::toupper);
        const std::string& description = getLabelManager()->getLabel("MISC", 165 + selectedIndex);
        SDL_Rect scaled = {
            static_cast<int>(orig.x * scaleX),
            static_cast<int>(orig.y * scaleY),
            static_cast<int>(orig.w * scaleX),
            static_cast<int>(orig.h * scaleY)
        };
        
        // Draw selection rectangle (golden/yellow border)
        SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
        SDL_RenderDrawRect(renderer, &scaled);
        // Draw inner border for visibility
        scaled.x += 1; scaled.y += 1; scaled.w -= 2; scaled.h -= 2;
        SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
        SDL_RenderDrawRect(renderer, &scaled);
        drawText(renderer, difficultyName, 
            scaled.x + static_cast<int>(33 * scaleX), scaled.y + static_cast<int>(40 * scaleY),
            SDL_Color{0, 0, 0, 255}, Viceroy::FontType::Tiny, TextAlign::Center);        
        drawText(renderer, difficultyName, 
            scaled.x + static_cast<int>(32 * scaleX), scaled.y + static_cast<int>(40 * scaleY),
            color, Viceroy::FontType::Tiny, TextAlign::Center);
        drawText(renderer, description, 
            scaled.x + static_cast<int>(33 * scaleX), scaled.y + static_cast<int>(48 * scaleY),
            SDL_Color{0, 0, 0, 255}, Viceroy::FontType::Tiny, TextAlign::Center);        
        drawText(renderer, description, 
            scaled.x + static_cast<int>(32 * scaleX), scaled.y + static_cast<int>(48 * scaleY),
            color, Viceroy::FontType::Tiny, TextAlign::Center);
    }
}

// ============================================================================
// NationSubScreen
// ============================================================================

void NationSubScreen::onEnter() {
    if (getDialogManager()) {
        _dialog = getDialogManager()->createDialog("PICKNATION");
        _dialog->setSelectedIndex(static_cast<int>(0));
    }
}

SubScreenResult NationSubScreen::handleSubScreenEvent(const SDL_Event& event) {
    if (event.type != SDL_KEYDOWN || !_dialog) {
        return SubScreenResult::Continue;
    }
    
    SDL_Keycode key = event.key.keysym.sym;
    
    switch (key) {
        case SDLK_UP:
        case SDLK_LEFT:
            _dialog->selectPrevious();
            break;
        case SDLK_DOWN:
        case SDLK_RIGHT:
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
    // Background picture contains all graphics - just draw selection rectangle
    if (!_dialog) return;
    
    float scaleX, scaleY;
    getScaleFactors(renderer, scaleX, scaleY);
    
    int selectedIndex = _dialog->getSelectedIndex();
    
    // Selection rectangle positions for each nation (in original 320x200 coords)
    // These positions correspond to the nation options in NATIONS.PIK
    // TODO: Adjust these positions based on actual background layout
    static const SDL_Rect nationRects[4] = {
        {112, 13, 88, 83 },   // England
        {211, 13, 88, 83 },   // France
        {112, 104, 88, 83 },  // Spain
        {211, 104, 88, 83 }   // Netherlands
    };
    static const SDL_Color nationRectsColors[4] = {
        {227, 49, 34, 255},   // England - Red
        {58, 138, 220, 255},   // France - Blue
        {218, 186, 62, 255},  // Spain - Yellow
        {238, 121, 48, 255}   // Netherlands - Orange
    };
    
    const auto &options = _dialog->getOptions();
    if (selectedIndex >= 0 && selectedIndex < 4) {
        const SDL_Rect& orig = nationRects[selectedIndex];
        SDL_Rect scaled = {
            static_cast<int>(orig.x * scaleX),
            static_cast<int>(orig.y * scaleY),
            static_cast<int>(orig.w * scaleX),
            static_cast<int>(orig.h * scaleY)
        };
        const SDL_Color& color = nationRectsColors[selectedIndex];
        
        // Draw selection rectangle (golden/yellow border)
        SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
        SDL_RenderDrawRect(renderer, &scaled);
        // Draw inner border for visibility
        scaled.x += 1; scaled.y += 1; scaled.w -= 2; scaled.h -= 2;
        SDL_RenderDrawRect(renderer, &scaled);

        std::string nationName = options[selectedIndex].text + ":";
        const std::string &power = getLabelManager()->getLabel("MISC", 173 + selectedIndex);
        drawText(renderer, nationName, 
            static_cast<int>((orig.x + 45) * scaleX), static_cast<int>((orig.y+2) * scaleY),
            SDL_Color{0, 0, 0, 255}, Viceroy::FontType::Tiny, TextAlign::Center);    
        drawText(renderer, nationName, 
            static_cast<int>((orig.x + 44) * scaleX), static_cast<int>((orig.y+2) * scaleY),
            color, Viceroy::FontType::Tiny, TextAlign::Center);
    
        drawText(renderer, power,
            static_cast<int>((orig.x + 44) * scaleX), static_cast<int>((orig.y + 75) * scaleY),
            SDL_Color{0, 0, 0, 255}, Viceroy::FontType::Tiny, TextAlign::Center);   
        drawText(renderer, power,
            static_cast<int>((orig.x + 44) * scaleX), static_cast<int>((orig.y + 75) * scaleY),
            color, Viceroy::FontType::Tiny, TextAlign::Center);         
    }

    SDL_Color textColor = {101, 147, 66, 255};  // Dark green color

    const std::string &clickHere = "(" + getLabelManager()->getLabel("MISC", 161) + ")";
    drawText(renderer, clickHere, 
             static_cast<int>(8 * scaleX), static_cast<int>(181 * scaleY),
             textColor, Viceroy::FontType::Tiny, TextAlign::Left);

    const std::string &select = getLabelManager()->getLabel("MISC", 170);
    const std::string &europeanPower = getLabelManager()->getLabel("MISC", 171);

    drawText(renderer, select, 
             static_cast<int>(55 * scaleX), static_cast<int>(36 * scaleY),
             textColor, Viceroy::FontType::Normal, TextAlign::Center);

    drawText(renderer, europeanPower, 
             static_cast<int>(55 * scaleX), static_cast<int>(50 * scaleY),
             textColor, Viceroy::FontType::Normal, TextAlign::Center);
    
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
    if (getDialogManager()) {
        _dialog = getDialogManager()->createDialog("LEADERNAME");
        if (_dialog) {
            // Pre-fill with default leader name for the selected nation
            _leaderName = getDefaultLeaderName(_nation);
            _dialog->setInputText(_leaderName);
        }
    }
}

SubScreenResult LeaderNameSubScreen::handleSubScreenEvent(const SDL_Event& event) {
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
    if (_dialog && getDialogRenderer()) {
        getDialogRenderer()->renderDialog(*_dialog, false);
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

SubScreenResult CustomizeSubScreen::handleSubScreenEvent(const SDL_Event& event) {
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
    // Background picture (CUSTOMIZ.PIK) contains all graphics
    // TODO: Draw selection rectangles for customization options
    // For now, just show the background - options will be added later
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
    
    // Helper lambda to configure a SubScreen with all resources from parent
    auto configureSubScreen = [this](SetupSubScreen* subScreen) {
        subScreen->setAssetManager(_assetManager);
        subScreen->setDialogManager(_dialogManager);
        subScreen->setDialogRenderer(_dialogRenderer);
        subScreen->setLabelManager(_labelManager);
        subScreen->setTextCache(_textCache);
        subScreen->setFontManager(_fontManager);
        subScreen->setAssetsPath(_assetsPath);
    };
    
    switch (_phase) {
        case Phase::Customize: {
            auto subScreen = std::make_unique<CustomizeSubScreen>();
            configureSubScreen(subScreen.get());
            subScreen->onEnter();
            _currentSubScreen = std::move(subScreen);
            break;
        }
        case Phase::SelectDifficulty: {
            auto subScreen = std::make_unique<DifficultySubScreen>();
            configureSubScreen(subScreen.get());
            subScreen->onEnter();
            _currentSubScreen = std::move(subScreen);
            break;
        }
        case Phase::SelectNation: {
            auto subScreen = std::make_unique<NationSubScreen>();
            configureSubScreen(subScreen.get());
            subScreen->onEnter();
            _currentSubScreen = std::move(subScreen);
            break;
        }
        case Phase::EnterName: {
            auto subScreen = std::make_unique<LeaderNameSubScreen>();
            subScreen->setNation(_nation);
            configureSubScreen(subScreen.get());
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
    
    SubScreenResult result = _currentSubScreen->handleSubScreenEvent(event);
    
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
