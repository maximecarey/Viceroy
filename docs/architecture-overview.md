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

This is a very small bridge layer used by the SDL applications. At the moment it is mostly a texture helper (`RenderedTextTexture`) rather than a broad UI or rendering framework.

### `src/viceroy`

This is the main application layer. It owns:

- SDL startup and event loop
- Screen stack and screen lifecycle
- Dialog state and dialog rendering
- Asset and font managers
- Runtime `GameState`
- Map viewport rendering and interaction
- Save-file-to-runtime conversion

The screen system is the main composition point. Shared services are created in `main.cpp`, injected into `ScreenManager`, and then pushed into each screen instance.

Important files:

- `src/main.cpp`
- `include/Screen.h`
- `src/Screen.cpp`
- `include/Dialog.h`
- `include/AssetManager.h`
- `include/GameState.h`
- `src/screens/GameScreen.cpp`

### `src/viewer`

This is a separate SDL application focused on inspection rather than gameplay. It reuses the `colonize` parsers directly, then implements its own rendering path in `SDLViewer`.

It currently supports:

- `.PIK`, `.SS`, `.FF`
- animation text files (`OPENING.TXT`, `CLOSING.TXT`, `WOODCUT.TXT`)
- `.MP` and `.SAV` map-style rendering
- palette viewing/export support

Important files:

- `src/main.cpp`
- `src/AssetViewer.cpp`
- `src/SDLViewer.cpp`

### `tools`

This folder contains one wired debugging tool (`font_inspector`) plus several standalone exploratory C++ sources that are not currently connected to the build.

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
3. Create `FontManager` and load standard fonts plus the default palette.
4. Load `Colonize::GameData` from the assets directory.
5. Create `DialogManager` and initialize it from `GameData::getGameText()`.
6. Create `LabelManager` and initialize it from `GameData::getLabels()`.
7. Create `DialogRenderer`, inject the global palette, and attach `FontManager`.
8. Create `AssetManager`, initialize it with renderer/assets path, then pass in the default palette.
9. Create `TextCache`.
10. Create `ScreenManager`, inject all shared services, and inject the global palette.
11. Push `MainMenuScreen` and enter the main SDL event/update/render loop.

Note: palette initialization is now treated as mandatory for startup. If the default palette cannot be loaded, `viceroy` exits with an error instead of continuing in a degraded color mode.

## Viceroy Runtime Structure

### Shared Managers

The main shared runtime services are:

| Service | Responsibility |
|---------|----------------|
| `FontManager` | Load and cache fonts |
| `DialogManager` | Build runtime dialogs from GameData-backed entries or in-memory dialog specs |
| `DialogRenderer` | Render dialog state to SDL |
| `LabelManager` | Build section lookups from GameData-backed label entries |
| `AssetManager` | Load/cached converted picture and sprite textures |
| `TextCache` | Cache rendered text textures by font/color/scale |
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

The `viewer` executable is much thinner than `viceroy`.

Flow:

1. `viewer/src/main.cpp` parses the CLI arguments.
2. `AssetViewer` infers the asset type from the path/extension.
3. For map and save files, `SDLViewer` uses dedicated map rendering.
4. For pictures, sprite sheets, and fonts, the file is opened as `MadsPack` and handed to an `SDLViewer::view*` method.
5. The viewer maintains its own SDL window, renderer, palette, zoom state, scrolling state, and sprite caches.

The viewer is intentionally useful as a debugging tool, but it is not just a thin shell over `viceroy` services; it duplicates part of the frontend asset/rendering stack.

## Current Extension Points

These are the cleanest places to extend the architecture as it exists today:

- Add new binary/text formats in `src/colonize`
- Add new screens in `src/viceroy/src/screens`
- Extend `GameState` for runtime gameplay logic
- Extend `GameData` when more `NAMES.TXT`-style sections are needed
- Reuse `AssetManager` and `DialogRenderer` when adding more `viceroy` UI surfaces

## Architectural Notes

The project already has a useful separation between parsing and presentation. The biggest gaps are not in the overall module split, but in the frontend/runtime consistency:

- duplicated palette and texture conversion logic between `viewer` and `viceroy`
- mixed ownership of structured text data across `GameData`, `DialogManager`, and `LabelManager`
- raw cached texture pointers in screen code
- several loaders expecting assets that are not currently present in `assets/`

Those issues are described in more detail in `docs/codebase-inconsistencies.md`.