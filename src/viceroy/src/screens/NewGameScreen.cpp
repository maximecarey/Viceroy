#include "screens/NewGameScreen.h"
#include "screens/GameScreen.h"
#include "GameState.h"
#include "AssetManager.h"
#include "DialogRenderer.h"
#include "RenderUtils.h"

#include "colonize/Map.h"

#include <iostream>
#include <algorithm>
#include <cctype>

namespace Viceroy {

namespace {

DialogSpec makeDifficultyFallbackSpec() {
    DialogSpec spec;
    spec.name = "DIFFICULTY";
    spec.options = {
        {"~D Discoverer"},
        {"~E Explorer"},
        {"~C Conquistador"},
        {"~G Governor"},
        {"~V Viceroy"},
    };
    spec.defaultOption = 1;
    return spec;
}

DialogSpec makeNationFallbackSpec() {
    DialogSpec spec;
    spec.name = "PICKNATION";
    spec.options = {
        {"~E English"},
        {"~F French"},
        {"~S Spanish"},
        {"~D Dutch"},
    };
    spec.defaultOption = 1;
    return spec;
}

DialogSpec makeLeaderNameFallbackSpec() {
    DialogSpec spec;
    spec.name = "LEADERNAME";
    spec.label = "Leader Name";
    spec.options = {
        {"______", "", std::nullopt, false, true, true},
    };
    spec.defaultOption = 1;
    return spec;
}

} // namespace

// ============================================================================
// DifficultySubScreen
// ============================================================================

void DifficultySubScreen::onEnter() {
    if (getDialogManager()) {
        _dialog = getDialogManager()->createDialog("DIFFICULTY");
        if (!_dialog) {
            _dialog = getDialogManager()->createDialog(makeDifficultyFallbackSpec());
        }
        if (_dialog) {
            _dialog->setSelectedIndex(static_cast<int>(0));
        }
    } else {
        std::cerr << "DialogManager not set for DifficultySubScreen." << std::endl;
    }
}

SubScreenResult DifficultySubScreen::handleSubScreenEvent(const SDL_Event& event) {
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        for (int i = 0; i < 5; i++) {
            const SDL_Rect& rect = {
                static_cast<int>(difficultyRects[i].x * getDialogRenderer()->getScaleX()),
                static_cast<int>(difficultyRects[i].y * getDialogRenderer()->getScaleY()),
                static_cast<int>(difficultyRects[i].w * getDialogRenderer()->getScaleX()),
                static_cast<int>(difficultyRects[i].h * getDialogRenderer()->getScaleY())
            };
            const SDL_Point clickPoint = { event.button.x, event.button.y };
            if (SDL_PointInRect(&clickPoint, &rect)) {
                _dialog->setSelectedIndex(i);
                _selectedDifficulty = static_cast<Colonize::Difficulty>(i);
                return SubScreenResult::Continue;
            }
        }
    }

    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
        const SDL_Rect& clickHereRect = {
            static_cast<int>(14 * getDialogRenderer()->getScaleX()),
            static_cast<int>(81 * getDialogRenderer()->getScaleY()),
            static_cast<int>(115 * getDialogRenderer()->getScaleX()), // Approximate width of "(Click Here)"
            static_cast<int>(10 * getDialogRenderer()->getScaleY())   // Approximate height
        };
        const SDL_Point clickPoint = { event.button.x, event.button.y };
        if (SDL_PointInRect(&clickPoint, &clickHereRect)) {
            return SubScreenResult::Complete;
        }
    }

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
    const SDL_Color textColor = getScreenManager()->getColor(68);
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

    const auto &options = _dialog->getOptions();
    
    if (selectedIndex >= 0 && selectedIndex < 5) {
        const SDL_Rect& orig = difficultyRects[selectedIndex];
        const SDL_Color color = rectangleColors[selectedIndex];
        std::string difficultyName = options[selectedIndex].text + ":";
        std::transform(difficultyName.begin(), difficultyName.end(), difficultyName.begin(), ::toupper);
        const std::string& description = getLabelManager()->getLabel("MISC", 165 + selectedIndex);
        SDL_Rect scaled = {
            static_cast<int>(orig.x * scaleX),
            static_cast<int>(orig.y * scaleY),
            static_cast<int>(orig.w * scaleX),
            static_cast<int>(orig.h * scaleY)
        };
        
        drawStrokedRect(renderer, color, 1, orig.x, orig.y, orig.w, orig.h, scaleX, scaleY);
        drawText(renderer, difficultyName, 
            scaled.x + static_cast<int>(33 * scaleX), scaled.y + static_cast<int>(40 * scaleY),
            getScreenManager()->getColor(0), Viceroy::FontType::Tiny, TextAlign::Center);
        drawText(renderer, difficultyName, 
            scaled.x + static_cast<int>(32 * scaleX), scaled.y + static_cast<int>(40 * scaleY),
            color, Viceroy::FontType::Tiny, TextAlign::Center);
        drawText(renderer, description, 
            scaled.x + static_cast<int>(33 * scaleX), scaled.y + static_cast<int>(48 * scaleY),
            getScreenManager()->getColor(0), Viceroy::FontType::Tiny, TextAlign::Center);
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
        if (!_dialog) {
            _dialog = getDialogManager()->createDialog(makeNationFallbackSpec());
        }
        if (_dialog) {
            _dialog->setSelectedIndex(static_cast<int>(0));
        }
    }
}

SubScreenResult NationSubScreen::handleSubScreenEvent(const SDL_Event& event) {
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        for (int i = 0; i < 4; i++) {
            const SDL_Rect& rect = {
                static_cast<int>(nationRects[i].x * getDialogRenderer()->getScaleX()),
                static_cast<int>(nationRects[i].y * getDialogRenderer()->getScaleY()),
                static_cast<int>(nationRects[i].w * getDialogRenderer()->getScaleX()),
                static_cast<int>(nationRects[i].h * getDialogRenderer()->getScaleY())
            };
            const SDL_Point clickPoint = { event.button.x, event.button.y };
            if (SDL_PointInRect(&clickPoint, &rect)) {
                _dialog->setSelectedIndex(i);
                _selectedNation = static_cast<Colonize::Nation>(i);
                return SubScreenResult::Continue;
            }
        }
        return SubScreenResult::Continue;
    }

    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
        const SDL_Rect& clickHereRect = {
            static_cast<int>(8 * getDialogRenderer()->getScaleX()),
            static_cast<int>(181 * getDialogRenderer()->getScaleY()),
            static_cast<int>(120 * getDialogRenderer()->getScaleX()), // Approximate width of "(Click Here)"
            static_cast<int>(10 * getDialogRenderer()->getScaleY())   // Approximate height
        };
        const SDL_Point clickPoint = { event.button.x, event.button.y };
        if (SDL_PointInRect(&clickPoint, &clickHereRect)) {
            return SubScreenResult::Complete;
        }
    }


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
    

    const auto &options = _dialog->getOptions();
    if (selectedIndex >= 0 && selectedIndex < 4) {
        const SDL_Rect& orig = nationRects[selectedIndex];
        SDL_Rect scaled = {
            static_cast<int>(orig.x * scaleX),
            static_cast<int>(orig.y * scaleY),
            static_cast<int>(orig.w * scaleX),
            static_cast<int>(orig.h * scaleY)
        };
        const SDL_Color color = nationRectsColors[selectedIndex];
        
        drawStrokedRect(renderer, color, 1, orig.x, orig.y, orig.w, orig.h, scaleX, scaleY);

        std::string nationName = options[selectedIndex].text + ":";
        const std::string &power = getLabelManager()->getLabel("MISC", 173 + selectedIndex);
        drawText(renderer, nationName, 
            static_cast<int>((orig.x + 45) * scaleX), static_cast<int>((orig.y+2) * scaleY),
            getScreenManager()->getColor(0), Viceroy::FontType::Tiny, TextAlign::Center);
        drawText(renderer, nationName, 
            static_cast<int>((orig.x + 44) * scaleX), static_cast<int>((orig.y+2) * scaleY),
            color, Viceroy::FontType::Tiny, TextAlign::Center);
    
        drawText(renderer, power,
            static_cast<int>((orig.x + 44) * scaleX), static_cast<int>((orig.y + 75) * scaleY),
            getScreenManager()->getColor(0), Viceroy::FontType::Tiny, TextAlign::Center);
        drawText(renderer, power,
            static_cast<int>((orig.x + 44) * scaleX), static_cast<int>((orig.y + 75) * scaleY),
            color, Viceroy::FontType::Tiny, TextAlign::Center);         
    }

    const SDL_Color textColor = getScreenManager()->getColor(68);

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
        if (!_dialog) {
            _dialog = getDialogManager()->createDialog(makeLeaderNameFallbackSpec());
        }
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
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        const SDL_Point clickPoint = { event.button.x, event.button.y };

        int columnsX[4] = {10, 86, 161, 237}; // X positions for the 4 options
        int rowsY[3] = {16, 75, 135}; // Y
        for(int i = 0; i < 4; i++) {
            for(int j = 0; j < 3; j++) {
                SDL_Rect optionRect = {
                    static_cast<int>(columnsX[i] * getDialogRenderer()->getScaleX()),
                    static_cast<int>(rowsY[j] * getDialogRenderer()->getScaleY()),
                    static_cast<int>(72 * getDialogRenderer()->getScaleX()), // Approximate width of each option
                    static_cast<int>(48 * getDialogRenderer()->getScaleY())  // Approximate height of each option
                };
                if (SDL_PointInRect(&clickPoint, &optionRect)) {
                    _selectedOption = i;
                    switch (_selectedOption) {
                        case 0: // LandMass
                            _params.landMass = static_cast<MapGenParams::LandMass>(j);
                            std::cout << "LandMass: " << static_cast<int>(_params.landMass) << std::endl;
                            break;
                        case 1: // LandForm
                            _params.landForm = static_cast<MapGenParams::LandForm>(j);
                            std::cout << "LandForm: " << static_cast<int>(_params.landForm) << std::endl;
                            break;
                        case 2: // Temperature
                            _params.temperature = static_cast<MapGenParams::Temperature>(j);
                            std::cout << "Temperature: " << static_cast<int>(_params.temperature) << std::endl;
                            break;
                        case 3: // Climate
                            _params.climate = static_cast<MapGenParams::Climate>(j);
                            std::cout << "Climate: " << static_cast<int>(_params.climate) << std::endl;
                            break;
                    }

                    return SubScreenResult::Continue;
                }
            }
        }
        return SubScreenResult::Continue;
    }

    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
        const SDL_Rect clickHereRect = {
            static_cast<int>(100 * getDialogRenderer()->getScaleX()),
            static_cast<int>(190 * getDialogRenderer()->getScaleY()),
            static_cast<int>(120 * getDialogRenderer()->getScaleX()), // Approximate width of "(Click Here)"
            static_cast<int>(10 * getDialogRenderer()->getScaleY())   // Approximate height
        };
        const SDL_Point clickPoint = { event.button.x, event.button.y };
        if (SDL_PointInRect(&clickPoint, &clickHereRect)) {
            return SubScreenResult::Complete;
        }
    }

    if (event.type != SDL_KEYDOWN) {
        return SubScreenResult::Continue;
    }
    
    SDL_Keycode key = event.key.keysym.sym;
    
    switch (key) {
        case SDLK_LEFT:
            _selectedOption = (_selectedOption - 1 + 4) % 4;
            std::cout << "Selected option: " << _selectedOption << std::endl;
            break;
        case SDLK_RIGHT:
            _selectedOption = (_selectedOption + 1) % 4;
            std::cout << "Selected option: " << _selectedOption << std::endl;
            break;
        case SDLK_UP:
            switch (_selectedOption) {
                case 0: // LandMass
                    _params.landMass = static_cast<MapGenParams::LandMass>((static_cast<int>(_params.landMass) - 1 + 3) % 3);
                    std::cout << "LandMass: " << static_cast<int>(_params.landMass) << std::endl;
                    break;
                case 1: // LandForm
                    _params.landForm = static_cast<MapGenParams::LandForm>((static_cast<int>(_params.landForm) - 1 + 3) % 3);
                    std::cout << "LandForm: " << static_cast<int>(_params.landForm) << std::endl;
                    break;
                case 2: // Temperature
                    _params.temperature = static_cast<MapGenParams::Temperature>((static_cast<int>(_params.temperature) -1 + 3) % 3);
                    std::cout << "Temperature: " << static_cast<int>(_params.temperature) << std::endl;
                    break;
                case 3: // Climate
                    _params.climate = static_cast<MapGenParams::Climate>((static_cast<int>(_params.climate) -1 + 3) % 3);
                    std::cout << "Climate: " << static_cast<int>(_params.climate) << std::endl;
                    break;
            }
            break;
        case SDLK_DOWN:
            switch (_selectedOption) {
                case 0: // LandMass
                    _params.landMass = static_cast<MapGenParams::LandMass>((static_cast<int>(_params.landMass) + 1) % 3);
                    break;
                case 1: // LandForm
                    _params.landForm = static_cast<MapGenParams::LandForm>((static_cast<int>(_params.landForm) + 1) % 3);
                    break;
                case 2: // Temperature
                    _params.temperature = static_cast<MapGenParams::Temperature>((static_cast<int>(_params.temperature) + 1) % 3);
                    break;
                case 3: // Climate
                    _params.climate = static_cast<MapGenParams::Climate>((static_cast<int>(_params.climate) + 1) % 3);
                    break;
            }
            break;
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

    float scaleX, scaleY;
    getScaleFactors(renderer, scaleX, scaleY);
    
    const SDL_Color textColor = getScreenManager()->getColor(68);
    const std::string &customizeWorld = getLabelManager()->getLabel("MISC", 160);
    drawText(renderer, customizeWorld, 
            static_cast<int>(160 * scaleX), static_cast<int>(4 * scaleY),
            textColor, Viceroy::FontType::Normal, TextAlign::Center);

    const std::string &clickHere = "(" + getLabelManager()->getLabel("MISC", 161) + ")";
    drawText(renderer, clickHere, 
             static_cast<int>(160 * scaleX), static_cast<int>(190 * scaleY),
             textColor, Viceroy::FontType::Tiny, TextAlign::Center);

    int columnsX[4] = {10, 86, 161, 237}; // X positions for the 4 options
    int rowsY[3] = {16, 75, 135}; // Y

    for(int i = 0; i < 4; i++) {
        int selectedValue = 0;
        switch (i) {
            case 0: // LandMass
                selectedValue = static_cast<int>(_params.landMass);
                break;
            case 1: // LandForm
                selectedValue = static_cast<int>(_params.landForm);
                break;
            case 2: // Temperature
                selectedValue = static_cast<int>(_params.temperature);
                break;
            case 3: // Climate
                selectedValue = static_cast<int>(_params.climate);
                break;
        }
        for(int j = 0; j < 3; j++) {
            if (j != selectedValue) continue; // Only draw rectangle around selected value for each option
            const SDL_Color color = (i == _selectedOption)
                ? getScreenManager()->getColor(80)
                : getScreenManager()->getColor(68);

            SDL_Rect rect = {
                static_cast<int>(columnsX[i] * scaleX),
                static_cast<int>(rowsY[j] * scaleY),
                static_cast<int>(72 * scaleX),
                static_cast<int>(48 * scaleY)
            };
            drawStrokedRect(renderer, color, 1, columnsX[i], rowsY[j], 72, 48, scaleX, scaleY);

            auto optionName = getLabelManager()->getLabel("MISC", 144 + i) + ":"; // Get label for each option name
            auto optionValueName = getLabelManager()->getLabel("MISC", 148 + i * 3 + j); // Get label for each option value

            drawText(renderer, optionName, 
                rect.x + static_cast<int>(37 * scaleX), rect.y + static_cast<int>(18 * scaleY),
                getScreenManager()->getColor(0), Viceroy::FontType::Tiny, TextAlign::Center);
            drawText(renderer, optionName, 
                rect.x + static_cast<int>(36 * scaleX), rect.y + static_cast<int>(18 * scaleY),
                color, Viceroy::FontType::Tiny, TextAlign::Center);
            drawText(renderer, optionValueName, 
                rect.x + static_cast<int>(37 * scaleX), rect.y + static_cast<int>(26 * scaleY),
                getScreenManager()->getColor(0), Viceroy::FontType::Tiny, TextAlign::Center);
            drawText(renderer, optionValueName, 
                rect.x + static_cast<int>(36 * scaleX), rect.y + static_cast<int>(26 * scaleY),
                color, Viceroy::FontType::Tiny, TextAlign::Center);
        }
    }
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
        subScreen->setScreenManager(_screenManager);
        subScreen->setAssetManager(_assetManager);
        subScreen->setDialogManager(_dialogManager);
        subScreen->setDialogRenderer(_dialogRenderer);
        subScreen->setLabelManager(_labelManager);
        subScreen->setTextCache(_textCache);
        subScreen->setFontManager(_fontManager);
        subScreen->setPalette(_palette);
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

    if (_gameType == NewGameType::America) {
        Colonize::Map americaMap;
        const std::string mapPath = getAssetsPath() + "AMER2.MP";
        if (!americaMap.load(mapPath)) {
            std::cerr << "Failed to load America scenario map: " << mapPath << std::endl;
        } else {
            gameState->getMapData() = americaMap.toSaveGameMapData();
            gameState->setViewport(34, 20);
        }
    }
    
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
