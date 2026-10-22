# Architecture Overview

## Purpose

This document describes the architecture that exists in the repository today, based on the current CMake targets and the runtime code in `src/`. It is intended to complement the format-specific notes already present in `docs/` by answering three questions:

1. How is the project split into modules?
2. How do the build targets depend on each other?
3. What are the main runtime flows in `viceroy` and `viewer`?

## Top-Level Modules

The repository currently builds four logical components.

| Component | Location | Role | Dependencies |
|-----------|----------|------|--------------|
| `colonize` | `src/colonize` | Pure C++17 parsing and data-model library for original game assets and text data | None |
| `sdlutil` | `src/sdlutil` | Small SDL helper layer shared by SDL frontends | `colonize`, SDL2 |
| `viceroy` | `src/viceroy` | Main game/runtime executable with screen stack, dialogs, map view, and shared managers | `sdlutil`, SDL2 |
| `viewer` | `src/viewer` | Asset inspection/export tool for formats and maps/save files | `sdlutil`, SDL2 |

The top-level build graph in `CMakeLists.txt` is:

```mermaid
graph TD
    A[colonize] --> B[sdlutil]
    B --> C[viceroy]
    B --> D[viewer]
    A --> E[tools]
```

## Directory Responsibilities

### `src/colonize`

This is the domain and binary-format layer. It owns:

- MadsPack/FAB decompression
- Binary asset parsers for pictures, sprite sheets, fonts, maps, animations, and save games
- Text parsing for `GAME.TXT`-style structured files
- Structured game constants in `GameData`

Key design trait: this module does not depend on SDL and generally returns plain C++ data structures.

Important files:

- `include/colonize/MadsPack.h`
- `include/colonize/TextParser.h`
- `include/colonize/GameData.h`
- `include/colonize/SaveGame.h`
- `include/colonize/Map.h`

### `src/sdlutil`

This is a shared SDL helper layer used by the SDL frontends (`viceroy` and `viewer`). It owns:

- Unified 256-color indexed-to-RGB surface and hardware texture conversion (`TextureUtils`) with precomputed 256-color lookup tables (LUT) and alpha transparency rules
- Text rendering helper (`RenderedTextTexture`)

### `src/viceroy`

This is the main application layer. It owns:

- SDL startup and 60 FPS capped event loop
- Screen stack and screen lifecycle
- Dialog state and dialog rendering
- Asset, font, and sound managers
- Runtime `GameState`
- Map viewport rendering, camera control, and interaction
- Save-file-to-runtime conversion

The codebase is organized into focused subdirectories:

- `widgets/`: UI widgets and map viewport subcomponents (`MapViewportWidget`, `MapCameraController`, `RoadRenderer`, `TerrainBlender`, `MiniMapWidget`, `SidePanelWidget`, `Dialog`, `GameMenu`)
- `rendering/`: Visual presentation renderers, animation compositor, text caching, and drawing utilities (`DialogRenderer`, `EntityRenderer`, `AnimationCompositor`, `LabelManager`, `RenderUtils`, `TextCache`)
- `managers/`: Resource management and audio subsystem (`AssetManager`, `FontManager`, `SoundManager`)
- `game/`: Game state, persistence, and domain simulation engines:
  - `GameState`: Runtime state mirroring binary save files
  - `GameAction`: Action/command reducer types
  - `SaveGameLoader` / `SaveSlotEnumerator`: Savegame parsing and enumeration
  - `MovementSystem`: Sub-points movement expenditure ($1\text{ MP} = 3\text{ subpoints}$), dynamic terrain cost querying (`NAMES.TXT @UNFORESTED`, `@FORESTED`, `@OTHER`), road/river discounts ($\frac{1}{3}\text{ MP}$), guaranteed 1-step rule, passability constraints (land units barred from water; naval units entering only friendly coastal colonies), 8-directional A* pathfinding, and field transport boarding/disembarkation
  - `MovementAnimationConstants`: Pacing timings for world map unit translation ($0.500\text{s}$ standard, $0.250\text{s}$ fast piece slide, derived from MS-DOS 16-pixel stride loop over 608.77 Hz PIT ticks) and inter-step pause ($0.200\text{s}$, 120 PIT ticks)
  - `FogOfWarSystem`: Dynamic sight radius evaluation ($3\times3$ standard, $5\times5$ Scout or *Hernando de Soto*), Layer 3 upper nibble bitmask visibility updates (`0x10 << nation`), and New World landfall event detection
  - `UnitActionSystem`: Unit orders (`NAMES.TXT @ORDERS`: Sentry, Fortify, Build Road, Plow, Clear Forest, Wait, Disband, and multi-turn GoTo orders with destination coordinates in `UnitData`), Pioneer improvement turns and tool consumption, and active unit turn cycling
  - `ExplorationSystem`: Lost City Rumor mathematical determination (`prime`, `lcr` offsets), risk/reward resolution (`@LOSTCITY1..9`, `@SCREWED`, `@BURIAL1..3`), exploration advisor portrait (`MSS3.SS`, fur trapper holding musket horizontally), authentic audio cues, and *Hernando de Soto* negative outcome immunity
  - `DialogRenderer`: Modal dialog rendering, option navigation, text wrapping, and data-driven portrait overlay positioning (`VICEROY.EXE` `0x6D1AE`–`0x6D320`) supporting left-aligned (Naval `MSS0.SS`), centered (Foreign `MSS2.SS`, Exploration `MSS3.SS`, Religious `MSS4.SS`, Colony `MSS5.SS`), and right-aligned (Military `MSS1.SS`, English Mayor `MYR0.SS`) portraits with asset-driven vertical and horizontal overlap math onto dialog frames.
- `screens/`: Screen stack implementations (`MainMenuScreen`, `GameScreen`, `EuropeScreen`, etc.)

Important files:

- `src/main.cpp`
- `include/Screen.h` / `src/Screen.cpp`
- `include/widgets/Dialog.h`
- `include/widgets/MapViewportWidget.h`
- `include/widgets/MapCameraController.h`
- `include/widgets/RoadRenderer.h`
- `include/widgets/TerrainBlender.h`
- `include/managers/AssetManager.h`
- `include/managers/SoundManager.h`
- `include/game/GameState.h`
- `include/game/MovementSystem.h`
- `include/game/MovementAnimationConstants.h`
- `include/game/FogOfWarSystem.h`
- `include/game/UnitActionSystem.h`
- `include/game/ExplorationSystem.h`
- `include/rendering/DialogRenderer.h`
- `src/screens/GameScreen.cpp`

### `src/viewer`

This is a separate SDL application focused on inspection and debugging rather than gameplay. It reuses the `colonize` parsers and `sdlutil` texture conversions directly.

`SDLViewer` is built around the Strategy Pattern (`ViewerContext`), delegating mode-specific rendering and input handling to dedicated strategy classes located in `strategies/`:

- `PaletteViewer`: 256-color VGA palette inspection, color swatches, and RGB values
- `PictureViewer`: `.PIK` picture display and transparency toggles
- `SpriteViewer`: Sprite sheet browsing, frames, and anchor points
- `FontViewer`: ASCII glyph grids and sample text rendering
- `AnimationViewer`: Cutscene animation sequences (`OPENING.TXT`, `CLOSING.TXT`, `WOODCUT.TXT`)
- `MapViewer`: `.MP` and `.SAV` map-style rendering and PNG export
- `AudioViewer`: Waveform visualization and digitized sound effect playback (`COLDIG.BIN`)

Important files:

- `src/main.cpp`
- `src/AssetViewer.cpp`
- `include/SDLViewer.h` / `src/SDLViewer.cpp`
- `include/strategies/ViewerContext.h`
- `include/strategies/` (strategy headers)
- `src/strategies/` (strategy implementations)

### `tools`

This folder contains wired diagnostic executables configured in CMake (`font_inspector`, `check_font`, `compare_sprites`, `find_colors`).

## Dependency Layers

The codebase is generally arranged in the following layers:

```mermaid
graph TD
    A[Original assets] --> B[colonize parsers and data types]
    B --> C[sdlutil helpers]
    C --> D[viceroy runtime]
    C --> E[viewer runtime]
```

In practice, the layering is mostly clean between `colonize` and the SDL applications. The main architectural tension today is that both SDL applications implement their own texture/palette handling instead of sharing a single frontend asset pipeline.

## Viceroy Startup Flow

`src/viceroy/src/main.cpp` is the composition root for the game executable.

Startup sequence:

1. Parse optional assets path argument, defaulting to `assets/`.
2. Initialize SDL window and renderer.
3. Initialize `SoundManager` (audio subsystem with 16 mixing channels and General MIDI sequencer) and load `COLDIG.BIN` and `GSOUND.COL`.
4. Create `FontManager` and load standard fonts plus the default palette.
5. Load `Colonize::GameData` from the assets directory.
6. Create `DialogManager` and initialize it from `GameData::getGameText()`.
7. Create `LabelManager` and initialize it from `GameData::getLabels()`.
8. Create `DialogRenderer`, inject the global palette, and attach `FontManager`.
9. Create `AssetManager`, initialize it with renderer/assets path, then pass in the default palette.
10. Create `TextCache`.
11. Create `ScreenManager`, inject all shared services (including `SoundManager`), and inject the global palette.
12. Push `MainMenuScreen` and enter the main SDL event/update/render loop (capped at 60 FPS).

Note: palette initialization is now treated as mandatory for startup. If the default palette cannot be loaded, `viceroy` exits with an error instead of continuing in a degraded color mode.

## Viceroy Runtime Structure

### Shared Managers

The main shared runtime services are:

| Service | Responsibility |
|---------|----------------|
| `FontManager` | Load and cache pre-decoded fonts (`FONTTINY.FF`, etc.) |
| `SoundManager` | Cross-platform digital audio mixing (`COLDIG.BIN` 35 SFX) and MIDI soundtrack playback (`GSOUND.COL` 37 tracks) |
| `DialogManager` | Build runtime dialogs from GameData-backed entries or in-memory dialog specs |
| `DialogRenderer` | Render dialog state to SDL |
| `LabelManager` | Build section lookups from GameData-backed label entries |
| `AssetManager` | Load/cache converted picture and sprite textures |
| `TextCache` | Cache rendered text textures with zero-allocation `std::string_view` lookups |
| `ScreenManager` | Own shared runtime palette and expose palette-index color lookup to screens |
| `GameData` | Structured gameplay/reference data from text assets |

### Screen Stack

`ScreenManager` owns a stack of `Screen` objects. Each screen gets injected shared services and the shared runtime palette. For UI code, palette-index color access goes through `ScreenManager::getColor(index)` which returns `SDL_Color`.

The main control loop is:

```mermaid
sequenceDiagram
    participant SDL
    participant Main as main.cpp
    participant SM as ScreenManager
    participant S as Current Screen
    SDL->>Main: poll event
    Main->>SM: handleEvent(event)
    SM->>S: handleEvent(event)
    S-->>SM: ScreenResult
    Main->>SM: update(deltaTime)
    SM->>S: update(deltaTime)
    Main->>SM: render(renderer)
    SM->>S: render(renderer)
```

Current screen implementations include:

- `MainMenuScreen`
- `LoadGameScreen`
- `NewGameScreen`
- `GameScreen`
- `EuropeScreen`
- `OpeningCinematicScreen`
- `ClosingCelebrationScreen`
- `WoodcutScreen`
- `DeclarationSignatureScreen`
- `KingAudienceScreen`
- `StaticBackgroundScreen`
- `StubScreen`

### GameScreen as the Current Play Surface

`GameScreen` is currently the closest thing to a central gameplay shell. On entry it:

1. Sets a wood-tile background.
2. Initializes menu state from `GameData::getMenu()` if available.
3. Binds `MapViewportWidget` to the current `GameState`.
4. Registers dialog callbacks.
5. Updates menu enablement state.

During play it multiplexes three UI layers:

- modal dialogs
- top-of-screen game menu
- map viewport interaction

Dialog creation supports two modes:

- text-backed dialogs created from parsed entries loaded through `GameData`
- programmatic dialogs created from in-memory specifications (no text entry required)

## Data Ownership Model

There are three important state categories in the current design:

| Category | Owner | Purpose |
|----------|-------|---------|
| Asset/source data | `colonize` parsers and `GameData` | Immutable or mostly immutable structured content loaded from files |
| Runtime UI/application services | managers in `viceroy` | Shared frontend services and caches |
| Runtime game state | `Viceroy::GameState` | Mutable state for an active session |

`GameState` mirrors the binary save-game layout fairly closely. It can be created from a `Colonize::SaveGame` and converted back to one. The intent is to keep runtime gameplay state and serialization state aligned enough for direct loading/saving.

See also:

- `docs/game-state.md`
- `docs/game-data-reference.md`
- `docs/terrain-rendering-spec.md`

## Viewer Runtime Flow

The `viewer` executable is built around the Strategy Pattern:

Flow:

1. `viewer/src/main.cpp` parses CLI arguments and resolves asset paths.
2. `AssetViewer` detects the asset format from file extension or content header.
3. `SDLViewer` initializes SDL, the shared palette, text cache, and instantiates the dedicated strategy matching the asset:
   - `MapViewer` for `.MP` maps and `.SAV` savegames
   - `SpriteViewer` for `.SS` sprite sheets
   - `PictureViewer` for `.PIK` images
   - `FontViewer` for `.FF` fonts
   - `AnimationViewer` for `.MOV` and `.TXT` animation scripts
   - `PaletteViewer` for `.PAL` palettes
   - `AudioViewer` for `COLDIG.BIN` sound archives
4. Strategy delegates rendering and events through `ViewerContext`.

## Current Extension Points

These are the cleanest places to extend the architecture as it exists today:

- Add new binary/text formats in `src/colonize`
- Add new screens in `src/viceroy/src/screens`
- Extend `GameState` for runtime gameplay logic
- Extend `GameData` when more `NAMES.TXT`-style sections are needed
- Add new viewer modes by implementing a strategy in `src/viewer/include/strategies/`

## Core Design Principles

### 1. Palette-Driven Color Rendering
All colors used across the user interface, widgets, dialogs, borders, text, and graphics must originate from the 256-color VGA palette (`VICEROY.PAL` / `PaletteConstants.h` / `ScreenManager` global palette). Never introduce hardcoded ad-hoc RGB/RGBA values in application code.

### 2. Data-Driven Architecture (Zero Hardcoding Policy)
All gameplay parameters, entity statistics, costs, formulas, text strings, and dialogs must be dynamically loaded from the original game assets (`NAMES.TXT`, `GAME.TXT`, `LABELS.TXT`, `MENU.TXT`, `PEDIA.TXT`, `COLONY.TXT`, `TRIBE.TXT`) via `Colonize::GameData` and `Colonize::TextParser`:
- **Tile production & yields:** `NAMES.TXT` (`@UNFORESTED`, `@FORESTED`, `@OTHER`)
- **Building productions & prerequisites:** `NAMES.TXT` (`@BUILDING`)
- **Unit production & attributes:** `NAMES.TXT` (`@UNIT`)
- **Commodity economics:** `NAMES.TXT` (`@CARGO`)
- **Professions & skill training:** `NAMES.TXT` (`@PROFESSION`)
- **Dialogs, alerts & notifications:** `GAME.TXT` and `LABELS.TXT`
- **Encyclopedia articles:** `PEDIA.TXT`

Tables in documentation and manuals serve as validation and unit test baselines, not hardcoded source constants.

### 3. Living Documentation Policy
Whenever project rules, architectural guidelines, or game mechanisms are added or modified, all relevant documents under `docs/` must be updated immediately to prevent stale documentation.

---

## Architectural Notes

The project maintains a clear separation between binary decoding and presentation:

- Unified texture conversion pipeline in `src/sdlutil/TextureUtils` shared by both `viceroy` and `viewer`.
- Screen lifecycle managed via deferred replacement in `ScreenManager` avoiding use-after-free risks during transitions.
- Zero-allocation `std::string_view` transparent cache lookups in `TextCache`.
- Dedicated viewer strategies decoupling disparate format inspection from main window loop.

Remaining design areas under active enhancement:
- Decoupling hardcoded transparency file names in `AssetManager`
- Extending in-game simulation logic on top of `GameState`

Those issues are described in more detail in `docs/codebase-inconsistencies.md`.