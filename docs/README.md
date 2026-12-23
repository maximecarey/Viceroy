# Viceroy Documentation Index

Welcome to the technical documentation and reference library for **Viceroy**, an engine reimplementation of *Sid Meier's Colonization* (MicroProse, 1994).

---

## Core Engine Rules & Architectural Principles

All development on Viceroy must adhere to three core principles:

1. **Palette Colors Policy**: All colors across the user interface, dialogs, map tiles, and entity rendering must be taken directly from the 256-color palette (`VICEROY.PAL` / `PaletteConstants.h` / `PaletteIndex`). Never hardcode ad-hoc RGB/RGBA values.
2. **Data-Driven Architecture & Zero Hardcoding Policy**: All numerical gameplay parameters, yields, unit statistics, costs, formulas, cargo market tables, and all UI text/dialogs/labels must be loaded dynamically from the original game assets (`NAMES.TXT`, `GAME.TXT`, `LABELS.TXT`, `MENU.TXT`, `PEDIA.TXT`, `COLONY.TXT`, `TRIBE.TXT`) via `Colonize::GameData`. Never hardcode gameplay attributes or strings in C++ source files.
3. **Living Documentation**: All technical specifications, formulas, and architecture guides under `docs/` must be synchronized immediately whenever rules, mechanics, or implementations are modified.

---


## Documentation Overview

| Document | Category | Description |
| :--- | :--- | :--- |
| [dev-guide.md](dev-guide.md) | Development | System requirements, CMake build options, compilation steps, unit tests, and directory tree. |
| [architecture-overview.md](architecture-overview.md) | Architecture | Structural decomposition of CMake targets (`colonize`, `sdlutil`, `viceroy_lib`, `viceroy`, `viewer`), runtime flow, and module boundaries. |
| [display-scaling-and-zoom-roadmap.md](display-scaling-and-zoom-roadmap.md) | Architecture | Post-1.0 specification for centralized display scaling, independent `uiScale`, aspect-corrected smooth map zoom, and fullscreen/windowed sub-screens. |
| [asset-and-save-extension-roadmap.md](asset-and-save-extension-roadmap.md) | Architecture | Post-1.0 specification for non-destructive `*.EXT` text asset overlays (`@OVERRIDE` / `@INHERIT`), magic-tagged `.SAV` extensions, `> 10` save slots, and a native format for maps larger than `227×255`. |
| [sdl3-migration-plan.md](sdl3-migration-plan.md) | Architecture | Phased migration plan from SDL2 + `SDL2_mixer` to SDL 3.4+, using native `SDL_AudioStream` SFX mixing, modular Roland GS (`AudioToolbox`/`WinMM`) + `FluidSynth` MIDI, and `SDL_CreateGPURenderer` / `SDL_GPURenderState` post-processing filter shaders. |
| [codebase-inconsistencies.md](codebase-inconsistencies.md) | Architecture | Catalog of known design seams, runtime asset expectations, and technical debt notes. |
| [ai-engines-specification.md](ai-engines-specification.md) | AI & Diplomacy | Complete inventory of MS-DOS `VICEROY.EXE` European, Native, REF & Diplomacy algorithms, dialogs, and modular `Viceroy::AI` architecture. |
| [game-formulas.md](game-formulas.md) | Engine Rules | Exact mathematical formulas and algorithms: colony growth, manufacturing, combat, immigration, taxation, and AI logic. |
| [gameplay-mechanics-epics-stories.md](gameplay-mechanics-epics-stories.md) | Roadmap | Comprehensive inventory of gameplay areas, 15 Epics (Epics 1–14 Completed; Epic 15 Post-1.0 In Progress), User Stories, and phased schedule. |
| [game-state.md](game-state.md) | Game Engine | Runtime `GameState` architecture, mirroring binary save files (`SaveGame.h`) for runtime state manipulation. |
| [game-data-reference.md](game-data-reference.md) | Game Data | Reference for nations, leaders, terrain yields, resources, professions, units, buildings, and Founding Fathers from `GAME.TXT` / `NAMES.TXT`. |
| [gsound-driver-architecture.md](gsound-driver-architecture.md) | Audio | Ken Lagace's `GSOUND.COL` MIDI driver internals, MZ header layout, sequence bytecode opcodes, and SMF Type 1 conversion. |
| [music-tracks-reference.md](music-tracks-reference.md) | Audio | Catalog of all 38 soundtrack pieces, national anthems, cinematics, and event fanfares with IDs and byte offsets. |
| [sound-effects-reference.md](sound-effects-reference.md) | Audio | `COLDIG.BIN` digitized audio format, reverse-engineered driver architecture, and sound effect ID mapping. |
| [terrain-rendering-spec.md](terrain-rendering-spec.md) | Graphics | Map rendering pipeline, 16-state bitmask autotiling, shoreline transitions, dither blending, and layer ordering. |
| [PHYS0-sprites.md](PHYS0-sprites.md) | Graphics | Index and layout of the 154 physical terrain feature sprites, resources, hills, mountains, and overlays in `PHYS0.SS`. |
| [viceroy-disassembly-notes.md](viceroy-disassembly-notes.md) | Reverse Engineering | 16-bit MS-DOS binary disassembly notes for `VICEROY.EXE`, memory segmentation, and routine cross-references. |
| [workflows.md](workflows.md) | Architecture | Implementation plan and state machine for the multi-phase new game configuration flow. |

---

## Documentation by Topic

### 1. Development & Architecture
- **[Development Guide](dev-guide.md)**: Prerequisites, compiler versions, dependency installation (macOS, Linux, Windows), CMake targets, sanitizer builds, `--ext=<dir>` extension loading, and running the 16 CTest suites (`colonize_tests`, `movement_tests`, `turn_tests`, `colony_founding_tests`, `congress_tests`, `labor_adviser_tests`, `native_tests`, `combat_tests`, `revolution_tests`, `reports_tests`, `trade_route_tests`, `ai_tests`, `new_game_setup_tests`, `map_generator_tests`, `epic12_tests`, `extension_tests`).
- **[Architecture Overview](architecture-overview.md)**: Complete reference for CMake targets (`colonize`, `sdlutil`, `viceroy_lib`, `viceroy`, `viewer`, `tools`, `tests`), directory responsibilities, domain systems, runtime control flows, and core invariants.
- **[Display Scaling, Smooth Zoom & Sub-Screen Windowing (Post-1.0)](display-scaling-and-zoom-roadmap.md)**: Post-1.0 technical roadmap for unifying pixel multipliers, independent UI scale, continuous mouse-wheel zooming, and floating windowed in-game sub-screens.
- **[Non-Destructive Asset & Savegame Extension Framework (Post-1.0)](asset-and-save-extension-roadmap.md)**: Post-1.0 design specification for companion `*.EXT` overlays (`@OVERRIDE` / `@INHERIT`), global config vs. savegame separation, magic-tagged `.SAV` extension blocks, `> 10` save slots, and a native format for maps larger than `227×255`.
- **[SDL3 Migration Plan](sdl3-migration-plan.md)**: Phased roadmap for migrating from SDL2 + `SDL2_mixer` to SDL 3.4+ with native `SDL_AudioStream` SFX playback, modular Roland GS (`AudioToolbox` / `WinMM`) + `FluidSynth` MIDI backends, and cross-platform GPU filter shaders (`SDL_CreateGPURenderer` + `SDL_GPURenderState`).
- **[Codebase Inconsistencies](codebase-inconsistencies.md)**: Identified architectural tensions, palette handling duplications, and path resolution contracts.

### 2. Game Rules, Formulas & State
- **[Gameplay Mechanics: Epics & User Stories](gameplay-mechanics-epics-stories.md)**: Exhaustive breakdown of gameplay epics (Epics 1–14 Completed; Epic 15 Post-1.0 In Progress), user stories with acceptance criteria, and phased implementation schedule.
- **[Game Formulas & Engine Rules Reference](game-formulas.md)**: The definitive rulebook for game mechanics, covering turn calendar progression, food consumption/starvation, Sons of Liberty thresholds, combat loss hierarchies, and AI scoring.
- **[AI Engines & Diplomacy Specification](ai-engines-specification.md)**: Exhaustive MS-DOS `VICEROY.EXE` AI algorithm inventory (`OVL03`–`OVL16`), interactive audience/raid/war dialogs, and the swappable `Viceroy::AI` architecture.
- **[Game State Architecture](game-state.md)**: Complete mapping of runtime game entities (colonies, units, players, tiles) to binary `.SAV` structures.
- **[Game Data Reference](game-data-reference.md)**: Data dictionary of all original text table parameters, leader traits, cargo types, and Indian tribes.

### 3. Audio & Music Subsystem
- **[GSOUND Music Driver Architecture](gsound-driver-architecture.md)**: Reverse-engineered specification of the Ken Lagace driver, bytecode execution virtual machine, channel allocation, and SMF converter.
- **[Music Tracks Reference](music-tracks-reference.md)**: Track-by-track breakdown of all background music, cinematics, and victory fanfares.
- **[Sound Effects Reference](sound-effects-reference.md)**: Format specification of `COLDIG.BIN` 8-bit PCM audio samples and dynamic playback mixer.

### 4. Graphics, Maps & Terrain
- **[Terrain Rendering Specification](terrain-rendering-spec.md)**: Comprehensive specification of tile rendering, corner blending, mountain/hill placement, and river connectivity.
- **[PHYS0.SS Terrain Feature Sprites](PHYS0-sprites.md)**: Detailed sprite index mapping for physical terrain features and resource markers.

### 5. Reverse Engineering & Binary Analysis
- **[VICEROY.EXE Disassembly Notes](viceroy-disassembly-notes.md)**: Detailed reverse-engineering notes on the original 16-bit MS-DOS binary routines and memory models.
- **[Plan: New Game Flow Implementation](workflows.md)**: Design documentation for the new game selection sequence.

---

## Additional Assets & Resources

- `menu-actions.txt`: Extracted menu command IDs and hotkey mappings from the original executable.
