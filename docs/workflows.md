# Plan: New Game Flow Implementation

> [!NOTE]
> **Implementation Status: Completed**
> The multi-phase new game setup flow described in this document is fully implemented in `src/viceroy/include/screens/NewGameScreen.h` and `src/viceroy/src/screens/NewGameScreen.cpp`. `GameState` is located in `src/viceroy/include/game/GameState.h`.

## Overview

Implement a multi-phase new game setup flow orchestrated by a single `NewGameScreen` class that manages internal sub-screens. The flow collects difficulty, nation, and leader name, then creates a `GameState` for gameplay.

## Architecture

### Component Relationships

```
MainMenuScreen
    │
    └──► NewGameScreen (Screen on ScreenManager stack)
              │
              ├── owns SetupSubScreen instances (not on stack)
              ├── collects: MapGenParams, Difficulty, Nation, leaderName
              │
              └──► on completion: creates GameState, pushes GameScreen

ScreenManager
    ├── screen stack
    └── std::shared_ptr<GameState> (accessible to all screens)
```

### Phase Flow by Game Type

| Game Type | Phase Sequence |
|-----------|----------------|
| NewWorld | Difficulty → Nation → Name → generate ocean map → GameScreen |
| America | Difficulty → Nation → Name → load AMER2.MP → GameScreen |
| CustomWorld | Customize → Difficulty → Nation → Name → generate ocean map → GameScreen |

---

## New Files

### 1. GameState.h / GameState.cpp

**Location:** `src/viceroy/include/GameState.h`, `src/viceroy/src/GameState.cpp`

Runtime game state class wrapping all save file structures.

```cpp
class GameState {
public:
    // Factory methods
    static std::unique_ptr<GameState> createNewGame(
        Colonize::Difficulty difficulty,
        Colonize::Nation nation,
        const std::string& leaderName,
        Colonize::Map&& map
    );
    
    static std::unique_ptr<GameState> loadFromSaveGame(const Colonize::SaveGame& save);
    
    // Serialization
    Colonize::SaveGame toSaveGame() const;
    
    // Accessors for game data
    uint16_t getYear() const;
    bool isAutumn() const;
    const Colonize::Map& getMap() const;
    // ... etc

private:
    // Reuse structures from SaveGame.h
    Colonize::SaveGameHeader _header;
    std::array<Colonize::PlayerData, 4> _players;
    std::array<Colonize::NationData, 4> _nations;
    std::vector<Colonize::UnitData> _units;
    std::vector<Colonize::ColonyData> _colonies;
    std::vector<Colonize::TribeData> _tribes;
    Colonize::Map _map;
    // ... etc
};
```

**createNewGame() initializes:**
- Year: 1492, Season: Spring
- Player 0: Human with provided name/nation, others: AI
- Empty unit/colony/tribe lists
- Map: provided (ocean placeholder or loaded AMER2.MP)
- Starting gold, tax rate, etc. based on difficulty

### 2. NewGameScreen.h / NewGameScreen.cpp

**Location:** `src/viceroy/include/NewGameScreen.h`, `src/viceroy/src/NewGameScreen.cpp`

#### Enums and Structs

```cpp
enum class NewGameType {
    NewWorld,       // Random map with random generation params
    America,        // Load AMER2.MP
    CustomWorld     // Show customize screen, then random map
};

enum class SubScreenResult {
    Continue,   // Keep processing current sub-screen
    Complete,   // Sub-screen finished, advance phase
    Cancel      // User pressed ESC, abort to main menu
};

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
```

#### SetupSubScreen Base Class

```cpp
class SetupSubScreen {
public:
    virtual ~SetupSubScreen() = default;
    
    virtual void onEnter() = 0;
    virtual SubScreenResult handleEvent(const SDL_Event& event) = 0;
    virtual void render(SDL_Renderer* renderer) = 0;
    
protected:
    // Set by NewGameScreen before onEnter()
    AssetManager* _assetManager = nullptr;
    DialogManager* _dialogManager = nullptr;
    DialogRenderer* _dialogRenderer = nullptr;
    
    friend class NewGameScreen;
};
```

#### Sub-Screen Implementations

| Class | Background | Dialog/UI | Result Type |
|-------|------------|-----------|-------------|
| `CustomizeSubScreen` | `CUSTOMIZ.PIK` | Custom UI (stub for now) | `MapGenParams` |
| `DifficultySubScreen` | `DIFFICUL.PIK` | `@DIFFICULTY` | `Colonize::Difficulty` |
| `NationSubScreen` | `NATIONS.PIK` | `@PICKNATION` + flag sprites | `Colonize::Nation` |
| `LeaderNameSubScreen` | (inherit from nation?) | `@LEADERNAME` with text input | `std::string` |

Each sub-screen:
- Stores result internally
- Returns `Complete` when user confirms selection
- Returns `Cancel` when user presses ESC
- Provides `getResult()` method for parent to read

#### NationSubScreen Details

Renders flag sprite overlay based on current selection:
- Index 0 (England): `ENGLND1.SS`
- Index 1 (France): `FRANCE1.SS`
- Index 2 (Spain): `SPAIN1.SS`
- Index 3 (Netherlands): `DUTCH1.SS`

#### LeaderNameSubScreen Details

- Pre-fills default leader name from `GameData::getLeaders()` based on selected nation
- Handles `SDL_TEXTINPUT` and `SDL_KEYDOWN` (backspace, enter) events
- Uses `Dialog::handleTextInput()` for input field

#### NewGameScreen Class

```cpp
class NewGameScreen : public Screen {
public:
    explicit NewGameScreen(NewGameType gameType);
    
    void onEnter() override;
    void onExit() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;

private:
    enum class Phase {
        Customize,      // Only for CustomWorld
        SelectDifficulty,
        SelectNation,
        EnterName,
        Done
    };
    
    void advancePhase();
    void createSubScreenForPhase();
    void completeSetup();
    Phase getFirstPhase() const;
    Phase getNextPhase(Phase current) const;
    
    NewGameType _gameType;
    Phase _phase;
    std::unique_ptr<SetupSubScreen> _currentSubScreen;
    
    // Collected settings
    MapGenParams _mapGenParams;
    Colonize::Difficulty _difficulty;
    Colonize::Nation _nation;
    std::string _leaderName;
};
```

---

## Modified Files

### 3. Screen.h

Add GameState accessor to `Screen` base class and `ScreenManager`.

```cpp
// In ScreenManager:
class ScreenManager {
public:
    void setGameState(std::shared_ptr<GameState> state) { _gameState = state; }
    std::shared_ptr<GameState> getGameState() const { return _gameState; }
    
private:
    std::shared_ptr<GameState> _gameState;
};

// In Screen:
class Screen {
public:
    std::shared_ptr<GameState> getGameState() const;
    
protected:
    // ... existing members
};
```

### 4. Screen.cpp

Implement `Screen::getGameState()`:

```cpp
std::shared_ptr<GameState> Screen::getGameState() const {
    return _screenManager ? _screenManager->getGameState() : nullptr;
}
```

### 5. MainMenuScreen.cpp

Update `handleMainMenuSelection()` to push `NewGameScreen`:

```cpp
ScreenResult MainMenuScreen::handleMainMenuSelection(int option) {
    auto menuOption = static_cast<MainMenuOption>(option);
    
    switch (menuOption) {
        case MainMenuOption::NewWorldGame:
            // Push NewGameScreen - need access to ScreenManager
            // TODO: Add pushScreen helper or access pattern
            return ScreenResult::Continue;
            
        case MainMenuOption::AmericaGame:
            // Push NewGameScreen(NewGameType::America)
            return ScreenResult::Continue;
            
        case MainMenuOption::CustomizeWorld:
            // Push NewGameScreen(NewGameType::CustomWorld)
            return ScreenResult::Continue;
            
        // ... rest unchanged
    }
}
```

**Issue:** `MainMenuScreen` needs a way to push screens. Options:
1. Add `pushScreen()` helper to `Screen` base class that delegates to `_screenManager`
2. Return a `PushScreen` result with the new screen attached
3. Store pending screen on ScreenManager

**Recommended:** Add to `Screen` base class:
```cpp
void Screen::pushScreen(std::unique_ptr<Screen> screen) {
    if (_screenManager) {
        _screenManager->pushScreen(std::move(screen));
    }
}
```

### 6. CMakeLists.txt (src/viceroy)

Add new source files:

```cmake
set(VICEROY_SOURCES
    src/main.cpp
    src/Screen.cpp
    src/MainMenuScreen.cpp
    src/DialogRenderer.cpp
    src/AssetManager.cpp
    src/FontManager.cpp
    src/GameState.cpp        # NEW
    src/NewGameScreen.cpp    # NEW
)
```

---

## Map Generation (Placeholder)

For now, `createNewGame()` generates an empty ocean map:

```cpp
Colonize::Map GameState::generateEmptyOceanMap() {
    Colonize::Map map;
    // Initialize 58x72 grid with all ocean tiles
    for (int y = 0; y < 72; y++) {
        for (int x = 0; x < 58; x++) {
            map.setTile(x, y, Colonize::TerrainFeature::Sea);
        }
    }
    return map;
}
```

For America game type, load `AMER2.MP` using existing `Colonize::Map` parser.

---

## ESC Behavior

Pressing ESC at any sub-screen:
1. Sub-screen returns `SubScreenResult::Cancel`
2. `NewGameScreen::handleEvent()` receives Cancel
3. Returns `ScreenResult::PopScreen`
4. `ScreenManager` pops `NewGameScreen`, resumes `MainMenuScreen`

No partial state cleanup needed—`NewGameScreen` owns all collected settings and is destroyed on pop.

---

## Future Considerations

1. **CustomizeSubScreen UI**: Currently stubbed. Needs slider/button rendering for map parameters. Could use sprites from `CUSTOMIZ.PIK` analysis or custom UI elements.

2. **GameScreen**: Placeholder screen needed to receive the created `GameState` and display the game map. Create stub that shows "Game started" message.

3. **Map Generator**: Replace `generateEmptyOceanMap()` with proper procedural generation using `MapGenParams`.

4. **Starting Units**: `createNewGame()` should create initial ship with colonists at Europe port location.

---

## Implementation Order

1. Create `GameState` class (basic structure, `createNewGame()` with ocean map)
2. Update `ScreenManager` and `Screen` with GameState accessors
3. Add `pushScreen()` helper to `Screen` base class
4. Create `SetupSubScreen` base class
5. Create `DifficultySubScreen` (simplest, good test case)
6. Create `NewGameScreen` with single-phase flow (difficulty only)
7. Test: MainMenu → NewGameScreen → back to MainMenu on ESC
8. Add `NationSubScreen` with flag rendering
9. Add `LeaderNameSubScreen` with text input
10. Add `CustomizeSubScreen` (stubbed, returns defaults)
11. Create stub `GameScreen` to receive completed `GameState`
12. Update `MainMenuScreen` to push appropriate `NewGameScreen` variants
