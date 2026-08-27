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

### 2. `viewer` and `viceroy` maintain separate texture conversion pipelines

`viceroy` uses `AssetManager` to convert indexed assets into cached SDL textures. `viewer` uses its own conversion logic inside `SDLViewer`.

Evidence:

- `src/viceroy/include/AssetManager.h`
- `src/viceroy/src/AssetManager.cpp`
- `src/viewer/src/SDLViewer.cpp`

Impact:

- Transparency rules, palette fallback behavior, and future rendering fixes can diverge between the two frontends.
- The project already has a good parser boundary in `colonize`; the duplicated conversion layer weakens the frontend boundary.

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
- `src/viceroy/include/AssetManager.h`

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

- `src/viceroy/include/Dialog.h`
- `src/viceroy/src/main.cpp`
- `src/colonize/src/GameData.cpp`
- `src/viceroy/src/Screen.cpp`

Impact:

- Source parsing now has a canonical path (`GameData`), which removes the previous duplicate file-parse startup path.
- Remaining risk: adapters still duplicate derived lookup state, so hot-reload/reinit semantics should be explicitly defined.

### 5. Screens cache raw pointers into `AssetManager` storage

`Screen` stores raw pointers to cached textures/sprite sheets returned by `AssetManager`. Those pointers refer to objects stored inside internal maps.

Evidence:

- `src/viceroy/include/Screen.h`
- `src/viceroy/src/Screen.cpp`
- `src/viceroy/include/AssetManager.h`

Impact:

- The current code is safe only while cache lifetime is implicitly longer than every screen that keeps those pointers.
- Any future call to `unloadPicture`, `unloadSpriteSheet`, or `clearCache` could invalidate screen-held pointers.

### 6. `GameState` claims close save-file alignment, but the runtime layer is still selective

The design intent is to mirror the binary save file closely, and `GameState::loadFromSaveGame()` / `toSaveGame()` do copy the major structures. Even so, the runtime layer is still a separate abstraction with its own convenience API and only partial gameplay semantics implemented.

Evidence:

- `src/viceroy/include/GameState.h`
- `src/viceroy/src/GameState.cpp`
- `src/viceroy/src/SaveGameLoader.cpp`
- `docs/game-state.md`

Impact:

- The serialization boundary looks symmetric, but the gameplay layer is not yet a full domain model.
- This is not a bug by itself, but the code and docs should be explicit that `GameState` is aligned with `SaveGame`, not equivalent to a complete gameplay simulation model.

Status update:

- UI persistence paths for game options, colony report options, and sound options now go through typed `GameState` helpers instead of mutating packed header fields directly.
- Remaining direct packed-field access in `viceroy` is concentrated inside `GameState` internals (by design for save-structure alignment), not in screen-level dialog code.

### 7. The `tools/` source tree suggests more build products than CMake actually builds

The `tools/` directory contains four `.cpp` files, but `tools/CMakeLists.txt` only defines the `font_inspector` executable.

Evidence:

- `tools/CMakeLists.txt`
- `tools/check_font.cpp`
- `tools/compare_sprites.cpp`
- `tools/find_colors.cpp`

Impact:

- The repository surface implies a broader debug-tool suite than the build currently exposes.
- Contributors can easily assume those files are maintained entry points when they may actually be ad hoc experiments.

### 8. Viewer asset path handling is less explicit than viceroy's CLI model

`viceroy` treats the asset directory as a configurable root path (first CLI argument). `viewer` takes a direct asset file path from the CLI, but `SDLViewer` still tries to load `VICEROY.PAL` and `FONTTINY.FF` from the current working directory.

Evidence:

- `src/viceroy/src/main.cpp`
- `src/viewer/src/main.cpp`
- `src/viewer/include/SDLViewer.h`
- `src/viewer/src/SDLViewer.cpp`

Impact:

- If both binaries eventually live inside the asset bundle, this likely works in practice.
- The remaining risk is implicitness: behavior depends on launch directory, while `viceroy` exposes its asset-root contract explicitly.

### 9. `Dialog` mixes parsed content, UI state, and display parsing

`Dialog` is described as runtime state around a parsed text entry, but it also performs hotkey extraction and placeholder application, which are partly presentation concerns.

Evidence:

- `src/viceroy/include/Dialog.h`
- `src/viceroy/src/Dialog.cpp`
- `src/viceroy/src/DialogRenderer.cpp`

Impact:

- Rendering behavior is spread between dialog state and dialog rendering.
- This makes dialogs flexible, but it weakens the separation between model, controller, and renderer responsibilities.

### 10. Some frontend comments and naming imply a more complete framework than currently exists

Examples:

- `sdlutil` is named like a general utility layer but currently exposes a very small surface.
- `EuropeScreen` exists, but much of the screen catalog is still stubbed or transitional.
- `GameState` documentation reads as if all game logic already operates on it, while most current code uses it mainly as loaded runtime state plus viewport/menu scaffolding.

Impact:

- This is mostly a documentation/intent mismatch, but it affects how a new contributor will reason about what is already implemented versus what is still scaffolding.

## Priority Order

If the goal is to reduce inconsistency with minimal churn, the highest-value cleanups are:

1. Document and enforce one deployment contract for asset lookup (CLI arg and/or executable-relative), then align `viewer` and `viceroy` to it.
2. Decide whether `GameData` or the UI managers are the canonical owner for text-driven source files.
3. Replace raw cached texture pointers in screens with a safer handle or lookup pattern.
4. Make the build surface for `tools/` explicit: either wire the extra tools or mark them as experimental.
5. Update docs/comments to distinguish implemented gameplay runtime from planned gameplay systems.

## Diagnostics Snapshot

Workspace diagnostics were clean at the time of this pass: no active compiler or language-server errors were reported. The issues above are therefore architectural and consistency observations rather than syntax or type errors.