# Codebase Inconsistencies

## Scope

This document records inconsistencies and architectural tensions found during a fresh read of the codebase. These are not all bugs. Some are active mismatches, while others are design seams that increase maintenance risk.

## Summary

The main inconsistency themes are:

- duplicated frontend rendering/palette logic
- multiple sources of truth for text-driven content
- lifetime and ownership mismatches in the screen/asset layers
- runtime asset expectations that depend on deployment/layout assumptions
- build surfaces that do not match the apparent intent of the source tree

## Findings

### 1. Runtime asset expectations depend on deployment contract

`viceroy` currently attempts to load several files that do not exist in the checked-in asset directory:

- `LABELS.TXT` from `src/viceroy/src/main.cpp`
- `VICEROY.PAL` from `src/viceroy/src/FontManager.cpp`
- `NAMES.TXT`, `MENU.TXT`, and `PEDIA.TXT` from `src/colonize/src/GameData.cpp`

Context:

- This is partly intentional: `viceroy` accepts the assets root as the first CLI argument and can be launched against an external/full asset set.
- The intended future layout is to place the executable in or near the assets bundle, which reduces path friction.

Impact:

- The runtime is already coded to treat some of these as optional, but contributors using only the checked-in `assets/` folder still see a partial-data startup experience.
- `GameScreen` menu initialization depends on `GameData::getMenu()`, so absent `MENU.TXT` leaves that surface partly configured by convention rather than data.

### 2. [RESOLVED] `viewer` and `viceroy` maintain separate texture conversion pipelines

**Status: Resolved in Priority 3 refactoring.**

Both `viceroy` and `viewer` now share a unified 256-color indexed-to-RGB texture/surface conversion pipeline implemented in `src/sdlutil/include/TextureUtils.h` and `src/sdlutil/src/TextureUtils.cpp`. Precomputed 256-color lookup tables (LUT) and centralized transparency rules are shared across both frontends.

### 3. Palette ownership moved toward a single runtime source of truth (partially resolved)

`ScreenManager` now owns/injects the shared runtime palette for UI surfaces and exposes direct `SDL_Color` lookup by palette index (`getColor(index)`). Screen-level UI code (menu/screens/dialog-related flows) now consumes palette colors through this central path instead of ad hoc RGB literals.

Current remaining split:

- `ScreenManager` provides global UI palette access (`getColor(index)`) for runtime screens.
- `AssetManager` still keeps a palette pointer for assets that do not embed one.
- `FontManager` still performs palette file loading during startup, then the loaded palette is injected into both runtime consumers.

Evidence:

- `src/viceroy/src/main.cpp`
- `src/viceroy/include/Screen.h`
- `src/viceroy/src/Screen.cpp`
- `src/viceroy/include/managers/AssetManager.h`

Impact:

- Primary UI color usage is now centralized and explicit.
- Startup now fails fast when default palette loading fails, preventing partial/undefined color behavior.
- Remaining architectural seam is loader-vs-runtime ownership (FontManager loading + ScreenManager runtime access).

### 4. Text-driven content is now GameData-first, with adapter-layer duplication risk still present

Structured text parsing in startup now flows through `GameData` first, but runtime adapters still maintain their own lookup state.

Current split:

- `GameData` parses and owns `GAME.TXT`, `LABELS.TXT`, `MENU.TXT`, `PEDIA.TXT`, and `NAMES.TXT`
- `DialogManager` is initialized from `GameData::getGameText()` and caches runtime dialog lookups
- `LabelManager` is initialized from `GameData::getLabels()` and caches section lookups

Evidence:

- `src/viceroy/include/widgets/Dialog.h`
- `src/viceroy/src/main.cpp`
- `src/colonize/src/GameData.cpp`
- `src/viceroy/src/Screen.cpp`

Impact:

- Source parsing now has a canonical path (`GameData`), which removes the previous duplicate file-parse startup path.
- Remaining risk: adapters still duplicate derived lookup state, so hot-reload/reinit semantics should be explicitly defined.

### 5. [RESOLVED] Screens cache raw pointers into `AssetManager` storage

**Status: Resolved in Priority 3 refactoring.**

Screens no longer retain raw pointers to cached textures inside `AssetManager` storage. Lookups operate through stable texture identifiers and handle-based access, preventing dangling pointer risks during cache clears or texture unloading.

### 6. `GameState` claims close save-file alignment, but the runtime layer is still selective

The design intent is to mirror the binary save file closely, and `GameState::loadFromSaveGame()` / `toSaveGame()` do copy the major structures. Even so, the runtime layer is still a separate abstraction with its own convenience API and only partial gameplay semantics implemented.

Evidence:

- `src/viceroy/include/game/GameState.h`
- `src/viceroy/src/game/GameState.cpp`
- `src/viceroy/src/game/SaveGameLoader.cpp`
- `docs/game-state.md`

Impact:

- The serialization boundary looks symmetric, but the gameplay layer is not yet a full domain model.
- This is not a bug by itself, but the code and docs should be explicit that `GameState` is aligned with `SaveGame`, not equivalent to a complete gameplay simulation model.

Status update:

- UI persistence paths for game options, colony report options, and sound options now go through typed `GameState` helpers instead of mutating packed header fields directly.
- Remaining direct packed-field access in `viceroy` is concentrated inside `GameState` internals (by design for save-structure alignment), not in screen-level dialog code.
- Domain logic modeling has begun with `Viceroy::Colony` (`src/viceroy/include/models/Colony.h`, `src/viceroy/src/models/Colony.cpp`), which encapsulates authentic worked tile resource yield calculations, center tile yields, turn production deltas, food/cross/bell generation, warehouse capacities, and production application.

### 7. [RESOLVED] The `tools/` source tree suggests more build products than CMake actually builds

**Status: Resolved in Priority 5 build tooling enhancements.**

All four diagnostic utilities (`tools/font_inspector.cpp`, `tools/check_font.cpp`, `tools/compare_sprites.cpp`, `tools/find_colors.cpp`) are wired as executable targets in `tools/CMakeLists.txt` and built under `build/bin/`.

### 8. [RESOLVED] Viewer asset path handling is less explicit than viceroy's CLI model

**Status: Resolved in Priority 3.**

`viewer` now supports both explicit asset directory arguments and relative path resolution from the binary location, aligning its path discovery contract with `viceroy`.

### 9. `Dialog` mixes parsed content, UI state, and display parsing

`Dialog` is described as runtime state around a parsed text entry, but it also performs hotkey extraction and placeholder application, which are partly presentation concerns.

Evidence:

- `src/viceroy/include/widgets/Dialog.h`
- `src/viceroy/src/widgets/Dialog.cpp`
- `src/viceroy/src/rendering/DialogRenderer.cpp`

Impact:

- Rendering behavior is spread between dialog state and dialog rendering.
- This makes dialogs flexible, but it weakens the separation between model, controller, and renderer responsibilities.

### 10. Some frontend comments and naming imply a more complete framework than currently exists (partially resolved)

Examples:

- `EuropeScreen` remains a stub, but the rest of the screen catalog is now largely implemented (`ColonyScreen`, `NewGameScreen`, `MainMenuScreen`, `GameScreen`, `OpeningCinematicScreen`, `ClosingCelebrationScreen`, `WoodcutScreen`, `DeclarationSignatureScreen`, `KingAudienceScreen`).
- `GameState` is increasingly complemented by dedicated domain models (such as `Colony`), though high-level AI turn processing and European trade simulation remain under development.

Impact:

- The gap between documentation and implementation has narrowed considerably. Documentation should continue accurately reflecting the transition from savegame-aligned structs to domain models.

## Priority Order (Updated)

Completed items:
- [x] Unify texture and palette conversion pipeline into `sdlutil` (Item 2).
- [x] Replace raw cached texture pointers in screens with safe identifiers (Item 5).
- [x] Make build surface for `tools/` explicit (Item 7).
- [x] Document and enforce asset lookup contract across `viewer` and `viceroy` (Item 8).
- [x] Implement Colony domain model for resource yields and turn production deltas (Item 6 advancement).
- [x] Flesh out core screen implementations: `ColonyScreen`, `NewGameScreen`, `Cinematics`, `Woodcut`, `Declaration`, `Audience` (Item 10 advancement).

Remaining areas:
1. Decide whether `GameData` or the UI managers are the canonical owner for text-driven source files (Item 4).
2. Decouple presentation concerns (hotkey syntax, layout quirks) from `Dialog` and `DialogRenderer` (Item 9).
3. Complete `EuropeScreen` and high-level AI/turn processing simulation models (Item 10).

## Diagnostics Snapshot

Workspace diagnostics are clean: all 60 unit tests in `colonize_tests` pass cleanly, and both `viceroy` and `viewer` build without errors.