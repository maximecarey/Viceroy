#pragma once

#include "Screen.h"
#include "Dialog.h"
#include "GameScreen.h"
#include "colonize/SaveGame.h"
#include <SDL2/SDL.h>
#include <memory>
#include <string>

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
    enum class Temperature { Cold, Temperate, Warm };
    enum class Climate { Arid, Normal, Wet };
    enum class NativeDensity { Low, Medium, High };
    
    LandMass landMass = LandMass::Medium;
    Temperature temperature = Temperature::Temperate;
    Climate climate = Climate::Normal;
    NativeDensity nativeDensity = NativeDensity::Medium;
};

/**
 * Base class for setup sub-screens within NewGameScreen.
 * These are lightweight screens that don't go on the ScreenManager stack.
 */
class SetupSubScreen {
public:
    virtual ~SetupSubScreen() = default;
    
    /**
     * Called when sub-screen becomes active.
     */
    virtual void onEnter() = 0;
    
    /**
     * Handle an SDL event.
     * @return SubScreenResult indicating what to do next.
     */
    virtual SubScreenResult handleEvent(const SDL_Event& event) = 0;
    
    /**
     * Render the sub-screen.
     */
    virtual void render(SDL_Renderer* renderer) = 0;
    
    /**
     * Set resources (called by NewGameScreen before onEnter).
     */
    void setResources(AssetManager* assets, DialogManager* dialogs, DialogRenderer* dialogRenderer) {
        _assetManager = assets;
        _dialogManager = dialogs;
        _dialogRenderer = dialogRenderer;
    }

protected:
    AssetManager* _assetManager = nullptr;
    DialogManager* _dialogManager = nullptr;
    DialogRenderer* _dialogRenderer = nullptr;
};

/**
 * Sub-screen for selecting difficulty level.
 */
class DifficultySubScreen : public SetupSubScreen {
public:
    void onEnter() override;
    SubScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    
    Colonize::Difficulty getResult() const { return _selectedDifficulty; }

private:
    std::unique_ptr<Dialog> _dialog;
    Colonize::Difficulty _selectedDifficulty = Colonize::Difficulty::Discoverer;
};

/**
 * Sub-screen for selecting nation.
 */
class NationSubScreen : public SetupSubScreen {
public:
    void onEnter() override;
    SubScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    
    Colonize::Nation getResult() const { return _selectedNation; }

private:
    std::unique_ptr<Dialog> _dialog;
    Colonize::Nation _selectedNation = Colonize::Nation::English;
    
    // Flag sprites for each nation
    const CachedSpriteSheet* _flagSprites[4] = {nullptr, nullptr, nullptr, nullptr};
    static constexpr const char* FLAG_FILES[] = {
        "ENGLND1.SS", "FRANCE1.SS", "SPAIN1.SS", "DUTCH1.SS"
    };
};

/**
 * Sub-screen for entering leader name.
 */
class LeaderNameSubScreen : public SetupSubScreen {
public:
    void onEnter() override;
    SubScreenResult handleEvent(const SDL_Event& event) override;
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
    SubScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    
    MapGenParams getResult() const { return _params; }

private:
    MapGenParams _params;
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
    explicit NewGameScreen(NewGameType gameType);
    ~NewGameScreen() override = default;
    
    void onEnter() override;
    void onExit() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;

private:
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
