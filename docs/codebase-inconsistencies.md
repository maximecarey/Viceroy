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

### 4. [RESOLVED] Text-driven content canonical ownership formalized

**Status: Resolved as core architectural principle.**

`Colonize::GameData` is the single canonical owner and single source of truth for all text and game data assets (`GAME.TXT`, `LABELS.TXT`, `MENU.TXT`, `PEDIA.TXT`, `NAMES.TXT`, `COLONY.TXT`, `TRIBE.TXT`).
UI managers (`DialogManager`, `LabelManager`) act strictly as stateless or thin view adapters querying `GameData`. No game constants or user-facing strings are permitted to be hardcoded in C++ source files.

Evidence:
- `src/viceroy/include/widgets/Dialog.h`
- `src/viceroy/src/main.cpp`
- `src/colonize/src/GameData.cpp`
- `docs/gameplay-mechanics-epics-stories.md`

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
- Domain logic modeling has progressed substantially across `Viceroy::Colony` (`src/viceroy/include/models/Colony.h`), `MovementSystem`, `FogOfWarSystem`, `UnitActionSystem`, `ExplorationSystem`, `TurnSystem`, `CongressSystem`, `NativeSystem`, and `LaborAdviserScreen`, completing Epic 1 (World Map Movement & Exploration), Epic 2 (Colony Management & Economic Simulation), Epic 3 (European Port & Global Commerce), Epic 4 (Continental Congress & Founding Fathers), Epic 5 (Native American Tribes & Diplomacy), and Epic 9 (Turn Lifecycle & Woodcut Events). Full domain service architecture is specified in `docs/gameplay-mechanics-epics-stories.md`.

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

### 10. [RESOLVED] Gameplay simulation roadmap established

**Status: Fully specified in `docs/gameplay-mechanics-epics-stories.md`.**

The roadmap from visual presentation to complete, interactive Colonization gameplay has been fully inventoried across 12 Epics and 60+ User Stories with detailed acceptance criteria covering unit movement, economics, European commerce, Congress, diplomacy, combat, revolution, and AI.

### 11. Decentralized pixel multipliers (`320x200` scale calculations)

Pixel scaling factors are currently computed independently in multiple subsystems rather than coming from one centralized display scaling configuration.

Evidence:

- `src/viceroy/src/Screen.cpp` (`getScaleX()`, `getScaleY()`, `getScaleFactors()` dividing renderer output by `320.0f` / `200.0f`)
- `src/viceroy/src/rendering/DialogRenderer.cpp` (independent `_scaleX` / `_scaleY` cached on `setScreenSize`)
- `src/viceroy/src/widgets/MapViewportWidget.cpp` and `src/viceroy/src/widgets/MapCameraController.cpp` (local `/ 320.0f` and `/ 200.0f` math, plus mixed `SDL_GetWindowSize` and `SDL_GetRendererOutputSize` calls)
- `src/viceroy/src/screens/OpeningCinematicScreen.cpp`, `KingAudienceScreen.cpp`, `WoodcutScreen.cpp`, and `DeclarationSignatureScreen.cpp` (local letterbox scaling vs stretched scaling in standard sub-screens)

Impact & Planned Resolution:

- Non-16:10 window sizes stretch UI/map pixels horizontally or vertically (aside from `SidePanelWidget`, which now anchors to the right edge with panel-relative offsets).
- Planned for Post-1.0 unification in [`docs/display-scaling-and-zoom-roadmap.md`](display-scaling-and-zoom-roadmap.md) (centralized `DisplayMetrics`, independent `uiScale`, aspect-corrected smooth map zoom, and fullscreen/windowed sub-screen presentation).

## Priority Order (Updated)

Completed items:
- [x] Unify texture and palette conversion pipeline into `sdlutil` (Item 2).
- [x] Formalize `Colonize::GameData` as canonical owner of all text & game data (Item 4).
- [x] Replace raw cached texture pointers in screens with safe identifiers (Item 5).
- [x] Make build surface for `tools/` explicit (Item 7).
- [x] Document and enforce asset lookup contract across `viewer` and `viceroy` (Item 8).
- [x] Implement `Colony` domain model for resource yields, turn production deltas, citizen assignment, construction, and education (Item 6 advancement).
- [x] Establish Master Gameplay Roadmap with 12 Epics and 60+ Stories (Item 10).
- [x] Execute Phase 1 & Phase 2 of Master Gameplay Roadmap: World Map Unit Movement, Pathfinding & Exploration (Epic 1), Colony Management & Economic Simulation (Epic 2), and Turn Lifecycle & Woodcut Events (Epic 9).
- [x] Execute Phase 3 & Phase 4 of Master Gameplay Roadmap: European Port & Maritime Commerce (Epic 3), and Continental Congress & Founding Fathers (Epic 4).
- [x] Execute Phase 5 of Master Gameplay Roadmap: Native American Diplomacy, Trade, Missions & Alarm (Epic 5).
- [x] Execute Phase 6 of Master Gameplay Roadmap: Combat Resolution, Military Warfare & Naval Engagements (Epic 6).
- [x] Progress on Phase 9: Implement Continental Congress Activities (`F3` / `CongressScreen`) and Labor Adviser Report (`F4` / `LaborAdviserScreen`) (Epic 10 advancement).

Remaining areas:
1. Decouple presentation concerns (hotkey syntax, layout quirks) from `Dialog` and `DialogRenderer` (Item 9).
2. Execute Phase 7+ of Master Gameplay Roadmap: War of Independence (Epic 7), AI Simulation (Epic 8), and remaining Adviser Reports, Colonizopedia & Trade Routes (Epics 10–12).
3. Unify pixel multipliers (`320x200` scaling), smooth map zoom, and windowed sub-screen presentation for Post-1.0 (Item 11; [`docs/display-scaling-and-zoom-roadmap.md`](display-scaling-and-zoom-roadmap.md)).

## Diagnostics Snapshot

Workspace diagnostics are clean: all 8 automated CTest suites (`colonize_tests`, `movement_tests`, `turn_tests`, `colony_founding_tests`, `congress_tests`, `labor_adviser_tests`, `native_tests`, `combat_tests`) pass cleanly, and `viceroy`, `viewer`, and `tools` build without errors.