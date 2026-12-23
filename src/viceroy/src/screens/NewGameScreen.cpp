#include "screens/NewGameScreen.h"
#include "screens/GameScreen.h"
#include "GameState.h"
#include "game/SaveGameLoader.h"
#include "game/mapgen/MapGeneratorRegistry.h"
#include "game/mapgen/TribePlacementSystem.h"
#include "game/NewGameSetupSystem.h"
#include "AssetManager.h"
#include "DialogRenderer.h"
#include "RenderUtils.h"

#include "colonize/Map.h"

#include <iostream>
#include <algorithm>
#include <cctype>
#include <cassert>

namespace Viceroy {

namespace {

DialogSpec::Option makeSimpleOption(const char* text, bool isInput = false) {
    DialogSpec::Option opt;
    opt.text = text;
    opt.isInputField = isInput;
    return opt;
}

DialogSpec makeDifficultyFallbackSpec() {
    DialogSpec spec;
    spec.name = "DIFFICULTY";
    spec.options = {
        makeSimpleOption("~D Discoverer"),
        makeSimpleOption("~E Explorer"),
        makeSimpleOption("~C Conquistador"),
        makeSimpleOption("~G Governor"),
        makeSimpleOption("~V Viceroy"),
    };
    spec.defaultOption = 1;
    return spec;
}

DialogSpec makeNationFallbackSpec() {
    DialogSpec spec;
    spec.name = "PICKNATION";
    spec.options = {
        makeSimpleOption("~E English"),
        makeSimpleOption("~F French"),
        makeSimpleOption("~S Spanish"),
        makeSimpleOption("~D Dutch"),
    };
    spec.defaultOption = 1;
    return spec;
}

DialogSpec makeLeaderNameFallbackSpec() {
    DialogSpec spec;
    spec.name = "LEADERNAME";
    spec.label = "Leader Name";
    spec.options = {
        makeSimpleOption("______", true),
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
    if (!_dialog) {
        return SubScreenResult::Continue;
    }
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        const SDL_Point clickPoint = { event.button.x, event.button.y };
        for (int i = 0; i < 5; i++) {
            const SDL_Rect rect = scaleRect(difficultyRects[i]);
            if (SDL_PointInRect(&clickPoint, &rect)) {
                _dialog->setSelectedIndex(i);
                _selectedDifficulty = static_cast<Colonize::Difficulty>(i);
                return SubScreenResult::Continue;
            }
        }
    }

    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
        if (!getLabelManager()) return SubScreenResult::Continue;
        const std::string clickHere = "(" + getLabelManager()->getLabel("MISC", 161) + ")";
        int textWidth = measureText(clickHere, Viceroy::FontType::Tiny);
        int textHeight = getLineHeight(Viceroy::FontType::Tiny);
        const SDL_Rect clickHereRect = scaleRect(SDL_Rect{14, 81, textWidth, textHeight});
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
        case SDLK_KP_8:
        case SDLK_KP_4:
            _dialog->selectPrevious();
            _selectedDifficulty = static_cast<Colonize::Difficulty>(
                std::clamp(_dialog->getSelectedIndex(), 0, 4));
            break;
        case SDLK_DOWN:
        case SDLK_RIGHT:
        case SDLK_KP_2:
        case SDLK_KP_6:
            _dialog->selectNext();
            _selectedDifficulty = static_cast<Colonize::Difficulty>(
                std::clamp(_dialog->getSelectedIndex(), 0, 4));
            break;
        case SDLK_HOME:
        case SDLK_KP_7:
            _dialog->selectFirst();
            _selectedDifficulty = static_cast<Colonize::Difficulty>(
                std::clamp(_dialog->getSelectedIndex(), 0, 4));
            break;
        case SDLK_END:
        case SDLK_KP_1:
            _dialog->selectLast();
            _selectedDifficulty = static_cast<Colonize::Difficulty>(
                std::clamp(_dialog->getSelectedIndex(), 0, 4));
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            _selectedDifficulty = static_cast<Colonize::Difficulty>(
                std::clamp(_dialog->getSelectedIndex(), 0, 4));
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
    assert(renderer != nullptr && "DifficultySubScreen::render called with null renderer");
    setRenderer(renderer);
    // Background picture contains all graphics - just draw selection rectangle
    if (!_dialog || !getLabelManager()) return;
    
    // Draw title text
    const SDL_Color textColor = getColor(PaletteIndex::TextGreen);
    const std::string &choose = getLabelManager()->getLabel("MISC", 162);
    drawTextVirtual(choose, 42, 16, textColor, Viceroy::FontType::Normal, TextAlign::Left);
    const std::string &difficultyLevel = getLabelManager()->getLabel("MISC", 163);
    drawTextVirtual(difficultyLevel, 25, 32, textColor, Viceroy::FontType::Normal, TextAlign::Left);

    const std::string &clickHere = "(" + getLabelManager()->getLabel("MISC", 161) + ")";
    drawTextVirtual(clickHere, 14, 81, textColor, Viceroy::FontType::Tiny, TextAlign::Left);
    
    int selectedIndex = _dialog->getSelectedIndex();

    const auto &options = _dialog->getOptions();
    
    if (selectedIndex >= 0 && selectedIndex < 5) {
        const SDL_Rect& orig = difficultyRects[selectedIndex];
        const SDL_Color color = getColor(difficultyColorIndices[selectedIndex]);
        std::string difficultyName = options[selectedIndex].text + ":";
        std::transform(difficultyName.begin(), difficultyName.end(), difficultyName.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
        const std::string& description = getLabelManager()->getLabel("MISC", 165 + selectedIndex);
        
        drawStrokedRect(orig, color, 1, true);
        drawTextVirtual(difficultyName, orig.x + 33, orig.y + 40,
            getColor(PaletteIndex::Black), Viceroy::FontType::Tiny, TextAlign::Center);
        drawTextVirtual(difficultyName, orig.x + 32, orig.y + 40,
            color, Viceroy::FontType::Tiny, TextAlign::Center);
        drawTextVirtual(description, orig.x + 33, orig.y + 48,
            getColor(PaletteIndex::Black), Viceroy::FontType::Tiny, TextAlign::Center);
        drawTextVirtual(description, orig.x + 32, orig.y + 48,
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
    if (!_dialog) {
        return SubScreenResult::Continue;
    }
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        const SDL_Point clickPoint = { event.button.x, event.button.y };
        for (int i = 0; i < 4; i++) {
            const SDL_Rect rect = scaleRect(nationRects[i]);
            if (SDL_PointInRect(&clickPoint, &rect)) {
                _dialog->setSelectedIndex(i);
                _selectedNation = static_cast<Colonize::Nation>(i);
                return SubScreenResult::Continue;
            }
        }
        return SubScreenResult::Continue;
    }

    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
        if (!getLabelManager()) return SubScreenResult::Continue;
        const std::string clickHere = "(" + getLabelManager()->getLabel("MISC", 161) + ")";
        int textWidth = measureText(clickHere, Viceroy::FontType::Tiny);
        int textHeight = getLineHeight(Viceroy::FontType::Tiny);
        const SDL_Rect clickHereRect = scaleRect(SDL_Rect{8, 181, textWidth, textHeight});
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
        case SDLK_KP_8:
        case SDLK_KP_4:
            _dialog->selectPrevious();
            _selectedNation = static_cast<Colonize::Nation>(
                std::clamp(_dialog->getSelectedIndex(), 0, 3));
            break;
        case SDLK_DOWN:
        case SDLK_RIGHT:
        case SDLK_KP_2:
        case SDLK_KP_6:
            _dialog->selectNext();
            _selectedNation = static_cast<Colonize::Nation>(
                std::clamp(_dialog->getSelectedIndex(), 0, 3));
            break;
        case SDLK_HOME:
        case SDLK_KP_7:
            _dialog->selectFirst();
            _selectedNation = static_cast<Colonize::Nation>(
                std::clamp(_dialog->getSelectedIndex(), 0, 3));
            break;
        case SDLK_END:
        case SDLK_KP_1:
            _dialog->selectLast();
            _selectedNation = static_cast<Colonize::Nation>(
                std::clamp(_dialog->getSelectedIndex(), 0, 3));
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            _selectedNation = static_cast<Colonize::Nation>(
                std::clamp(_dialog->getSelectedIndex(), 0, 3));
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
    assert(renderer != nullptr && "NationSubScreen::render called with null renderer");
    setRenderer(renderer);
    // Background picture contains all graphics - just draw selection rectangle
    if (!_dialog || !getLabelManager()) return;
    
    int selectedIndex = _dialog->getSelectedIndex();
    
    const auto &options = _dialog->getOptions();
    if (selectedIndex >= 0 && selectedIndex < 4) {
        const SDL_Rect& orig = nationRects[selectedIndex];
        uint8_t colorIdx = nationColorIndices[selectedIndex];
        if (getGameData() && static_cast<size_t>(selectedIndex) < getGameData()->getCountries().size()) {
            colorIdx = static_cast<uint8_t>(getGameData()->getCountries()[selectedIndex].colorIndex);
        }
        const SDL_Color color = getColor(colorIdx);
        
        drawStrokedRect(orig, color, 1, true);

        std::string nationName = options[selectedIndex].text + ":";
        const std::string &power = getLabelManager()->getLabel("MISC", 173 + selectedIndex);
        drawTextVirtual(nationName, orig.x + 45, orig.y + 2,
            getColor(PaletteIndex::Black), Viceroy::FontType::Tiny, TextAlign::Center);
        drawTextVirtual(nationName, orig.x + 44, orig.y + 2,
            color, Viceroy::FontType::Tiny, TextAlign::Center);
    
        drawTextVirtual(power, orig.x + 44, orig.y + 75,
            getColor(PaletteIndex::Black), Viceroy::FontType::Tiny, TextAlign::Center);
        drawTextVirtual(power, orig.x + 44, orig.y + 75,
            color, Viceroy::FontType::Tiny, TextAlign::Center);         
    }

    const SDL_Color textColor = getColor(PaletteIndex::TextGreen);

    const std::string &clickHere = "(" + getLabelManager()->getLabel("MISC", 161) + ")";
    drawTextVirtual(clickHere, 8, 181, textColor, Viceroy::FontType::Tiny, TextAlign::Left);

    const std::string &select = getLabelManager()->getLabel("MISC", 170);
    const std::string &europeanPower = getLabelManager()->getLabel("MISC", 171);

    drawTextVirtual(select, 55, 36, textColor, Viceroy::FontType::Normal, TextAlign::Center);
    drawTextVirtual(europeanPower, 55, 50, textColor, Viceroy::FontType::Normal, TextAlign::Center);    
}

// ============================================================================
// LeaderNameSubScreen
// ============================================================================

const char* LeaderNameSubScreen::getDefaultLeaderName(Colonize::Nation nation,
                                                      const Colonize::GameData* gameData) {
    const int idx = static_cast<int>(nation);
    if (gameData && idx >= 0 && idx < static_cast<int>(gameData->getLeaders().size())) {
        const auto& name = gameData->getLeaders()[idx].name;
        if (!name.empty()) {
            return name.c_str();
        }
    }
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
            _leaderName = getDefaultLeaderName(_nation, getGameData().get());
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
                _leaderName = getDefaultLeaderName(_nation, getGameData().get());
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
    assert(renderer != nullptr && "LeaderNameSubScreen::render called with null renderer");
    setRenderer(renderer);
    renderModalDialog(renderer, _dialog.get(), false);
}

// ============================================================================
// CustomizeSubScreen
// ============================================================================

void CustomizeSubScreen::onEnter() {
    _params = MapGenParams{};
}

SubScreenResult CustomizeSubScreen::handleSubScreenEvent(const SDL_Event& event) {
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        const SDL_Point clickPoint = { event.button.x, event.button.y };

        int columnsX[4] = {10, 86, 161, 237}; // X positions for the 4 options
        int rowsY[3] = {16, 75, 135}; // Y
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < 3; j++) {
                SDL_Rect orig = {columnsX[i], rowsY[j], 72, 48};
                SDL_Rect optionRect = scaleRect(orig);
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
        if (!getLabelManager()) return SubScreenResult::Continue;
        const std::string clickHere = "(" + getLabelManager()->getLabel("MISC", 161) + ")";
        int textWidth = measureText(clickHere, Viceroy::FontType::Tiny);
        int textHeight = getLineHeight(Viceroy::FontType::Tiny);
        SDL_Rect orig = {160 - textWidth / 2, 190, textWidth, textHeight};
        const SDL_Rect clickHereRect = scaleRect(orig);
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
        case SDLK_KP_4:
            _selectedOption = (_selectedOption - 1 + 4) % 4;
            std::cout << "Selected option: " << _selectedOption << std::endl;
            break;
        case SDLK_RIGHT:
        case SDLK_KP_6:
            _selectedOption = (_selectedOption + 1) % 4;
            std::cout << "Selected option: " << _selectedOption << std::endl;
            break;
        case SDLK_UP:
        case SDLK_KP_8:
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
        case SDLK_KP_2:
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
    assert(renderer != nullptr && "CustomizeSubScreen::render called with null renderer");
    setRenderer(renderer);
    if (!getLabelManager()) return;
    // Background picture (CUSTOMIZ.PIK) contains all graphics
    const SDL_Color textColor = getColor(PaletteIndex::TextGreen);
    const std::string &customizeWorld = getLabelManager()->getLabel("MISC", 160);
    drawTextVirtual(customizeWorld, 160, 4, textColor, Viceroy::FontType::Normal, TextAlign::Center);

    const std::string &clickHere = "(" + getLabelManager()->getLabel("MISC", 161) + ")";
    drawTextVirtual(clickHere, 160, 190, textColor, Viceroy::FontType::Tiny, TextAlign::Center);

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
                ? getColor(PaletteIndex::GoldEmphasis)
                : getColor(PaletteIndex::TextGreen);

            SDL_Rect orig = {columnsX[i], rowsY[j], 72, 48};
            drawStrokedRect(orig, color, 1, true);

            auto optionName = getLabelManager()->getLabel("MISC", 144 + i) + ":"; // Get label for each option name
            auto optionValueName = getLabelManager()->getLabel("MISC", 148 + i * 3 + j); // Get label for each option value

            drawTextVirtual(optionName, columnsX[i] + 37, rowsY[j] + 18,
                getColor(PaletteIndex::Black), Viceroy::FontType::Tiny, TextAlign::Center);
            drawTextVirtual(optionName, columnsX[i] + 36, rowsY[j] + 18,
                color, Viceroy::FontType::Tiny, TextAlign::Center);
            drawTextVirtual(optionValueName, columnsX[i] + 37, rowsY[j] + 26,
                getColor(PaletteIndex::Black), Viceroy::FontType::Tiny, TextAlign::Center);
            drawTextVirtual(optionValueName, columnsX[i] + 36, rowsY[j] + 26,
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
    _errorDialog.reset();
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
        subScreen->setRenderer(_renderer);
        subScreen->setAssetManager(_assetManager);
        subScreen->setDialogManager(_dialogManager);
        subScreen->setDialogRenderer(_dialogRenderer);
        subScreen->setLabelManager(_labelManager);
        subScreen->setClientConfig(_clientConfig);
        subScreen->setGameData(_gameData);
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

    const bool isAmericaMap = (_gameType == NewGameType::America);

    const auto registry = MapGeneratorRegistry::createDefault();
    const auto generator = registry.createOrDefault(_mapGenParams.generatorId);

    MapGenParams genParams = _mapGenParams;
    if (_gameType == NewGameType::NewWorld) {
        genParams = generator->createRandomParams(
            Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT);
    } else {
        genParams.width = Colonize::MAP_WIDTH;
        genParams.height = Colonize::MAP_HEIGHT;
    }

    if (!isAmericaMap) {
        std::cout << "  Map: " << generator->describeParams(genParams) << std::endl;
    }

    // Create the game state (skip empty-ocean prefill since AMER2.MP or generator populates it immediately)
    auto gameState = GameState::createNewGame(
        _difficulty, _nation, _leaderName, genParams.width, genParams.height, false);
    gameState->setGameData(getGameData().get());

    if (isAmericaMap) {
        Colonize::Map americaMap;
        std::string mapPath = getAssetsPath();
        if (!mapPath.empty() && mapPath.back() != '/' && mapPath.back() != '\\') {
            mapPath += '/';
        }
        mapPath += "AMER2.MP";
        if (!americaMap.load(mapPath)) {
            std::cerr << "Failed to load America scenario map: " << mapPath << std::endl;
            _currentSubScreen.reset();
            _errorDialog.reset();
            if (_dialogManager) {
                _errorDialog = createLoadConfirmationDialog(
                    *_dialogManager, LoadSaveGameStatus::Error, "AMER2.MP");
            }
            return;
        }
        gameState->getHeader().isRandomMap = 0;
        gameState->setMapData(americaMap.toSaveGameMapData());
        gameState->recomputeTailConnectivity();
    } else {
        generator->generate(*gameState, genParams);
    }

    if (getGameData()) {
        const auto tribeResult = TribePlacementSystem::populateTribes(
            *gameState, *getGameData(), isAmericaMap);
        std::cout << "  Tribes: capitals=" << tribeResult.capitalsPlaced
                  << " villages=" << tribeResult.villagesPlaced
                  << " braves=" << tribeResult.bravesSpawned
                  << " claimedTiles=" << tribeResult.tilesClaimed << std::endl;
        NewGameSetupSystem::initializeStartingExpeditions(*gameState, *getGameData(), isAmericaMap);
    } else {
        gameState->refreshDosSummaryTables(nullptr);
    }
    
    // Push the game screen - it takes ownership of the game state
    _pendingGameScreen = std::make_unique<GameScreen>(std::move(gameState));
}

ScreenResult NewGameScreen::handleEvent(const SDL_Event& event) {
    if (_errorDialog) {
        bool dismiss = false;
        if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
            dismiss = true;
        } else if (event.type == SDL_KEYDOWN) {
            const SDL_Keycode key = event.key.keysym.sym;
            if (key == SDLK_RETURN || key == SDLK_KP_ENTER ||
                key == SDLK_SPACE || key == SDLK_ESCAPE) {
                dismiss = true;
            }
        }
        if (dismiss) {
            _errorDialog.reset();
            return ScreenResult::PopScreen;
        }
        return ScreenResult::Continue;
    }

    if (!_currentSubScreen) {
        return ScreenResult::PopScreen;
    }
    
    SubScreenResult result = _currentSubScreen->handleSubScreenEvent(event);
    
    switch (result) {
        case SubScreenResult::Complete:
            advancePhase();
            if (_phase == Phase::Done && _pendingGameScreen) {
                // Replace root screen with the game screen
                setRootScreen(std::move(_pendingGameScreen));
                return ScreenResult::SetRootScreen;
            }
            if (_phase == Phase::Done && !_pendingGameScreen && !_errorDialog) {
                return ScreenResult::PopScreen;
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
    assert(renderer != nullptr && "NewGameScreen::render called with null renderer");
    // Render background
    Screen::render(renderer);
    
    if (_errorDialog) {
        if (_dialogRenderer) {
            _dialogRenderer->renderDialog(*_errorDialog);
        }
        return;
    }

    // Render current sub-screen
    if (_currentSubScreen) {
        _currentSubScreen->setRenderer(renderer);
        _currentSubScreen->render(renderer);
    }
}

} // namespace Viceroy
