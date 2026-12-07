# New Game Flow Architecture

> [!NOTE]
> **Implementation Status: Completed**
> The multi-phase new game setup flow is implemented in `src/viceroy/include/screens/NewGameScreen.h` and `src/viceroy/src/screens/NewGameScreen.cpp`. `GameState` is located in `src/viceroy/include/game/GameState.h` and `src/viceroy/src/game/GameState.cpp`, and `MapGenParams` is defined in `src/viceroy/include/game/mapgen/IMapGenerator.h`.

## Overview

`NewGameScreen` orchestrates a multi-phase setup flow over internal `SetupSubScreen` instances, collecting optional world customization parameters (`MapGenParams`), `Difficulty`, `Nation`, and `leaderName`. Upon completion, `NewGameScreen::completeSetup()` creates a `std::unique_ptr<GameState>`, populates the map, tribes, and Turn-0 expeditions, transfers `GameState` ownership to `GameScreen`, and transitions to `GameScreen` via `ScreenResult::SetRootScreen`.

## Architecture

### Component Relationships

```
MainMenuScreen
    │
    └──► NewGameScreen (Screen on ScreenManager stack)
              │
              ├── owns active SetupSubScreen instance (not on ScreenManager stack)
              ├── collects: MapGenParams, Colonize::Difficulty, Colonize::Nation, leaderName
              │
              └──► completeSetup(): creates std::unique_ptr<GameState>
                        ├── America: loads AMER2.MP (or shows @LOADERROR dialog on failure)
                        ├── NewWorld / CustomWorld: MapGeneratorRegistry (ClassicDosMapGenerator)
                        ├── TribePlacementSystem::populateTribes()
                        ├── NewGameSetupSystem::initializeStartingExpeditions()
                        └── constructs GameScreen(std::move(gameState)) -> ScreenResult::SetRootScreen
```

### Phase Flow by Game Type

| Game Type | Phase Sequence |
|-----------|----------------|
| `NewWorld` | `SelectDifficulty` -> `SelectNation` -> `EnterName` -> random `MapGenParams` via `IMapGenerator::createRandomParams()` -> `GameScreen` |
| `America` | `SelectDifficulty` -> `SelectNation` -> `EnterName` -> load `AMER2.MP` -> `GameScreen` |
| `CustomWorld` | `Customize` -> `SelectDifficulty` -> `SelectNation` -> `EnterName` -> `ClassicDosMapGenerator::generate()` -> `GameScreen` |

---

## Core Components

### 1. `GameState` (`src/viceroy/include/game/GameState.h`, `src/viceroy/src/game/GameState.cpp`)

Mutable runtime state mirroring `Colonize::SaveGame` with dynamic `mapSizeX x mapSizeY` map storage:

```cpp
class GameState {
public:
    static std::unique_ptr<GameState> createNewGame(
        Colonize::Difficulty difficulty,
        Colonize::Nation nation,
        const std::string& leaderName,
        int mapWidth = Colonize::MAP_WIDTH,
        int mapHeight = Colonize::MAP_HEIGHT,
        bool initializeEmptyMap = true
    );

    static std::unique_ptr<GameState> loadFromSaveGame(const Colonize::SaveGame& save);
    Colonize::SaveGame toSaveGame() const;
    // ...
};
```

`NewGameScreen::completeSetup()` passes `initializeEmptyMap = false` since either `AMER2.MP` or the selected `IMapGenerator` immediately populates the 4 map layers, before `TribePlacementSystem::populateTribes()` and `NewGameSetupSystem::initializeStartingExpeditions()` populate Turn-0 tribes, villages, Braves, and starting European expeditions.

### 2. `MapGenParams` (`src/viceroy/include/game/mapgen/IMapGenerator.h`)

```cpp
struct MapGenParams {
    enum class LandMass { Small = 0, Medium = 1, Large = 2 };
    enum class LandForm { Archipelago = 0, Normal = 1, Continents = 2 };
    enum class Temperature { Cold = 0, Temperate = 1, Warm = 2 };
    enum class Climate { Arid = 0, Normal = 1, Wet = 2 };

    LandMass landMass = LandMass::Medium;
    LandForm landForm = LandForm::Normal;
    Temperature temperature = Temperature::Temperate;
    Climate climate = Climate::Normal;

    int width = Colonize::MAP_WIDTH;
    int height = Colonize::MAP_HEIGHT;

    std::string generatorId = "classic_dos";
    std::optional<uint32_t> seed;
    std::unordered_map<std::string, int> extraParams;
};
```

### 3. `SetupSubScreen` & Sub-Screens (`src/viceroy/include/screens/NewGameScreen.h`, `src/viceroy/src/screens/NewGameScreen.cpp`)

`SetupSubScreen` inherits from `Screen` (gaining `drawTextVirtual`, `getColor`, `getGameData`, `getLabelManager`, `getDialogManager`, etc.) and exposes:
- `virtual void onEnter()` (via `Screen`)
- `virtual SubScreenResult handleSubScreenEvent(const SDL_Event& event) = 0` (`Continue`, `Complete`, `Cancel`)
- `virtual void render(SDL_Renderer* renderer)` (via `Screen`)

| Class | Background | UI & Behavior | Result Type |
|-------|------------|---------------|-------------|
| `CustomizeSubScreen` | `CUSTOMIZ.PIK` | Interactive 4×3 grid with click & arrow/WASD navigation, option indicators, and click/enter confirmation | `MapGenParams` |
| `DifficultySubScreen` | `DIFFICUL.PIK` | Selection boxes over background + `@DIFFICULTY` hotkeys/dialog | `Colonize::Difficulty` |
| `NationSubScreen` | `NATIONS.PIK` | Colored nation selection borders (`GameData::getCountries()`/`PaletteIndex`) and `@MISC[173..176]` national advantage labels | `Colonize::Nation` |
| `LeaderNameSubScreen` | `WOODPANL.PIK` | `@LEADERNAME` text-input dialog pre-filled from `GameData::getLeaders()` (with fallback defaults) | `std::string` |

### 4. ESC & Error Handling

- Pressing `ESC` on any `SetupSubScreen` returns `SubScreenResult::Cancel`; `NewGameScreen::handleEvent()` returns `ScreenResult::PopScreen` back to `MainMenuScreen`.
- If loading `AMER2.MP` fails during `NewGameType::America`, `NewGameScreen` presents the `@LOADERROR` dialog (`createLoadConfirmationDialog`) and pops back to `MainMenuScreen` when dismissed.
- When `completeSetup()` succeeds, `NewGameScreen` stages `_pendingGameScreen` and `getPendingReplacementScreen()` / `ScreenResult::SetRootScreen` transfers control to `GameScreen`, which owns the `std::unique_ptr<GameState>`.
