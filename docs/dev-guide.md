# Viceroy Development Guide

This guide covers everything needed to build, configure, test, and develop **Viceroy**.

---

## Table of Contents

- [Project Architecture](#project-architecture)
  - [Directory Structure](#directory-structure)
  - [Key Libraries and Binaries](#key-libraries-and-binaries)
- [System Requirements & Dependencies](#system-requirements--dependencies)
  - [Compiler Requirements](#compiler-requirements)
  - [Installing Dependencies](#installing-dependencies)
- [Building the Project](#building-the-project)
  - [Standard Build](#standard-build)
  - [CMake Build Options](#cmake-build-options)
  - [Sanitizer Builds (ASan / UBSan)](#sanitizer-builds-asan--ubsan)
  - [Versioning & Releases](#versioning--releases)
- [Running Unit Tests](#running-unit-tests)
  - [Running Tests Directly](#running-tests-directly)
  - [Running via CTest](#running-via-ctest)
  - [Test Suite Coverage](#test-suite-coverage)
- [Diagnostic Tools](#diagnostic-tools)
- [Related Documentation](#related-documentation)

---

## Project Architecture

### Directory Structure

The codebase is organized into modular components:

```
Viceroy/
├── cmake/              # CMake helper modules (GitVersion.cmake, UpdateVersion.cmake)
├── src/
│   ├── colonize/       # libcolonize: Standalone C++23 parser library for DOS asset formats
│   ├── sdlutil/        # SDL2 helper utilities, 256-color LUT texture conversion pipeline
│   ├── viceroy/        # Main game client executable & viceroy_lib static library:
│   │   ├── widgets/    # UI widgets, map viewport, and colony sub-widgets (widgets/colony/)
│   │   ├── rendering/  # Dialog, Entity, Tile, Unit, Settlement, Resource, WindowFrame renderers, animation compositor, TextCache
│   │   ├── managers/   # AssetManager, FontManager, SoundManager (SFX & MIDI mixer), and MusicScheduler
│   │   ├── models/     # Domain models (Colony economic, yield, construction, and school model)
│   │   ├── game/       # Runtime GameState, Movement, FogOfWar, NewGameSetup, Exploration, Turn, Combat, Congress, Native, TradeRoute, UnitAction, HallOfFame systems, game/ai/, & game/mapgen/
│   │   └── screens/    # Screen stack (MainMenu, GameScreen, ColonyScreen, Europe, Woodcut, Advisers, Colonizopedia, KingAudience, Closing, Cinematics)
│   └── viewer/         # Interactive SDL2 inspection viewer using Strategy Pattern:
│       └── strategies/ # Dedicated strategy viewers (Map, Sprite, Picture, Font, Animation, Audio, Soundtrack, Palette)
├── tools/              # Diagnostic utilities (font_inspector, check_font, compare_sprites, find_colors, colony_verifier)
├── tests/              # 16 CTest executables across 17 test source files (colonize_tests..extension_tests)
├── extensions/         # Built-in *.EXT companion text asset overlays (see extensions/README.md)
└── docs/               # Technical references (sound effects, music tracks, architecture notes)
```

### Key Libraries and Binaries

- **`libcolonize` (`src/colonize`)**: Independent static library with zero external runtime dependencies. Handles reading and decoding:
  - **MadsPack containers** (`.PIK`, `.SS`, `.FF`)
  - **Color Palettes** (`.PAL` VGA 256-color palettes)
  - **Run-Length Encoding (RLE)** and **FAB decompression**
  - **Text Parsers** (`GAME.TXT`, `LABELS.TXT`, `NAMES.TXT`, `MENU.TXT`, `PEDIA.TXT`, `COLONY.TXT`, `TRIBE.TXT`, `OPENING.TXT`, `CLOSING.TXT`, `WOODCUT.TXT`)
  - **Digitized Sound Effects** (`COLDIG.BIN`) with WAV export support
  - **General MIDI Soundtrack** (`GSOUND.COL`) bytecode sequence parser and Standard MIDI File (`SMF` Type 1) generator
- **`sdlutil` (`src/sdlutil`)**: Shared utility library bridging `libcolonize` data models with SDL2:
  - Surface creation and 256-color palette Look-Up Table (LUT) conversion
  - SDL texture streaming and software blitting helpers
- **`viceroy` (`src/viceroy`)**: The main game client executable. Provides screen management (Cinematics, Main Menu, Game Viewport, Europe, Woodcuts, King Audience, Declaration of Independence), turn logic, and audio mixing.
- **`viewer` (`src/viewer`)**: Standalone tool to inspect, browse, and export original sprites, fonts, full-screen pictures, world maps, savegames, digital sound effects, and musical tracks.
- **`tools` (`tools/`)**: Diagnostic and verification utilities for development inspection.

---

## System Requirements & Dependencies

### Compiler Requirements

A modern C++23 compliant compiler is required:
- **Clang 17+ / Apple Clang 16+** (macOS Xcode Command Line Tools or Linux)
- **GCC 13+** (Linux / MinGW)
- **MSVC 2022 (19.36+)** (Windows)
- **CMake**: Version 3.20 or newer

### External Libraries

- **SDL2** (>= 2.0.10): Windowing, input handling, and 2D hardware-accelerated rendering.
- **SDL2_mixer** (>= 2.0.4): Multi-channel audio mixing and MIDI streaming.
- **PkgConfig**: Recommended on Linux and macOS for automated library discovery.

### Installing Dependencies

#### macOS (via Homebrew)

```bash
brew install cmake sdl2 sdl2_mixer pkg-config
```

#### Ubuntu / Debian / Linux Mint

```bash
sudo apt update
sudo apt install -y cmake build-essential libsdl2-dev libsdl2-mixer-dev pkg-config
```

#### Fedora / RHEL

```bash
sudo dnf install -y cmake gcc-c++ SDL2-devel SDL2_mixer-devel pkgconf-pkg-config
```

#### Windows (via vcpkg)

```cmd
vcpkg install sdl2:x64-windows sdl2-mixer:x64-windows
```

---

## Building the Project

### Standard Build

Use standard CMake commands to configure and compile the project:

```bash
# 1. Create build directory and configure
cmake -B build -DCMAKE_BUILD_TYPE=Release

# 2. Compile all targets using available CPU cores
cmake --build build -j$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)
```

Compiled executables are placed in `build/bin/`:
- `build/bin/viceroy` — Main game client
- `build/bin/viewer` — Asset inspection and export tool
- `build/bin/colonize_tests`, `build/bin/movement_tests`, `build/bin/turn_tests`, `build/bin/colony_founding_tests`, `build/bin/congress_tests`, `build/bin/labor_adviser_tests`, `build/bin/native_tests`, `build/bin/combat_tests`, `build/bin/revolution_tests`, `build/bin/reports_tests`, `build/bin/trade_route_tests`, `build/bin/ai_tests`, `build/bin/new_game_setup_tests`, `build/bin/map_generator_tests`, `build/bin/epic12_tests`, `build/bin/extension_tests` — Automated unit test suites
- `build/bin/font_inspector`, `build/bin/check_font`, `build/bin/compare_sprites`, `build/bin/find_colors`, `build/bin/colony_verifier` — Diagnostic tools

### Installing & Packaging

Install the `viceroy` and `viewer` binaries, built-in `*.EXT` overlays, and documentation to a target prefix:

```bash
cmake --install build --prefix /usr/local
```

This installs:
- `bin/viceroy` and `bin/viewer` (`CMAKE_INSTALL_BINDIR`, statically linked against `colonize`, `sdlutil`, and `viceroy_lib`)
- `share/Viceroy/extensions/*.EXT` (`CMAKE_INSTALL_DATADIR`)
- `share/doc/Viceroy/LICENSE` and `share/doc/Viceroy/README.md` (`CMAKE_INSTALL_DOCDIR`)
- On Linux: Freedesktop `.desktop`, AppStream `.metainfo.xml`, and hicolor `viceroy.png` / `viceroy.svg` icons

To build a self-contained stripped **Release** archive bundling non-system runtime shared libraries (e.g., SDL2, SDL2_mixer, codecs) and their third-party license texts (`THIRD_PARTY_LICENSES.txt` + `licenses/<pkg>/`), run:

```bash
cmake --build build --target package_release
```

Or configure and package manually with:

```bash
cmake -B build-release -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=OFF -DBUILD_TOOLS=OFF -DVICEROY_BUNDLE_RUNTIME_DEPS=ON
cmake --build build-release --target viceroy viewer -j
cpack --config build-release/CPackConfig.cmake
```

> **macOS App Bundle:** Pass `-DVICEROY_MACOS_BUNDLE=ON` to produce a `Viceroy.app` bundle instead of standalone CLI binaries (without the bundle flag, `Info.plist` metadata is still embedded in the `viceroy` executable via `__TEXT,__info_plist`).

### Linux AppImage

Build a Viceroy-only AppImage (the asset viewer is not included) on a Debian/Ubuntu host:

```bash
./scripts/build-appimage.sh            # output in build-appimage/
```

The script installs Viceroy into an `AppDir` (`-DCMAKE_INSTALL_PREFIX=/usr`), bundles shared libraries with `linuxdeploy` (downloaded automatically if not on `PATH`), copies each bundled library's `/usr/share/doc/<pkg>/copyright` into `usr/share/doc/Viceroy/licenses/`, and packs `Viceroy-<version>-<arch>.AppImage`. Build on the oldest distribution you want to support (CI uses Ubuntu 22.04 with GCC 13).

### Automated Release Builds (GitHub Actions)

[`.github/workflows/release.yml`](../.github/workflows/release.yml) runs on every pushed version tag (`X.Y.Z` / `vX.Y.Z`) or manually via *workflow_dispatch*, and builds Viceroy only (no viewer, tools, or tests):

| Job | Runner | Artifact |
| :--- | :--- | :--- |
| Linux AppImage | `ubuntu-22.04` (GCC 13) | `Viceroy-<version>-x86_64.AppImage` |
| macOS App (Apple Silicon & Intel) | `macos-15` (`arm64`), `macos-15-intel` (`x86_64`) | `Viceroy-<version>-macOS-arm64.zip`, `Viceroy-<version>-macOS-x86_64.zip` (`Viceroy.app`, `-DVICEROY_MACOS_BUNDLE=ON`) |
| Windows ZIP | `windows-2022` (MSVC + official prebuilt SDL2 / SDL2_mixer `-VC` packages) | `Viceroy-<version>-Windows-x64.zip` |

All bundles include their runtime shared libraries plus `LICENSE`, `README.md`, `THIRD_PARTY_LICENSES.txt`, and per-package license texts. On tag pushes, a final job publishes the artifacts and `SHA256SUMS.txt` to a GitHub Release, using the matching `CHANGELOG.md` section as release notes. On Windows, nothing is compiled for dependencies: the job downloads the official `SDL2-devel-<ver>-VC.zip` and `SDL2_mixer-devel-<ver>-VC.zip` from the libsdl-org GitHub releases (versions and SHA-256 pinned in the workflow's `env:`), mirrors their flat headers into `include/SDL2/` (the code includes `<SDL2/SDL.h>`), and configures with `-DSDL2_DIR` / `-DSDL2_mixer_DIR`. The install step copies the DLLs of the imported shared targets (`$<TARGET_RUNTIME_DLLS:viceroy>`: `SDL2.dll`, `SDL2_mixer.dll`) next to `viceroy.exe` and harvests their `LICENSE.txt`. The optional codec DLLs are intentionally not bundled: Viceroy only plays MIDI and WAV, which SDL2_mixer handles internally.

> **Windows SoundFont limitation:** the official SDL2_mixer Windows build includes native Windows MIDI (WinMM) and Timidity but **not FluidSynth**, so the *Use Custom SoundFont* option has no effect on Windows; music plays through the Windows built-in MIDI synthesizer. Linux and macOS builds bundle FluidSynth and honor custom `.sf2` files. To get SoundFont support on Windows, build from source against an SDL2_mixer that includes FluidSynth (e.g. vcpkg `sdl2-mixer[fluidsynth]` with the vcpkg toolchain file) instead of the official prebuilt package.

> **Note:** The macOS app is ad-hoc signed (not notarized), so Gatekeeper requires right-click → *Open* on first launch; Homebrew-built dylibs require the runner's macOS version or newer.

### Release Tagging & Changelog Workflow

1. Record user-visible changes in [`CHANGELOG.md`](../CHANGELOG.md) under `## [Unreleased]`.
2. Install the repository Git hooks once per clone:
   ```bash
   git config core.hooksPath scripts/hooks
   ```
   The [`pre-push`](../scripts/hooks/pre-push) hook verifies that pushed release tags match `VICEROY_FALLBACK_VERSION` in [`cmake/GitVersion.cmake`](../cmake/GitVersion.cmake) and have a matching section in `CHANGELOG.md`.
3. Cut a new release cleanly using [`scripts/release.sh`](../scripts/release.sh):
   ```bash
   ./scripts/release.sh 0.9.2
   ```
   This updates `VICEROY_FALLBACK_VERSION`, stamps `CHANGELOG.md`, commits both files, and creates the annotated Git tag `0.9.2`.

### CMake Build Options

Configure specific targets or features by passing flags to `cmake -B build`:

| Option | Default | Description |
| :--- | :--- | :--- |
| `CMAKE_BUILD_TYPE` | *(unset; `Release` recommended)* | Build mode (`Debug`, `Release`, `RelWithDebInfo`). |
| `BUILD_VICEROY` | `ON` | Build the main game client executable (`viceroy`). |
| `BUILD_VIEWER` | `ON` | Build the standalone asset inspection tool (`viewer`). |
| `BUILD_TOOLS` | `ON` | Build diagnostic utilities in `tools/`. |
| `BUILD_TESTS` | `ON` | Build all automated CTest executables in `tests/`. |
| `VICEROY_BUNDLE_RUNTIME_DEPS` | `OFF` | Bundle non-system runtime shared libraries and third-party licenses on `cmake --install` / `cpack`. |
| `VICEROY_MACOS_BUNDLE` | `OFF` | Build/install `Viceroy.app` on macOS instead of standalone `bin/viceroy`. |
| `VICEROY_RUNTIME_SEARCH_DIRS` | *(empty)* | Extra directories searched for runtime DLLs/shared libraries when bundling (Linux bundling only). |
| `ENABLE_SANITIZERS`| `OFF` | Enable AddressSanitizer and UndefinedBehaviorSanitizer (`-fsanitize=address,undefined`). |

### Sanitizer Builds (ASan / UBSan)

To detect memory corruption, buffer overflows, leaks, and undefined behavior during development:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug -DENABLE_SANITIZERS=ON
cmake --build build
```

### Versioning & Releases

Viceroy derives its version automatically from Git tags via [`cmake/GitVersion.cmake`](../cmake/GitVersion.cmake):

- **Tagging Releases:** Create milestone tags using `git tag -a X.Y.Z -m "Release X.Y.Z"` (both `X.Y.Z` and `vX.Y.Z` tags, as well as prerelease suffixes like `0.4.0-rc1`, are supported).
- **`VERSION` vs. `VERSION_FULL`:** `Viceroy::VERSION` (and CMake/CPack `PROJECT_VERSION`) always holds the numeric `MAJOR.MINOR.PATCH` version from the latest reachable tag (e.g., `0.3.0`) for compact UI display, while `Viceroy::VERSION_FULL` includes the commit offset and hash when building ahead of a tag (e.g., `0.3.0+1.g8a350c1`).
- **Build-Time Refresh:** The `viceroy_version` custom target runs [`cmake/UpdateVersion.cmake`](../cmake/UpdateVersion.cmake) on every build so `Version.h` stays current after new commits or tags (rewriting the file only when contents change to avoid unnecessary recompiles). Re-run `cmake -B build` after creating a new tag if you also need CMake/CPack `PROJECT_VERSION` refreshed in `CMakeCache.txt`.
- **Non-Git / Shallow-Clone Fallback:** When built from a source tarball without Git history (or a shallow CI clone missing tags), versioning falls back to `VICEROY_FALLBACK_VERSION` in `cmake/GitVersion.cmake` (with `GIT_COMMIT = "unknown"` outside Git). In CI workflows such as GitHub Actions, set `fetch-depth: 0` on `actions/checkout` so tag history is available.

---

## Running Unit Tests

### Running Tests Directly

Run any of the test suite binaries from the repository root:

```bash
./build/bin/colonize_tests
./build/bin/movement_tests
./build/bin/turn_tests
./build/bin/colony_founding_tests
./build/bin/congress_tests
./build/bin/labor_adviser_tests
./build/bin/native_tests
./build/bin/combat_tests
./build/bin/revolution_tests
./build/bin/reports_tests
./build/bin/trade_route_tests
./build/bin/ai_tests
./build/bin/new_game_setup_tests
./build/bin/map_generator_tests
./build/bin/epic12_tests
./build/bin/extension_tests
```

Run the game with optional user/scenario `*.EXT` overlay directories via `--ext=<dir>` (repeatable; see [extensions/README.md](../extensions/README.md)), custom user `.VSV` save directory via `--saves=<dir>` (or `VICEROY_SAVES_PATH` / `[paths] saves_path`), and optional global client config path via `--config=<path>` (defaults to platform user config directory `viceroy.cfg`).

### Running via CTest

Alternatively, execute all 16 test suites via CMake's test driver:

```bash
ctest --test-dir build --output-on-failure
```

Tests load original DOS assets via `ClientConfig::loadDefaultAssetsPath()` (`VICEROY_ASSETS_PATH`, `[paths] assets_path` in your user profile `viceroy.cfg`, or the default shared user assets folder). Save-game regression tests read MS-DOS reference fixtures from gitignored `tests/fixtures/COLONY00.SAV`–`COLONY09.SAV` (via `tests/TestFixturePaths.h`, falling back to your configured Colonization assets directory if absent), keeping active player saves isolated from CTest.

### Test Suite Coverage

The test suite in `tests/` is split across sixteen test executables (17 `.cpp` files):
- **`extension_tests` (`test_extension_framework.cpp` / `extension_framework_test`)**: Non-Destructive Text Asset & Savegame Extension Framework (Stories 14.1–14.3):
  - `@OVERRIDE`, `@INHERIT`, positional patching (`@append`, `@insert=`, `@before=`, `@after=`, `@replace=`, `@remove=`), `@checkbox` shorthand, CSV table row patching, and inline/preceding `@id=`/`@action=`/`@dialog=` metadata
  - Multi-layer overlay precedence (`extensions/` $\to$ companion `*.EXT` $\to$ `--ext=<dir>`) across `GameData::load` (`NAMES.TXT`, `GAME.TXT`, `LABELS.TXT`, `MENU.TXT`, `PEDIA.TXT`, `COLONY.TXT`, `TRIBE.TXT`, `WOODCUT.TXT`)
  - Symbolic `actionIdFromName`/`actionIdName`, `GameMenu` `baseOrdinal` stability + `@dialog=`/`@action=`/`@id=` + post-`@PEDIA` layout, `Dialog` `@advisor=`/`@portrait=`/`@id=` lookup, and unmodified vanilla game assets regression checks
  - Shipped `extensions/MENU.TXT.EXT` & `extensions/GAME.TXT.EXT` (`GAME -> Viceroy Options` / `@VICEROYOPTIONS`, `@VICEROY_PATHS`, `@VICEROY_SAVE_LABELS`, `@VICEROY_NEWSAVE`, `@VICEROY_OVERWRITESAVE`, `@VICEROY_DELETESAVE`), `ClientConfig` round-trip (including `saves_path` and `autosave_slots`), `OptionRegistry` global vs. campaign sync, `"VCRYEXT\0"` `.SAV` trailer parity, and separated user-directory `.VSV` save enumeration, creation, overwrite confirmation, deletion, and rotating autosaves
- **`epic12_tests` (`test_epic12.cpp` / `epic12_test`)**: End-to-End Playthrough Parity, Persistence, Settings & Polish (Epic 12):
  - Full-lifecycle simulation checks, Hall of Fame (`HALLFAME.DAT`) round-trips & validation, declaration/victory screens, settings persistence, and customizer parity
- **`map_generator_tests` (`test_map_generator.cpp` / `map_generator_test`)**: Modular Procedural Map Generation (`game/mapgen/`):
  - Seed determinism across all 4 map layers and `TailData` seeds via `ClassicDosMapGenerator`
  - Default `58×72` world invariants (Arctic `0x18` polar rows, east/west `0x1A` Sea Lanes, normalized forests/hills/mountains, rivers/major rivers, Layer 2 continent IDs matching `TailData::continentTotalTiles`, Layer 1 Pacific Ocean `0x20` & open-ocean fishery suppression `0x04`)
  - Customization parameter statistical sensitivity (`LandMass`, `LandForm`, `Temperature`, `Climate`) and `NewWorld` `0..3` random parameter ranges
  - Custom world dimensions (`36×44`, `100×120`), `SaveGame` serialization round-trips, and `NewGameSetupSystem` expedition integration
  - `MapGeneratorRegistry` fallback/discovery, custom `IMapGenerator` plugin registration via `MapPostProcessor::finalize`, shared cross-generator contract checks, and `TileRenderer::isArcticTile` helper coverage
  - `TribePlacementSystem` (`RandomWorld`, `AMER2.MP` via `TRIBE.TXT`, custom dimensions): 8 civilizations, village terrain/population rules, Layer 2 tribal land ownership around villages & Brave patrol claiming, starting Braves, gold treasuries, idempotent re-generation, `Layer 1 & 0x01` unit-presence sync across move/remove, non-border `0x18` Arctic behavior in `MovementSystem`/`Colony`/`CombatSystem`, and `createNewGame(..., initializeEmptyMap=false)` checks
- **`new_game_setup_tests` (`test_new_game_setup.cpp` / `new_game_setup_test`)**: Turn-0 New Game Expedition, Economy & Sea-Lane Initialization:
  - Starting ships (`Caravel` vs Dutch `Merchantman`), boarded sentry `Pioneer` (100 tools, French `HardyPioneer`), and `Soldier` (`VeteranSoldier` on Discoverer/Explorer human or Spanish at any difficulty)
  - 4-latitude-band westernmost Sea-Lane scan, Random World middle-band restriction (`{1, 2}`), empty-ocean clamped fallback, ordinary $3\times3$ (`radius = 1`) initial Fog of War reveal, and Turn-1 AI arrival via `TurnSystem`
  - Authentic MS-DOS starting gold (`1000/300/0/0/0` human, `0` AI), difficulty-scaled REF baseline (`15+8d`, `5(d+1)`, `2+3d`, `2+6d`), data-driven `NAMES.TXT @CARGO` starting European market prices & volumes (`[600, 999]`), and difficulty/nation-aware European dock recruit pools (`@JOB`) & Founding Father PRNG state
- **`colonize_tests` (`test_parsers.cpp`, `test_save_game_loader.cpp`)**:
  - MadsPack archive unpacking, FAB decompression, RLE sprite decoding, font parsing, palette parsing, and `GSOUND.COL` / `COLDIG.BIN` audio drivers.
  - Verification of `COLONY*.SAV` binary layout, 100% byte-for-byte identical DOS `.SAV` load → save round-trip fidelity, dynamic large map (`120x150`) serialization/viewport support, `@SAVEGAME`/`@SAVEGOOD`/`@SAVEERROR` slot dialogs, colony state restoration, unit rosters, map tile unpacking, and UI screen lifecycle tests.
- **`movement_tests` (`test_movement_system.cpp`)**: Epic 1 gameplay mechanics:
  - Unit movement allowances, sub-point tracking ($1\text{ MP} = 3\text{ subpoints}$), and terrain costs from `GameData`
  - Road / river transit discounts and guaranteed 1-step rule
  - A* 8-directional pathfinding across land, ocean, and terrain barriers
  - Fog of War sight radius expansion ($1\text{ tile}$ vs $2\text{ tiles}$) and Layer 3 reveal (`0x10 << nation`)
  - Unit orders (`NAMES.TXT @ORDERS`), fortify progression, wait queuing, and clean disbanding
  - Pioneer terrain engineering (Road 3 turns, Plow 5 turns, Clear Forest 8 turns) and tool depletion
  - Transport chain hold occupation, boarding/disembarkation, and multi-unit tile selection dialog (`UnitSelectionDialog`)
  - Lost City Rumor mathematical determination, dialog outcomes (`@LOSTCITY1..9`, `@SCREWED`, `@BURIAL1..3`), burial choices, Fountain of Youth 8-recruit wave, and Hernando de Soto outcome immunity
- **`turn_tests` (`test_turn_system.cpp`)**: Epic 2 & Epic 9 turn lifecycle and colony economy:
  - Two-phase calendar progression (1492–1600 annual turns, 1600–1850 Spring/Autumn turns) and 1800/1850 game-over cutoffs
  - Colony resource harvesting, indoor workshop manufacturing, hammer/bell/cross accumulation, and horse breeding
  - Building construction completion (`@BUILT`), rush-buying math, missing tools (`@NEEDTOOLS` / `@NEEDTOOLS0`), and duplicate building (`@ALREADYHAVE`) alerts
  - Population growth (`@NEWCOLONIST`), starvation (`@STARVE1`), colony vanishing (`@VANISH`), and warehouse spoilage (`@SPOIL1`)
  - Sons of Liberty thresholds (`@REBELMAJORITY`, `@REBELUNANIMOUS`) and Tory inefficiency penalties (`@INEFFICIENT`, `@EFFICIENT`)
  - Schoolhouse, College, and University specialty training graduation
  - Pioneer multi-job tool consumption (`cargoHold[5]`, `-20` tools per job until reversion to `Colonist`)
  - Woodcut milestone triggers (including Pacific Ocean contiguity detection)
- **`colony_founding_tests` (`test_colony_founding.cpp`)**: Epic 2 colony founding & citizen management:
  - Colony founding eligibility checks (`@ONLYCOL`, `@SEACOLONY`, `@TOOMOUNTAIN`, `@TOONEAR`, `@TOOMANYCOLONIES`, `@NOPORT`, `@INDIANLAND`)
  - Sequential colony naming from `COLONY.TXT`, equipment deposit into warehouse, and founding citizen auto-assignment
  - Citizen drag-and-drop job assignment, stationed unit integration at the fence gate, equipment arming/disarming, stockade population floor (`@KEEPSTOCKADE`), and colony abandonment (`@ABANDON`)
- **`congress_tests` (`test_congress_system.cpp`)**: Epic 4 Continental Congress & Founding Fathers:
  - National liberty bell accumulation and threshold curve formulas (`VICEROY.EXE:0x3c0b6`)
  - Candidate nomination dialogs (`@WHICHFREEDOM`) and election announcements (`@FREEDOM`)
  - Passive and immediate trait execution across all 25 Founding Fathers
- **`labor_adviser_tests` (`test_labor_adviser.cpp`)**: Epic 10 Labor Adviser (`F4` / `LaborAdviserScreen`):
  - Empire-wide colonist census across 26 professions
  - Colony and world-map colonist aggregation and sorting
- **`native_tests` (`test_native_system.cpp`)**: Epic 5 Native American Tribes, Diplomacy, Trade & Missions:
  - Tribal attitude progression, authentic chieftain portrait asset selection (`IND%dA%d.SS`), and capital stars
  - Village alarm evaluation and exclamation mark count/color/threat calculations
  - Scout chieftain audiences, peace gifts, and shroud revelation across continents (`@CHIEFAREA`)
  - Specialty skill education ("Live Among the Natives"), criminal refusal, and exhaustion
  - Jesuit missionary establishment, heresy trials, martyrdom, and 8-turn loss-of-faith convert lifecycle
  - Tribal trade bartering, Consecutive Trade Rule commodity boycotts (`@BADCARGO`), and brave weapon militarization
  - Tribute demands, inciting Indian war parties against European rivals, and treasure caravan transport
- **`combat_tests` (`test_combat_system.cpp`)**: Epic 6 Combat Resolution, Military Warfare & Naval Engagements:
  - Base attack/defense stats, veteran bonuses (+50%), mounted charges (+50%), artillery bonuses, Francis Drake Privateer bonus (+50%), and terrain/fortification defense bonuses
  - Probabilistic combat resolution, unit loss cascade hierarchy (Dragoons $\to$ Soldiers $\to$ Colonists $\to$ Captured, Artillery $\to$ Damaged $\to$ Destroyed, Ships $\to$ Port, Privateers $\to$ Sunk)
  - George Washington 100% battlefield veteran promotion
  - Paul Revere minuteman defense response from colony warehouse muskets ($\ge 50$)
  - Colony siege capture, plundering treasuries, Indian village conquest, and Hernan Cortes bonus
  - Coastal Fort and Fortress automatic bombardment of passing enemy ships
  - Privateer commerce raiding without war declaration, and mercenary force package recruitment
- **`revolution_tests` (`test_revolution_system.cpp`)**: Epic 7 Declaration of Independence & The Revolutionary War:
  - Sons of Liberty prerequisites ($\ge 50\%$, `@TOOTORY`, `@DECLARE`, `@ALREADYREVOLUTION`)
  - Animated calligraphic cursive signature letter mapping (`DEC-UPP*.SS`, `DEC-LOW*.SS`, `DEC-SQIG.SS`)
  - Savegame `GameOptions` / `revolutionFlags` Revolution bitmask toggles, bell counter persistence, and `.SAV` round-trip serialization
  - Population-weighted rebel sentiment calculation with Simon Bolivar bonus (+20%)
  - Continental Army (`ContinentalArmy` type 9) and Continental Cavalry (`ContinentalCavalry` type 7) promotion/hardening from victorious veterans, and Washington non-veteran promotion
  - King's Expeditionary Force (REF) baseline difficulty initialization and dynamic bell scaling (+1 unit per 100 bells, `@KINGBUY`)
  - Popular Support ($+\text{SoL}\%$) and Tory Support ($+(100-\text{SoL})\%$) combat modifiers, REF and French allied bombardment (+50%), and Royal Regular battle elimination
  - Custom House automated export (`stock >= 100`, keep 50, bid `euroPrice - 1`, boycott bypass, and 0% tax during revolution)
  - French foreign intervention threshold accumulation ($100 \times (\text{diff} + 1)$), `@CONSIDER` alert, `@INTERVENTION` and `@INTERVENE` alerts, and donated fleet generation
  - Victory and defeat conditions (`@WINNING`, `@LOSING1`..`@LOSING3`), full score calculation with difficulty multipliers, and 24-rank historical epitaph mapping from `@SCORE`
- **`reports_tests` (`test_reports_system.cpp`)**: Epic 10 In-Game Reports, Advisers & Colonizopedia:
  - F1 Terrain Information Screen (`TerrainInfoScreen`): tile coordinates, movement cost, ambush bonus, yield extraction, and Colonizopedia deep-linking
  - F2 Religious Adviser Screen (`ReligiousAdviserScreen`): cross accumulation, dock recruit status, church/preacher aggregation, and colony zoom navigation
  - F5 Economic Adviser Screen (`EconomicAdviserScreen`): 16 commodities, trade volumes, prices, boycotted goods, and building upkeep summation
  - F6 Colony Adviser Screen (`ColonyAdviserScreen`): colony overview, food stock and net delta, building production progress, SoL%, and click-to-zoom
  - F7 Naval Adviser Screen (`NavalAdviserScreen`): fleet enumeration, high seas transit status, port docking, cargo hold summaries, and unit/Europe deep-links
  - F8 Foreign Affairs Adviser Screen (`ForeignAffairsScreen`): rival European nations, diplomatic war/peace states, colony census, and Jan de Witt intelligence toggle
  - F9 Indian Adviser Screen (`IndianAdviserScreen`): 8 native tribes, attitude resolution, discovered settlements, active missions, and teachable skills
  - F10 Colonization Score Screen (`ScoreScreen`): score contribution breakdown, rank index calculation, and epitaph resolution
  - Colonizopedia Screen (`ColonizopediaScreen`): 7 categories (Cargo, Units, Terrain, Skills, Buildings, Founding Fathers, Concepts) from `PEDIA.TXT`, paginated topic browsing, formatted article rendering with sprites, and contextual deep-linking
- **`trade_route_tests` (`test_trade_route_system.cpp`)**: Epic 11 Trade Routes, Automated Logistics & Custom House Sales:
  - `SaveGame` trade route & unit route/stop nibble packing and `.SAV` round-trip serialization
  - 12-route / 4-stop / 6-cargo CRUD, `deleteTradeRoute` index shifting, and `onColonyRemoved` destination updates
  - Land and sea BFS reachability validation (`TRADE_ROUTE_DEST_EUROPE = 999`, inland vs coastal ports)
  - Autonomous Wagon Train execution (partial-hold top-ups, delivery, `@ROUTELOOP`), transatlantic sea route to Europe (boycott skip, *Jakob Fugger* lift, `@EUROPENOTLEAVE`)
  - Custom House defaults (`0x1ED6`), threshold/retention/bid pricing, boycott bypass, market drift, unconditional spoilage (`@SPOIL1..4`), `@CARGOREADY0..2`, `@NOMOREWAGONS`, and mapboard `L`/`U`/`O` helpers
- **`ai_tests` (`test_ai_system.cpp` / `ai_system_test`)**: Epic 8 Modular European, Native, REF & Diplomacy AI Engines:
  - Swappable personality profiles loaded from `NAMES.TXT @LEADERNAME`, fluent Builders, and `AIPersonalityRegistry` preset switching (`hyper_aggressive` vs `peaceful_builder`, `peaceful_native`, `hostile_native`)
  - Colony site valuation (`OVL13:03ce`), autonomous founding (`AI5` + `COLONY.TXT`), and Colony Governor (`OVL14` labor balancing, 22-step priority queue, rush buying, and local equipping)
  - Europe logistics (`OVL13:5c8c`: subsidies, cargo liquidation, ship procurement, dock recruiting & Atlantic transit dispatch)
  - Continental unit tactics (`AI1..AI19`, 20-step runaway guard), REF amphibious invasion, Native tribal AI (`OVL12`/`OVL16`: `@EXTINCT`, `@INDIANBURN`, `@INDIANGRUDGE`, `@INDIANGIVEFOOD`, `@INDIANSURPRISE`, `@RAID*`), European Diplomacy (`@HELLOFIRST`, `@SCOUTCOLONY`, `@TRADEATWAR`, `@KINGNEWWAR`, `@SUCCESSION`, `@OTHERGRANTED`), MS-DOS binary save-field persistence wiring (`test_dos_save_persistence_wiring`), and 25-turn multi-faction simulation

---

## Diagnostic Tools

When `BUILD_TOOLS=ON` is enabled, five diagnostic tools are compiled into `build/bin/`:
- **`font_inspector`**: Inspects `.FF` bitmap font glyph metrics, baseline alignment, and kerning.
- **`check_font`**: Quick CLI validation of font dimensions and character set ranges.
- **`compare_sprites`**: Compares decoded sprite sheet frames and dimensions for regression testing.
- **`find_colors`**: Prints a hardcoded 7×10 ASCII cross pattern prototype (`tools/find_colors.cpp`).
- **`colony_verifier`**: Renders `COLONY*.SAV` `ColonyScreen` PNG verification captures via headless SDL2 (`tools/colony_verifier.cpp`).

---

## Development Conventions & Design Rules

To preserve architectural consistency and fidelity with original game resources, all development must adhere to the following rules:

1. **Palette Colors Only:**
   - All colors used in the UI, dialogs, borders, text, and graphics must come from the 256-color palette (`VICEROY.PAL`, `PaletteConstants.h`, `PaletteIndex`, `Screen::getColor(PaletteIndex)`, or `ScreenManager` global palette).
   - Never hardcode arbitrary RGB/RGBA literals in UI or rendering code.
2. **Zero Hardcoded Game Parameters & Strings:**
   - All gameplay parameters (tile yields, unit attributes, costs, building data, cargo economics, leader traits, difficulty settings) must be loaded dynamically from `NAMES.TXT` via [`Colonize::GameData`](../src/colonize/include/colonize/GameData.h).
   - All dialog messages, button labels, event texts, and Colonizopedia articles must be retrieved dynamically from `GAME.TXT`, `LABELS.TXT`, `MENU.TXT`, and `PEDIA.TXT` via `GameData` / `TextParser`.
   - Never hardcode game stats or user-facing strings into C++ source files.
3. **Living Documentation:**
   - Whenever mechanics, rules, or architectural decisions are added or modified, update all relevant documents under `docs/` (`docs/gameplay-mechanics-epics-stories.md`, `docs/architecture-overview.md`, `docs/dev-guide.md`, `docs/game-formulas.md`, `docs/README.md`) immediately.
4. **Documentation vs. Temporary Artifacts Policy:**
   - The `docs/` folder is reserved strictly for permanent technical documentation, architecture specifications, and engine guides.
   - `walkthrough.md` files, progress logs, scratch scripts, and temporary visual captures/images generated for walkthroughs, validation, or manual testing must always be stored in a temporary folder (such as the agent artifact directory or `scratch/`), never inside the `docs/` folder.
   - All generated images and test captures must be PNG format (`.png`), never BMP (`.bmp`), for VS Code markdown preview compatibility.
5. **Token Efficiency & File Editing Policy ("Token Maxxing"):**
   - Use targeted `edit_file` (or `write_file` with `Append: true` / for new files) for localized changes so IDE editor buffers stay synchronized.
   - Never overwrite large existing files via `write_file` (`Overwrite: true`) when targeted edits suffice.
   - Bypass `edit_file` / `write_file` and use concise shell commands or Python one-liners via `run_command` whenever bulk or mechanical transformations (e.g., cross-file renames, large table reformatting, hundreds of repetitive line changes) would consume significantly more tokens in-editor.

---

## Related Documentation

For deeper details on individual subsystems, see:
- [Gameplay Mechanics: Epics & User Stories](gameplay-mechanics-epics-stories.md) — Comprehensive work breakdown and game mechanism specifications
- [Architecture Overview](architecture-overview.md) — Subsystem relationships, module boundaries, and runtime flow
- [Game Formulas Reference](game-formulas.md) — Production, combat, economics, AI, and sound/animation formulas
- [AI Engines Specification](ai-engines-specification.md) — Classic DOS AI & pluggable AI strategy contracts
- [Game State Documentation](game-state.md) — Runtime state and save game structure
- [Codebase Inconsistencies](codebase-inconsistencies.md) — Technical debt and architectural tensions
- [Terrain Rendering Spec](terrain-rendering-spec.md) — Map viewer tile composition and bitmask autotiling
- [GSOUND Driver Architecture](gsound-driver-architecture.md) — MIDI sequence driver bytecode spec
