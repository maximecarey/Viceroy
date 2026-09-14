#pragma once

#include "Screen.h"
#include "Dialog.h"
#include "screens/GameScreen.h"
#include "colonize/SaveGame.h"
#include <SDL2/SDL.h>
#include <memory>
#include <string>
#include <cassert>

namespace Viceroy {

// Forward declarations
class AssetManager;
class DialogManager;
class DialogRenderer;
struct CachedSpriteSheet;

/**
 * Type of new game being started.
 */
enum class NewGameType {
    NewWorld,       // Random map with random generation params
    America,        // Load AMER2.MP
    CustomWorld     // Show customize screen, then random map
};

/**
 * Result from a sub-screen's event handling.
 */
enum class SubScreenResult {
    Continue,   // Keep processing current sub-screen
    Complete,   // Sub-screen finished, advance phase
    Cancel      // User pressed ESC, abort to main menu
};

/**
 * Map generation parameters (for CustomWorld).
 */
struct MapGenParams {
    enum class LandMass { Small, Medium, Large };
    enum class LandForm { Archipelago, Normal, Continents };
    enum class Temperature { Cold, Temperate, Warm };
    enum class Climate { Arid, Normal, Wet };
    
    LandMass landMass = LandMass::Medium;
    LandForm landForm = LandForm::Normal;
    Temperature temperature = Temperature::Temperate;
    Climate climate = Climate::Normal;
};

/**
 * Base class for setup sub-screens within NewGameScreen.
 * Inherits from Screen to get access to text rendering utilities.
 * These screens don't go on the ScreenManager stack - they're managed by NewGameScreen.
 */
class SetupSubScreen : public Screen {
public:
    virtual ~SetupSubScreen() = default;
    
    /**
     * Handle an SDL event.
     * @return SubScreenResult indicating what to do next.
     */
    virtual SubScreenResult handleSubScreenEvent(const SDL_Event& event) = 0;
    
    // Screen::handleEvent is implemented to delegate to handleSubScreenEvent
    ScreenResult handleEvent(const SDL_Event& event) override {
        // SubScreens are managed by NewGameScreen, not ScreenManager
        // This shouldn't be called directly, but provide a safe default
        SubScreenResult result = handleSubScreenEvent(event);
        if (result == SubScreenResult::Cancel) {
            return ScreenResult::PopScreen;
        }
        return ScreenResult::Continue;
    }

    void render(SDL_Renderer* renderer) override {
        assert(renderer != nullptr && "SetupSubScreen::render called with null renderer");
        setRenderer(renderer);
    }
};

/**
 * Sub-screen for selecting difficulty level.
 */
class DifficultySubScreen : public SetupSubScreen {
public:
    void onEnter() override;
    SubScreenResult handleSubScreenEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    
    Colonize::Difficulty getResult() const { return _selectedDifficulty; }

private:
    std::unique_ptr<Dialog> _dialog;
    Colonize::Difficulty _selectedDifficulty = Colonize::Difficulty::Discoverer;
    
    // Selection rectangle positions for each difficulty (in original 320x200 coords)
    // These positions correspond to the difficulty options in DIFFICUL.PIK
    static constexpr SDL_Rect difficultyRects[5] = {
        {128, 7, 68, 91},   // Discoverer
        {233, 7, 68, 91},   // Explorer
        {24, 103, 68, 91},   // Conquistador
        {128, 103, 68, 91},  // Governor
        {233, 103, 68, 91}   // Viceroy
    };

    static constexpr SDL_Color rectangleColors[5] = {
        {82, 178, 55, 255}, // Green for Discoverer
        {58, 138, 220, 255}, // Blue for Explorer
        {218, 186, 62, 255}, // Yellow for Conquistador
        {238, 121, 48, 255}, // Orange for Governor
        {220, 48, 34, 255}  // Red for Viceroy
    };
};

/**
 * Sub-screen for selecting nation.
 */
class NationSubScreen : public SetupSubScreen {
public:
    void onEnter() override;
    SubScreenResult handleSubScreenEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    
    Colonize::Nation getResult() const { return _selectedNation; }

private:
    std::unique_ptr<Dialog> _dialog;
    Colonize::Nation _selectedNation = Colonize::Nation::English;
    
    // Selection rectangle positions for each nation (in original 320x200 coords)
    // These positions correspond to the nation options in NATIONS.PIK
    static constexpr SDL_Rect nationRects[4] = {
        {112, 13, 88, 83 },   // England
        {211, 13, 88, 83 },   // France
        {112, 104, 88, 83 },  // Spain
        {211, 104, 88, 83 }   // Netherlands
    };
    static constexpr SDL_Color nationRectsColors[4] = {
        {227, 49, 34, 255},   // England - Red
        {58, 138, 220, 255},   // France - Blue
        {218, 186, 62, 255},  // Spain - Yellow
        {238, 121, 48, 255}   // Netherlands - Orange
    };
    
};

/**
 * Sub-screen for entering leader name.
 */
class LeaderNameSubScreen : public SetupSubScreen {
public:
    void onEnter() override;
    SubScreenResult handleSubScreenEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    
    /**
     * Set the nation to pre-fill default leader name.
     */
    void setNation(Colonize::Nation nation) { _nation = nation; }
    
    std::string getResult() const { return _leaderName; }

private:
    std::unique_ptr<Dialog> _dialog;
    Colonize::Nation _nation = Colonize::Nation::English;
    std::string _leaderName;
    
    static const char* getDefaultLeaderName(Colonize::Nation nation);
};

/**
 * Sub-screen for customizing world generation (stub for now).
 */
class CustomizeSubScreen : public SetupSubScreen {
public:
    void onEnter() override;
    SubScreenResult handleSubScreenEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    
    MapGenParams getResult() const { return _params; }

private:
    MapGenParams _params = {
        MapGenParams::LandMass::Medium,
        MapGenParams::LandForm::Normal,
        MapGenParams::Temperature::Temperate,
        MapGenParams::Climate::Normal
    };
    int _selectedOption = 0; // 0=LandMass, 1=LandForm, 2=Temperature, 3=Climate
    // TODO: Custom UI for sliders/options
};

/**
 * New game screen - orchestrates the setup flow through multiple sub-screens.
 * 
 * Flow varies by game type:
 * - NewWorld: Difficulty → Nation → Name → generate map → GameScreen
 * - America: Difficulty → Nation → Name → load AMER2.MP → GameScreen
 * - CustomWorld: Customize → Difficulty → Nation → Name → generate map → GameScreen
 */
class NewGameScreen : public Screen {
public:
    /**
     * Setup phases.
     */
    enum class Phase {
        Customize,          // Only for CustomWorld
        SelectDifficulty,
        SelectNation,
        EnterName,
        Done
    };

    explicit NewGameScreen(NewGameType gameType);
    ~NewGameScreen() override = default;
    
    void onEnter() override;
    void onExit() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;

    SetupSubScreen* getCurrentSubScreen() { return _currentSubScreen.get(); }
    const SetupSubScreen* getCurrentSubScreen() const { return _currentSubScreen.get(); }
    Phase getPhase() const { return _phase; }

private:
    
    /**
     * Get the first phase based on game type.
     */
    Phase getFirstPhase() const;
    
    /**
     * Get the next phase after the current one.
     */
    Phase getNextPhase(Phase current) const;
    
    /**
     * Create the sub-screen for the current phase.
     */
    void createSubScreenForPhase();
    
    /**
     * Advance to the next phase, collecting result from current sub-screen.
     */
    void advancePhase();
    
    /**
     * Complete the setup - create game state and push game screen.
     */
    void completeSetup();
    
    /**
     * Get the background picture for the current phase.
     */
    const char* getBackgroundForPhase() const;
    
    NewGameType _gameType;
    Phase _phase;
    std::unique_ptr<SetupSubScreen> _currentSubScreen;
    std::unique_ptr<GameScreen> _pendingGameScreen;
    
    // Collected settings
    MapGenParams _mapGenParams;
    Colonize::Difficulty _difficulty = Colonize::Difficulty::Discoverer;
    Colonize::Nation _nation = Colonize::Nation::English;
    std::string _leaderName;
};

} // namespace Viceroy
