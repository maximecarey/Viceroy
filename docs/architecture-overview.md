# Architecture Overview

## Purpose

This document is the authoritative architectural reference for **Viceroy**, an engine reimplementation of *Sid Meier's Colonization* (MicroProse, 1994). It is designed for developers and AI coding assistants to quickly navigate the repository, understand module boundaries, trace runtime data and control flows, and locate the exact headers and classes responsible for each subsystem.

It answers four core questions:

1. **How is the project decomposed into CMake targets and directory layers?**
2. **Where does each subsystem live (`colonize`, `sdlutil`, `viceroy`, `viewer`, `tools`, `tests`)?**
3. **How do runtime state (`GameState`), static asset data (`GameData`), domain simulation engines (`game/`, `models/`), and UI presentation (`screens/`, `widgets/`, `rendering/`) interact?**
4. **What are the non-negotiable architectural invariants (Palette Colors Policy, Zero Hardcoding Policy, and Living Documentation)?**

---

## 1. Top-Level Build Targets & Dependency Graph

The repository builds seven CMake library/executable targets and groups configured from the root [CMakeLists.txt](../CMakeLists.txt):

| Target | CMake Type | Location | Role | Dependencies |
| :--- | :--- | :--- | :--- | :--- |
| `colonize` (`colonize::colonize`) | Static Library | `src/colonize/` | Pure C++23 binary and text asset parser library (`MadsPack`, `FAB`, `RLE`, `.PAL`, `.PIK`, `.SS`, `.FF`, `.MP`, `.SAV`, `COLDIG.BIN`, `GSOUND.COL`, `GameData`, `TextParser`). Zero SDL dependencies. | Standard C++23 only |
| `sdlutil` (`sdlutil::sdlutil`) | Static Library | `src/sdlutil/` | Shared SDL2 surface/texture conversion layer (`TextureUtils` 256-color LUT pipeline, `RenderedTextTexture`). | `colonize`, `SDL2` |
| `viceroy_lib` | Static Library | `src/viceroy/` | Core game engine, domain simulation systems, models, managers, widgets, renderers, and screens (everything except `main.cpp`, enabling direct linking into unit test suites). | `colonize`, `sdlutil`, `SDL2`, `SDL2_mixer` (plus `AudioToolbox`/`CoreFoundation` on macOS) |
| `viceroy` | Executable | `src/viceroy/src/main.cpp` | Main game client executable (`build/bin/viceroy`). | `viceroy_lib` |
| `viewer` | Executable | `src/viewer/` | Interactive SDL2 asset inspection and export utility (`build/bin/viewer`) using the Strategy Pattern. | `viceroy_lib`, `sdlutil`, `SDL2` |
| `tools` | Executables | `tools/` | CLI diagnostic utilities (`font_inspector`, `check_font`, `compare_sprites`, `find_colors`, `colony_verifier`). | `colonize`, `viceroy_lib`, `sdlutil` |
| `tests` | Executables | `tests/` | Automated CTest suites (`colonize_tests`, `movement_tests`, `turn_tests`, `colony_founding_tests`, `congress_tests`, `labor_adviser_tests`, `native_tests`, `combat_tests`, `revolution_tests`, `reports_tests`, `trade_route_tests`, `ai_tests`, `new_game_setup_tests`, `map_generator_tests`, `epic12_tests`, `extension_tests`). | `colonize`, `viceroy_lib`, `sdlutil` |

```mermaid
graph TD
    subgraph Domain & Parsing Layer
        COL[colonize<br/>Pure C++23 Asset & Data Library]
    end

    subgraph Shared SDL Bridge
        SDLU[sdlutil<br/>256-Color LUT & Texture Pipeline]
    end

    subgraph Game Engine & UI Library
        VLIB[viceroy_lib<br/>Screens, Widgets, Renderers, Managers, Game Systems, Models]
    end

    subgraph Executables & Verification
        VIC[viceroy<br/>Main Game Client]
        VIEW[viewer<br/>Strategy-Based Asset Inspector]
        TOOLS[tools<br/>font_inspector, check_font, compare_sprites, find_colors, colony_verifier]
        TESTS[tests<br/>16 CTest Suites]
    end

    COL --> SDLU
    COL --> VLIB
    SDLU --> VLIB
    VLIB --> VIC
    VLIB --> VIEW
    VLIB --> TOOLS
    VLIB --> TESTS
```

---

## 2. Complete Directory & Component Map

### 2.1 `src/colonize` — Pure C++23 Format & Data Library

`libcolonize` owns all binary decompression, format decoding, and structured text parsing. It **never** includes SDL headers and returns plain, portable C++ data structures.

| Header (`src/colonize/include/colonize/`) | Implementation (`src/colonize/src/`) | Responsibility |
| :--- | :--- | :--- |
| [`MadsPack.h`](../src/colonize/include/colonize/MadsPack.h) | `MadsPack.cpp` | Unpacks MicroProse MadsPack multi-section archives (`.PIK`, `.SS`, `.FF`). |
| [`FabDecompressor.h`](../src/colonize/include/colonize/FabDecompressor.h) | `FabDecompressor.cpp` | LZSS-variant bitstream decompressor for `FAB` compressed chunks. |
| [`RleDecoder.h`](../src/colonize/include/colonize/RleDecoder.h) | `RleDecoder.cpp` | Run-Length Encoding decoder for sprite scanlines. |
| [`Palette.h`](../src/colonize/include/colonize/Palette.h) | `Palette.cpp` | 256-color VGA palette parser (`VICEROY.PAL` and embedded palettes) and mutable palette color setter. |
| [`ColorCycle.h`](../src/colonize/include/colonize/ColorCycle.h) | `ColorCycle.cpp` | MS-DOS `CYCLE.DAT` water palette rotation parser and PIT-rate phase stepper. |
| [`Picture.h`](../src/colonize/include/colonize/Picture.h) | `Picture.cpp` | Full-screen $320 \times 200$ 8-bit indexed image decoder (`.PIK`). |
| [`SpriteSheet.h`](../src/colonize/include/colonize/SpriteSheet.h), [`Sprite.h`](../src/colonize/include/colonize/Sprite.h) | `SpriteSheet.cpp` | Sprite sheet parser (`.SS`) with frame dimensions, anchor metadata, and advisor layout headers (`overlapY`, `alignment`, `overlapX`). |
| [`SpriteIndex.h`](../src/colonize/include/colonize/SpriteIndex.h), [`PhysSprites.h`](../src/colonize/include/colonize/PhysSprites.h) | *(Header-only)* | Symbolic constants for sprite indices in `ICONS.SS` (`SpriteIndex.h`) and the 154 terrain feature sprites in `PHYS0.SS` (`PhysSprites.h`). |
| [`Font.h`](../src/colonize/include/colonize/Font.h) | `Font.cpp` | Bitmap font parser (`.FF`) supporting per-glyph widths, heights, and pixel bitmaps. |
| [`Animation.h`](../src/colonize/include/colonize/Animation.h) | `Animation.cpp` | Scripted cutscene animation parser (`OPENING.TXT`, `CLOSING.TXT`). |
| [`Map.h`](../src/colonize/include/colonize/Map.h) | `Map.cpp` | Standalone map file parser (`AMER2.MP`, `.MP`) and shared `isArcticTile`/`isWaterTile` compact Layer 0 predicates. |
| [`SaveGame.h`](../src/colonize/include/colonize/SaveGame.h) | `SaveGame.cpp` | Widened runtime structures (`uint16_t` coordinates, explicit `europeTransitEncoded`, `int16_t homeSettlementIdx`, `TRADE_ROUTE_DEST_EUROPE = 0xFFFF`) with packed MS-DOS wire adapters (`Dos*Data`) for byte-exact `COLONY*.SAV` (plus optional `"VCRYEXT\0"` trailer) and native `.VSV` (`"VCRYVSV\0"`, full-payload CRC32, `MAX_VSV_UNITS = 16384`, `MAX_VSV_COLONIES = 4096`, `MAX_VSV_MAP_WIDTH/HEIGHT = 4096`). |
| [`TextParser.h`](../src/colonize/include/colonize/TextParser.h) | `TextParser.cpp` | Structured `@SECTION` parser and `*.EXT` overlay merge engine (`@OVERRIDE`, `@INHERIT`, positional `@append`/`@insert=`/`@before=`/`@after=`/`@replace=`/`@remove=`, `@lines`/`@options`, `@id=`/`@action=`/`@dialog=`/`@type=`/`@choices=`, `@advisor=`/`@portrait=`) for `GAME.TXT`, `LABELS.TXT`, `MENU.TXT`, `PEDIA.TXT`, `COLONY.TXT`, `TRIBE.TXT`, `WOODCUT.TXT`, with formatting tags and placeholder metadata. |
| [`GameData.h`](../src/colonize/include/colonize/GameData.h) | `GameData.cpp` | **Canonical single source of truth for static game rules and text**: loads `NAMES.TXT`, `GAME.TXT`, `LABELS.TXT`, `MENU.TXT`, `PEDIA.TXT`, `COLONY.TXT`, `TRIBE.TXT`, and `WOODCUT.TXT` with layered `ExtensionLoadOptions` (`extensions/` $\to$ companion `*.EXT` $\to$ `--ext=<dir>`) into typed query tables (`TerrainType`, `ResourceType`, `Country`, `Leader`, `BuildingType`, `ProfessionInfo`, `CargoTypeInfo`, `UnitTypeInfo`, `UnitOrderInfo`, `TribeType`, `CivLevel`, `FoundingFather`, `DifficultyLevel`, `TextColors`, and historical tribal dispersal coordinates). |
| [`Coldig.h`](../src/colonize/include/colonize/Coldig.h), [`SoundId.h`](../src/colonize/include/colonize/SoundId.h) | `Coldig.cpp` | Decoder and WAV exporter for the 35 digitized 8-bit PCM sound effects in `COLDIG.BIN`. |
| [`Gsound.h`](../src/colonize/include/colonize/Gsound.h), [`MusicId.h`](../src/colonize/include/colonize/MusicId.h) | `Gsound.cpp` | Reverse-engineered parser for Ken Lagace's `GSOUND.COL` 9-voice General MIDI bytecode driver and Standard MIDI File (SMF Type 1) converter for all 38 tracks. |
| [`AssetTypes.h`](../src/colonize/include/colonize/AssetTypes.h), [`utils.h`](../src/colonize/include/colonize/utils.h) | *(Header-only)* | Common asset enums and binary reading utilities. |

---

### 2.2 `src/sdlutil` — Shared SDL2 Texture & Surface Bridge

Bridges `libcolonize` 8-bit indexed pixel buffers to hardware-accelerated `SDL_Texture` objects.

| Header (`src/sdlutil/include/`) | Implementation (`src/sdlutil/src/`) | Responsibility |
| :--- | :--- | :--- |
| [`TextureUtils.h`](../src/sdlutil/include/TextureUtils.h) | `TextureUtils.cpp` | Unified 256-color indexed-to-RGBA surface and texture conversion pipeline with precomputed 256-entry lookup tables (LUT) and transparency index masking (index `0` and `255` rules). |
| [`RenderedTextTexture.h`](../src/sdlutil/include/RenderedTextTexture.h) | `RenderedTextTexture.cpp` | Helper wrapping rendered bitmap font strings into SDL textures. |

---

### 2.3 `src/viceroy` — Main Game Engine & Client

`src/viceroy` is partitioned into six clear subdirectories:

#### A. Core Root (`include/` & `src/`)
- [`main.cpp`](../src/viceroy/src/main.cpp): Application entry point, CLI flag parsing (`--native`/`--1x`/`--320x200`, `--2x`, `--3x`, `--assets=<dir>`, `--saves=<dir>`, `--ext=<dir>`, `--config=<path>`), built-in `extensions/` discovery, early `ClientConfig` load (`resolveAssetsPath` across CLI $\to$ `VICEROY_ASSETS_PATH` $\to$ `viceroy.cfg` $\to$ `defaultAssetsDir()`, `saves_path`, resolution & fullscreen unless overridden on CLI), first-run [`AssetSetupPrompt`](../src/viceroy/include/AssetSetupPrompt.h) invocation when unconfigured, `OptionRegistry` initialization, SDL2 initialization, service composition, and main 60 FPS loop.
- [`AssetSetupPrompt.h`](../src/viceroy/include/AssetSetupPrompt.h) / [`AssetSetupPrompt.cpp`](../src/viceroy/src/AssetSetupPrompt.cpp): Pre-boot standalone SDL2 setup window (using pure SDL2 primitives and an embedded 8×8 printable-ASCII bitmap font prior to `VICEROY.PAL`/`GAME.TXT` loading) that lets first-time users type, paste, browse (via `NativeFileDialog`), or drag-and-drop their Colonization folder and optionally copy required assets into `ClientConfig::defaultAssetsDir()`.
- [`NativeFileDialog.h`](../src/viceroy/include/NativeFileDialog.h) / [`NativeFileDialog.cpp`](../src/viceroy/src/NativeFileDialog.cpp): Generic cross-platform native OS folder and file browser (`browseForDirectory`, `browseForFile` with extension filters and test override hooks, backed by `osascript` on macOS, `IFileOpenDialog` on Windows, and `zenity`/`kdialog` on Linux), shared between `AssetSetupPrompt` and `@type=dir` / `@type=file` dialog inputs (`Screen::handleModalDialog` & `DialogRenderer`).
- [`PaletteConstants.h`](../src/viceroy/include/PaletteConstants.h): Symbolic `PaletteIndex` constants mapping every UI, border, text, selection, mini-map, European nation (`NationEngland`, `NationFrance`, `NationSpain`, `NationNetherlands`), and Native tribe (`TribeInca`..`TribeTupi`) color to its exact index in `VICEROY.PAL`.
- [`Screen.h`](../src/viceroy/include/Screen.h) / [`Screen.cpp`](../src/viceroy/src/Screen.cpp): Base `Screen` class (virtual $320 \times 200$ coordinate scaling helpers, text/sprite drawing utilities, modal dialog delegation with mixed checkbox/dropdown/input handling, `onEnter()`, `onExit()`, `onResume()`, `onPopped()`, `isOverlay()`, `isResponsiveFullWindow()`, and `supportsWindowedSubScreen()`) and `ScreenManager` (centralized `DisplayMetrics`, live `applyDisplayConfig()`, centered `320x200` `SDL_RenderSetViewport` framing & mouse translation for fixed sub-screens, floating palette-framed `320 * uiScale x 200 * uiScale` windowed sub-screens with under-layer compositing when enabled, full-window ultra-wide overworld, screen stack, deferred transition queue `Push`/`Pop`/`Replace`/`SetRoot` with `_destroying` teardown guard, global palette lookup, and service injection).
- [`Version.h.in`](../src/viceroy/include/Version.h.in): CMake template generating `Version.h` from Git tags via [`cmake/GitVersion.cmake`](../cmake/GitVersion.cmake) and [`cmake/UpdateVersion.cmake`](../cmake/UpdateVersion.cmake), exposing `VERSION`, `VERSION_FULL`, `VERSION_STRING`, `BUILD_DATE`, and `GIT_COMMIT`.

#### B. Domain Simulation Systems (`include/game/` & `src/game/`)
Stateless or state-operating domain services that mutate `GameState` while querying rules dynamically from `Colonize::GameData`:

| Component | Header & Source | Key Responsibilities |
| :--- | :--- | :--- |
| **`GameState`** | [`GameState.h`](../src/viceroy/include/game/GameState.h)<br>`GameState.cpp` | Mutable session state mirroring `Colonize::SaveGame` with 100% binary-identical unmodified DOS `.SAV` round-trip fidelity and dynamic `mapSizeX x mapSizeY` map storage. Provides structural accessors (`getHeader()`, `getNation()`, `getUnit()`, `getColony()`, `getMapData()`, `getTail()`, `getMapWidth()`, `getMapHeight()`) and on-demand `recomputeTailConnectivity()` / `refreshDosSummaryTables()` / `syncDosMapFlags()` / `hasInvalidDosMapFlags()` (tax, boycotts, recruits, bells, crosses, trade stats, options, Layer 1/2 occupancy & tile-chain integrity, configurable unit/colony limits). |
| **`GameAction`** | [`GameAction.h`](../src/viceroy/include/game/GameAction.h)<br>`GameAction.cpp` | Typed `ActionId` enumeration and case-insensitive `actionIdFromName` / `actionIdName` lookup representing all menu commands, keyboard shortcuts, unit orders, adviser screens, Colonizopedia topics, and debug/cheat actions. |
| **`ClientConfig` & `OptionRegistry`** | [`ClientConfig.h`](../src/viceroy/include/game/ClientConfig.h)<br>[`OptionRegistry.h`](../src/viceroy/include/game/OptionRegistry.h)<br>`ClientConfig.cpp`, `OptionRegistry.cpp` | Persistent local machine config (`viceroy.cfg`, outside `.SAV`) for display (`ui_scale`, `fullscreen`, `window_width`/`window_height`, `pixel_aspect`, `scaling_filter`, `vsync`, `windowed_subscreens`), controls (`edge_scroll`, `edge_scroll_speed`, `animation_speed`, `smooth_zoom`, `skip_intro`), audio (`master_volume`, `music_volume`, `sfx_volume`, `music_echo`, `use_custom_soundfont`, `soundfont`), paths (`assets_path`, `saves_path`, plus `defaultAssetsDir()` / `resolveAssetsPath()`), and saves (`autosave_slots`), paired with a declarative `@id=` boolean, choice (`ChoiceOptionBinding`), and text-input (`TextOptionBinding` + `isEnabled`) registry across `OptionScope::GlobalConfig` and `OptionScope::CampaignSave`. |
| **`AssetSetup`** | [`AssetSetup.h`](../src/viceroy/include/game/AssetSetup.h)<br>`AssetSetup.cpp` | Pure C++23 Colonization asset directory validator (`validateAssetsDirectory`, `resolveSourceAssetsDirectory` with GOG/Steam subfolder probing) and non-destructive copier (`copyRequiredAssets` for `.SS`, `.PIK`, `.FF`, `.PAL`, `.MP`, `.MOV`, `.TXT`, `.DAT`, `.BIN`, `.COL`, `.SAV`, `.SF2`, `.EXT`, normalizing DOS filenames to uppercase). |
| **`MovementSystem`** | [`MovementSystem.h`](../src/viceroy/include/game/MovementSystem.h)<br>`MovementSystem.cpp` | Sub-point movement math ($1\text{ MP} = 3\text{ sub-points}$), dynamic terrain cost queries (`NAMES.TXT`), road/river $\frac{1}{3}\text{ MP}$ discounts, guaranteed 1-step rule, land/naval passability, 8-directional A* pathfinding (`findPath`), and intrusive doubly-linked `transportChain` boarding/disembarkation (`boardUnitOntoShip`, `disembarkUnitFromShip`, `getContainedUnits`, `getCarrierUnitIndex`). |
| **`MovementAnimationConstants`** | [`MovementAnimationConstants.h`](../src/viceroy/include/game/MovementAnimationConstants.h) | Authentic MS-DOS PIT timer (608.77 Hz) derived pacing constants: standard slide ($0.500\text{s}$), fast piece slide ($0.250\text{s}$), and inter-step pause ($0.200\text{s}$). |
| **`CombatSystem`** | [`CombatSystem.h`](../src/viceroy/include/game/CombatSystem.h)<br>`CombatSystem.cpp` | Combat engine domain service: data-driven odds calculation (`calculateCombatOdds` evaluating surprise attack, terrain defense, stockades, mounted charges, artillery modifiers, native/colonial ambush bonuses, Spanish vs native bonus, fatigue penalty, Francis Drake trait, and artillery vs Indian raids in fortified colonies), probabilistic battle resolution (`resolveCombat`), unit loss cascade hierarchy (Dragoons $\to$ Soldiers $\to$ Colonists $\to$ Captured, Artillery $\to$ Damaged $\to$ Destroyed, damaged ships routed to nearest colonial drydock or European home port, Privateers sunk permanently), George Washington 100% veteran promotions, native weapon/horse seizures (`@INDIANWIN1`, `@INDIANWIN2`), colony sieges & captures with population-ratio treasury plunder, Paul Revere minuteman response, coastal fort/fortress battery bombardment, privateer commerce raiding & cargo plundering (`@PICKACARGO`, `@CARGOCAPTURE`), wagon train capture (`@WAGONCAPTURE`) / Indian looting (`@LOOTWAGONS`), treasure train capture (`@LOOTCAPTURE`), Indian village destruction (`@LOOT`), and mercenary force offerings (`isEligibleForMercenaries`, `getMercenaryOffer`, `executeMercenaryPurchase`). |
| **`FogOfWarSystem`** | [`FogOfWarSystem.h`](../src/viceroy/include/game/FogOfWarSystem.h)<br>`FogOfWarSystem.cpp` | Sight radius evaluation ($1$ tile standard / $3\times3$, $2$ tiles / $5\times5$ for Scouts or *Hernando de Soto*), Layer 3 upper-nibble visibility bitmask updates (`0x10 << nation`), and first New World landfall detection (`_pendingNewWorldDiscovery`). |
| **`NewGameSetupSystem`** | [`NewGameSetupSystem.h`](../src/viceroy/include/game/NewGameSetupSystem.h)<br>`NewGameSetupSystem.cpp` | Authentic Turn-0 expedition spawning (Caravel / Dutch Merchantman, boarded sentry Pioneer with 100 tools [French Hardy Pioneer] and Soldier [Discoverer/Explorer or Spanish Veteran]), 4-band westernmost Sea-Lane placement, Turn-0 human ship arrival, and initial $3\times3$ FoW reveal. |
| **`game/mapgen/` (`IMapGenerator`, `MapPostProcessor`, `ClassicDosMapGenerator`, `MapGeneratorRegistry`, `TribePlacementSystem`)** | [`IMapGenerator.h`](../src/viceroy/include/game/mapgen/IMapGenerator.h)<br>[`MapPostProcessor.h`](../src/viceroy/include/game/mapgen/MapPostProcessor.h)<br>[`ClassicDosMapGenerator.h`](../src/viceroy/include/game/mapgen/ClassicDosMapGenerator.h)<br>[`MapGeneratorRegistry.h`](../src/viceroy/include/game/mapgen/MapGeneratorRegistry.h)<br>[`TribePlacementSystem.h`](../src/viceroy/include/game/mapgen/TribePlacementSystem.h)<br>`mapgen/*.cpp` | Strategy + Post-Processor + Registry architecture for procedural New World generation: swappable `IMapGenerator` strategies discovered via `MapGeneratorRegistry`, shared engine-contract finalization (`MapPostProcessor::finalize` — polar caps, east/west Sea Lanes + 3-tile coastal Ocean buffer, feature normalization, Layer 2 region IDs, Layer 1 Pacific `0x20` & open-ocean fishery suppression `0x04`, `TailData` seeds, and `recomputeTailConnectivity`), `ClassicDosMapGenerator` (authentic 11-stage MS-DOS `VICEROY.EXE` `OVL20` generator supporting `CustomWorld`, `NewWorld` `randRange(0, 3)`, and configurable `width × height` dimensions), and `TribePlacementSystem` (authentic Native American capitals, subordinate villages, starting Braves, `TRIBE.TXT` historical placement, tribal gold treasuries, and Layer 2 tribal land ownership). |
| **`UnitActionSystem`** | [`UnitActionSystem.h`](../src/viceroy/include/game/UnitActionSystem.h)<br>`UnitActionSystem.cpp` | Unit orders (`Sentry`, `Fortify` $\to$ `Fortified`, `BuildRoad`, `ClearPlow`, `GoTo`, `Wait`, `Skip / No Orders`, `Disband`), fortification defense bonus (`getFortificationDefenseBonus`: $+50\%$ for order 6), Pioneer terrain engineering (Road 3 turns, Plow 5 turns, Clear Forest 8 turns + 20 lumber delivery, Hardy Pioneer $2\times$ speed, 20 tools consumption), turn unit advancement (`advanceTurnUnits`), active unit turn cycling (`focusNextMovableUnit`), and Colony Founding eligibility & execution (`checkColonyFoundingEligibility`, `executeFoundColony`). |
| **`ExplorationSystem`** | [`ExplorationSystem.h`](../src/viceroy/include/game/ExplorationSystem.h)<br>`ExplorationSystem.cpp` | Lost City Rumor coordinate determination (`hasRumorAt`), outcome resolution (`@LOSTCITY1..9`, `@SCREWED`, `@BURIAL1..3`), *Hernando de Soto* negative outcome immunity, *William Brewster* dock recruit filtering, Fountain of Youth 8-immigrant recruitment wave (`@LOSTCITY0`), Treasure Train spawning, and Indian alarm escalation. |
| **`TurnSystem`** | [`TurnSystem.h`](../src/viceroy/include/game/TurnSystem.h)<br>`TurnSystem.cpp` | Turn lifecycle orchestrator: two-phase calendar progression (1492–1600 annual, 1600–1850 Spring/Autumn), colony turn production application, building/unit construction completion (`@BUILT`) & Wagon Train cap (`@NOMOREWAGONS`), Custom House auto-export (before spoilage, with status messages), unconditional warehouse spoilage (`@SPOIL1..4`), cargo-ready notifications (`@CARGOREADY0..2`), population growth (`@NEWCOLONIST`), starvation (`@STARVE1`), colony vanishing (`@VANISH`), SoL % transitions (`@REBELMAJORITY`, `@REBELUNANIMOUS`, `@INEFFICIENT`, `@EFFICIENT`), school education graduation, tool/duplicate building alerts (`@NEEDTOOLS`, `@ALREADYHAVE`), automated Trade Route progression (`TradeRouteSystem::advanceTradeRouteUnits`, `@ROUTELOOP`, `@EUROPENOTLEAVE`), national Liberty Bell aggregation and Founding Father election checks (`@WHICHFREEDOM`, `@FREEDOM`), Pacific Ocean / woodcut milestone detection, and AI turn dispatch via optional `AI::AITurnManager*` (invoking `TurnAlertKind::AIEvent` / `AIDiplomacyPrompt` dialogs). |
| **`Viceroy::AI` Engines** | [`AITurnManager.h`](../src/viceroy/include/game/ai/AITurnManager.h)<br>[`AIPersonality.h`](../src/viceroy/include/game/ai/AIPersonality.h)<br>[`AIStrategies.h`](../src/viceroy/include/game/ai/AIStrategies.h)<br>[`AIBlackboard.h`](../src/viceroy/include/game/ai/AIBlackboard.h)<br>[`AIEventSink.h`](../src/viceroy/include/game/ai/AIEventSink.h)<br>[`AIRandom.h`](../src/viceroy/include/game/ai/AIRandom.h)<br>[`ClassicEuropeanController.h`](../src/viceroy/include/game/ai/ClassicEuropeanController.h)<br>[`ClassicColonyGovernor.h`](../src/viceroy/include/game/ai/ClassicColonyGovernor.h)<br>[`ClassicEuropeLogistics.h`](../src/viceroy/include/game/ai/ClassicEuropeLogistics.h)<br>[`ClassicUnitTactics.h`](../src/viceroy/include/game/ai/ClassicUnitTactics.h)<br>[`ClassicSiteEvaluator.h`](../src/viceroy/include/game/ai/ClassicSiteEvaluator.h)<br>[`ClassicDiplomacyStrategy.h`](../src/viceroy/include/game/ai/ClassicDiplomacyStrategy.h)<br>[`ClassicNativeController.h`](../src/viceroy/include/game/ai/ClassicNativeController.h) | Modular MS-DOS-faithful Artificial Intelligence engines & Diplomacy facade: swappable `IEuropeanPersonality` / `INativePersonality` profiles (`ClassicEuropeanPersonality`, `ClassicNativePersonality`, Builders, `AIPersonalityRegistry`), pluggable strategy interfaces (`ISiteEvaluator`, `IColonyGovernor`, `IEuropeLogisticsStrategy`, `IUnitTacticsStrategy`, `IEuropeanDiplomacyStrategy`, `INativeDiplomacyStrategy`, `INativeTribeController`, `IEuropeanNationController`), classic `OVL12`–`OVL16` implementations, shared `AIBlackboard` state, DI `IAIRandomSource`, and `IAIEventSink` for headless testing vs. interactive dialogs. |
| **`TradeRouteSystem`** | [`TradeRouteSystem.h`](../src/viceroy/include/game/TradeRouteSystem.h)<br>`TradeRouteSystem.cpp` | Automated logistics & trade route domain service: land/sea BFS reachability checks (`isDestinationReachableForRoute`, `getValidDestinations`), 12-route / 4-stop / 6-cargo CRUD, colony removal cleanup (`onColonyRemoved`), shared European market helpers (`getEuroBidPrice`, `applyMarketVolumeDrift`, `sellCargoHoldInEurope`, `buyCargoInEurope`), autonomous Wagon Train / ship execution (`executeUnitTradeRoute`, `advanceTradeRouteUnits`), and manual mapboard `L`/`U`/`O` helpers (`autoLoadBestCargoAtColony`, `findBestHoldToUnloadAtColony`, `dumpCargoHoldOverboard`). |
| **`CongressSystem`** | [`CongressSystem.h`](../src/viceroy/include/game/CongressSystem.h)<br>`CongressSystem.cpp` | Continental Congress & Founding Father domain service: calculates election cost threshold (`calculateBellsRequired`), identifies category candidates from unowned fathers (`getEligibleCandidates`), assigns nomination (`nominateCandidate`), and executes elections (`electFather`) applying immediate and passive traits across all 25 historical fathers. |
| **`NativeSystem`** | [`NativeSystem.h`](../src/viceroy/include/game/NativeSystem.h)<br>`NativeSystem.cpp` | Native American tribal domain service: village threat and alarm exclamation calculation (`calculateVillageThreat`), scout chieftain audiences, skill education in villages, Jesuit missionary establishment and heresy trials, tribute extortion, and inciting tribes to war. |
| **`UnitSelectionDialog`** | [`UnitSelectionDialog.h`](../src/viceroy/include/game/UnitSelectionDialog.h)<br>`UnitSelectionDialog.cpp` | Multi-unit tile selection dialog builder: hierarchical sorting (unordered units first, ordered units pushed to the end, keeping carriers grouped with their boarded passengers), dynamic naming `{Country} {Unit type} ({Colonist profession})`, $16\times16$ composite unit icons, active unit white border, and in-place order clearing (`kOrderNone`). |
| **`SaveGameLoader` & `SaveSlotEnumerator`** | [`SaveGameLoader.h`](../src/viceroy/include/game/SaveGameLoader.h)<br>`SaveGameLoader.cpp`<br>`SaveSlotEnumerator.cpp` | Enumerates classic `COLONY00.SAV`–`COLONY09.SAV` slots in `assetsPath` first with `New Viceroy Save...` and user-directory `.VSV` saves (`[VSV]` manual newest-first, `[AUTO]` rotating autosaves in `saves_path` / `VICEROY_SAVES_PATH` / `--saves=<dir>`) underneath, enforces `.VSV` routing when `GameState::requiresNativeSaveFormat()` is true (disabling `.SAV` save targets), builds scrollable `@LOADGAME`/`@SAVEGAME`/`@VICEROY_NEWSAVE`/`@VICEROY_OVERWRITESAVE`/`@VICEROY_DELETESAVE` dialogs, deletes `.VSV` files safely, and loads/saves `GameState`. |
| **`HallOfFame`** | [`HallOfFame.h`](../src/viceroy/include/game/HallOfFame.h)<br>`HallOfFame.cpp` | Persistent campaign Hall of Fame (`HALLFAME.DAT`, 5 fixed 42-byte records = 210 bytes) with top-5 sorting by `ratingPercent` and strict trailing-byte load validation. |

#### C. Domain Models (`include/models/` & `src/models/`)
- [`Colony.h`](../src/viceroy/include/models/Colony.h) / [`Colony.cpp`](../src/viceroy/src/models/Colony.cpp): Rich domain model wrapping `Colonize::ColonyData`. Encapsulates:
  - Authentic compass-axis surrounding tile indexing (`0:N, 1:E, 2:S, 3:W, 4:NW, 5:NE, 6:SE, 7:SW`).
  - Data-driven outdoor tile harvesting (`calculateWorkedTileYield`, `calculatePotentialWorkedTileYield`, `calculateCenterTileYield`) with river, road, plow, prime resource, Dock water check, specialist ($2\times$), criminal/servant/convert modifiers, and SoL/Tory modifiers.
  - Indoor workshop manufacturing (`calculateIndoorWorkerProduction`, `calculateTurnProduction`, `applyTurnProduction`), hammer/cross/bell production, and horse breeding.
  - Citizen workplace assignment (`assignToTile`, `assignToBuilding`), specialty clearing (`clearSpecialty`), founding citizen auto-assignment (`autoAssignFoundingCitizen`), and barrier removal / colony abandonment (`removeColonistToMap` freeing active map units with orders, `abandonColony`). Zero unassigned citizen invariant enforced in `colony.population`.
  - Construction project availability (`getAvailableConstructionProjects` validating population, prerequisites, Dock/coastal rules, *Adam Smith*, *Peter Stuyvesant*), rush-buying math (`calculateRushBuyCost`, `rushBuyConstruction`), and building flag upgrades (`applyBuildingUpgrade`).
  - Equipment transformation (`armSoldier`, `mountDragoon`, `equipPioneer`, `disarmUnit` converting to map Colonists in place, `addUnitToColony` into active jobs).
  - Schoolhouse/College/University training slots (`getSchoolSlot`, `setSchoolSlot`, `getTurnsRequiredForEducation`).

#### D. Resource & Audio Managers (`include/managers/` & `src/managers/`)
- [`AssetManager.h`](../src/viceroy/include/managers/AssetManager.h) / `AssetManager.cpp`: Loads and caches `.PIK` pictures (`CachedTexture`) and `.SS` sprite sheets (`CachedSpriteSheet`) as RGBA `SDL_Texture` handles via `sdlutil::TextureUtils`, and manages map water color cycling (`CYCLE.DAT`, selectively regenerating cycled sprites in `TERRAIN.SS` and `PHYS0.SS`).
- [`FontManager.h`](../src/viceroy/include/managers/FontManager.h) / `FontManager.cpp`: Loads and caches the 5 standard bitmap fonts (`FONTINTR.FF`, `FONTSMAL.FF`, `FONTTINY.FF`, `FONTKING.FF`, `FONT-NP.FF`) and the global `VICEROY.PAL` palette.
- [`SoundManager.h`](../src/viceroy/include/managers/SoundManager.h) / `SoundManager.cpp`: 16-voice digital SFX mixer (`COLDIG.BIN`) and General MIDI soundtrack player (`GSOUND.COL` converted to SMF in-memory), with `SDL2_mixer`, custom SoundFont (`.sf2`) support, and native macOS `AudioToolbox` MusicPlayer fallback.
- [`MusicScheduler.h`](../src/viceroy/include/managers/MusicScheduler.h) / `MusicScheduler.cpp`: Non-repeating contextual MIDI track scheduler (`K=3` Colonial, `K=1` Independence/Military/Indian) integrated into [`SoundManager`](../src/viceroy/include/managers/SoundManager.h).

#### E. Rendering Layer (`include/rendering/` & `src/rendering/`)
- [`DialogRenderer.h`](../src/viceroy/include/rendering/DialogRenderer.h) / `DialogRenderer.cpp`: Renders wood-tiled beveled modal dialogs at uniform `uiScale`, formatted text lines, hotkeys, mixed checkboxes & palette-themed drop-down selectors with wood-tiled popup menus, text input fields, $16\times16$ unit icons in options, right-aligned yield/cost columns, and authentic MS-DOS advisor/mayor portrait overlays (`MSS0.SS`–`MSS5.SS`, `MYR0.SS`–`MYR3.SS`) centered properly across ultra-wide displays using header overlap metadata (`overlapX`, `overlapY`, `alignment`).
- [`EntityRenderer.h`](../src/viceroy/include/rendering/EntityRenderer.h) / `EntityRenderer.cpp`: Centralized renderer for units (drop shadow, nation-colored order badge with dark-tone order glyph for fortified units via `getUnitOrderTextColor`, `PaletteIndex::PrivateerDark` badge with black `'X'` for foreign Privateers, and stacked frame), European colonies (stockade tier sprite centered on $16\times16$ cell + nation flag), and Native villages (settlement sprite, mission cross, capital star).
- [`UnitRenderer.h`](../src/viceroy/include/rendering/UnitRenderer.h) / `UnitRenderer.cpp`: Unit composite sprite, order badge, and damage/cargo indicator rendering primitives used by `EntityRenderer`, `ColonyLotWidget`, and dialogs.
- [`SettlementRenderer.h`](../src/viceroy/include/rendering/SettlementRenderer.h) / `SettlementRenderer.cpp`: Colony settlement, fortification tier, and Indian village world-map sprite rendering helpers.
- [`ResourceRenderer.h`](../src/viceroy/include/rendering/ResourceRenderer.h) / `ResourceRenderer.cpp`: Compacted resource icon fanning, surplus/deficit overlays, and small badge counters.
- [`WindowFrameRenderer.h`](../src/viceroy/include/rendering/WindowFrameRenderer.h) / `WindowFrameRenderer.cpp`: Wooden bevel and panel frame chrome shared across dialogs and adviser screens.
- [`TileRenderer.h`](../src/viceroy/include/rendering/TileRenderer.h) / `TileRenderer.cpp`: Reusable 6-pass terrain tile renderer shared across `MapViewportWidget`, `MiniMapWidget`, `ColonySurroundingsWidget`, and `MapViewer`.
- [`AnimationCompositor.h`](../src/viceroy/include/rendering/AnimationCompositor.h) / `AnimationCompositor.cpp`: Frame-by-frame cutscene sprite compositor for opening/closing sequences.
- [`LabelManager.h`](../src/viceroy/include/rendering/LabelManager.h) / `LabelManager.cpp`: Fast section/line lookup adapter over `GameData::getLabels()` (`LABELS.TXT`).
- [`TextCache.h`](../src/viceroy/include/rendering/TextCache.h) / `TextCache.cpp`: Zero-allocation `std::string_view` transparent ordered `std::map` cache (`TextCacheKey` / `TextCacheKeyView`, bounded capacity) keyed on `(text, colorRGBA, highlightRGBA, shadowRGBA, fontType, scaleX100, scaleY100)`.
- [`RenderUtils.h`](../src/viceroy/include/rendering/RenderUtils.h) / `RenderUtils.cpp`: Low-level SDL drawing primitives, bevels, text alignment enums, and generic compacted resource drawing logic (`drawResourceIcons`).

#### F. UI Widgets (`include/widgets/` & `src/widgets/`)
- **Overworld & General UI:**
  - [`Dialog.h`](../src/viceroy/include/widgets/Dialog.h) / `Dialog.cpp`: Runtime dialog model and `DialogManager` supporting both `GAME.TXT`/`GAME.TXT.EXT`-backed dialogs and programmatic `DialogSpec` dialogs. Resolves portraits (`@portrait=` > `@advisor=` > `getAdvisorAssetForDialog` mapping `MSS0.SS`–`MSS5.SS`), symbolic option `@id=`/`@action=`/`@dialog=` bindings, drop-down choice controls (`openDropdown`, `commitDropdownChoice`, `cycleDropdownChoice`, `setOptionChoicesById`), and `mergeFromTextFile`/`mergeFromFile` overlays.
  - [`GameMenu.h`](../src/viceroy/include/widgets/GameMenu.h) / `GameMenu.cpp`: Top bar drop-down menu driven by `MENU.TXT` / `MENU.TXT.EXT` with hotkey matching, `baseOrdinal`-preserving classic dispatch (`actionForEntry`), symbolic `@id=` / `@action=` / `@dialog=` items, `setItemEnabled`, right-anchored `COLONIZOPEDIA` above `SidePanelWidget` on ultra-wide screens, dynamic layout for added sections after `@PEDIA`, right-edge dropdown clamping, and disabled item states.
  - [`MapViewportWidget.h`](../src/viceroy/include/widgets/MapViewportWidget.h) / `MapViewportWidget.cpp`: Master map texture caching, 8-pass world map rendering spanning the dynamic ultra-wide client rect `[0, sidePanel.screenX) x [menuBarBottom, screenH)` with nearest/linear filtering & CRT aspect support, incremental visible-tile water color cycling refresh, configurable edge scrolling (`Always`/`Fullscreen Only`/`Off` + `Slow`/`Normal`/`Fast`), subpixel unit movement interpolation (`setAnimatingUnit`), active unit blinking, and click/drag-to-move interaction.
  - [`MapCameraController.h`](../src/viceroy/include/widgets/MapCameraController.h) / `MapCameraController.cpp`: Dynamic `uiScale`-aware viewport rect & visible-tile computation (`getVisibleTilesW/H`), scroll clamping, zoom level calculations, and selection blink timing.
  - [`TerrainBlender.h`](../src/viceroy/include/widgets/TerrainBlender.h) / `TerrainBlender.cpp`: Dither mask blending between adjacent terrain biomes, shoreline cove/corner composition, and Fog of War shroud edges with cycle-generation invalidation for water-cycled masks.
  - [`RoadRenderer.h`](../src/viceroy/include/widgets/RoadRenderer.h) / `RoadRenderer.cpp`: 8-directional road spoke and hub rendering.
  - [`SidePanelWidget.h`](../src/viceroy/include/widgets/SidePanelWidget.h) / `SidePanelWidget.cpp`: Right-edge-anchored HUD panel (`PanelLayout`, fixed $80\text{px}$ virtual width with all internal coordinates computed relative to the dynamic panel origin to support multiple screen aspect ratios) displaying mini-map, gold/year/season status, active unit details (mixed fractional thirds movement display, orders, terrain type/features/resources, carrier `With:` commodity cargo, colony/village overlay, and vertical unit list with carried passengers and other units on tile), tile inspection context, and the flashing `"End of Turn"` prompt (`LABELS.TXT @MISC` index `2`) with click-to-end-turn info-area hit-testing (`isPointInInfoArea`).
  - [`MiniMapWidget.h`](../src/viceroy/include/widgets/MiniMapWidget.h) / `MiniMapWidget.cpp`: Interactive overview mini-map widget positioned relative to its parent `SidePanelWidget` origin via `renderAt` / `handleEventAt`.
- **Colony View Sub-Widgets (`include/widgets/colony/` & `src/widgets/colony/`):**
  - [`ColonyTopBarWidget.h`](../src/viceroy/include/widgets/colony/ColonyTopBarWidget.h) / `.cpp`: Renders colony title, season (`GAME.TXT` / `NAMES.TXT @SEASONS`), year, and treasury gold (`LABELS.TXT @CTITLE[1]`).
  - [`ColonyLotWidget.h`](../src/viceroy/include/widgets/colony/ColonyLotWidget.h) / `.cpp`: Renders parchment lot (`PARCH.SS`), 6 fallback static layouts plus the DOS 15-slot PRNG layout generator (`BUILDING.SS`, `BDARK.SS`), coastal shoreline/rivers, Town Hall bells, fortification barrier fence / stockade / fort / fortress, stationed gate units (`getGateUnits` gathering humanoid military units and unassigned colonists with `isBarrierSentryEligible` filter up to 4 units side-by-side with authentic 11px spacing), manufacturing workshop production badges (Fur Trader coats, Weaver cloth, Tobacconist cigars, Distiller rum, Blacksmith tools, Armory muskets, Church crosses, Carpenter hammers), and dynamically spaced indoor workers standing in front of buildings.
  - [`ColonySurroundingsWidget.h`](../src/viceroy/include/widgets/colony/ColonySurroundingsWidget.h) / `.cpp`: Renders the $3\times3$ surrounding terrain mini-map (`WOODTILE.SS` frame) using a 3-pass pipeline (Pass 1: base terrain, blending, shorelines, improvements, prime resources, and Indian totem poles for all 9 tiles; Pass 2: center tile settlement building/stockade rendered at $1.5\times$ scale overlapping neighbor tiles, national flag at $(px+6, py+0)$, and top food / bottom ore-lumber center yields on top; Pass 3: surrounding worked tiles with resource icons & numbers drawn after the center colony settlement, and colonist worker sprites drawn above the resource icons with 2px drop shadows).
  - [`ColonyMiddleSectionWidget.h`](../src/viceroy/include/widgets/colony/ColonyMiddleSectionWidget.h) / `.cpp`: Renders `COLONY.PIK` backdrop, Sons of Liberty vs. Tory sentiment summary, standing colonists on grass, harbor docks & ship cargo holds, and the 3 lower-right tab views (View Mode 0: `Harvest / Resources`, View Mode 1: `Units Present`, View Mode 2: `Make` construction panel with `BUY`/`CHANGE` buttons, dynamic hammer stacking, and `(Requires X Tools)` indicator).
  - [`ColonyWarehouseWidget.h`](../src/viceroy/include/widgets/colony/ColonyWarehouseWidget.h) / `.cpp`: Renders the bottom 16 commodity bins, stock quantities (color-coded for `<100`, $\ge 100$, overcapacity, and `SelectionGreen` for checked Custom House goods), and the `'Exit'` button (`LABELS.TXT @MISC[210]`).

#### G. Screens (`include/screens/` & `src/screens/`)
- [`OpeningCinematicScreen.h`](../src/viceroy/include/screens/OpeningCinematicScreen.h) / `.cpp`: Animated intro sequence (`OPENING.TXT` + track `0x34`).
- [`MainMenuScreen.h`](../src/viceroy/include/screens/MainMenuScreen.h) / `.cpp`: Responsive full-window title screen and main menu (`isResponsiveFullWindow() == true`), rendering `OPENMENU.PIK` with aspect-preserving cover scaling across the entire window while scaling `@BEGINMENU` (proportionally anchored below the title artwork) and `@VICEROYOPTIONS` (extended via `GAME.TXT.EXT`, with `Gameplay & Caps...` disabled outside a campaign) by `uiScale`/`uiScaleY`.
- [`NewGameScreen.h`](../src/viceroy/include/screens/NewGameScreen.h) / `.cpp`: Multi-phase setup wizard (`CustomizeSubScreen`, `DifficultySubScreen`, `NationSubScreen`, `LeaderNameSubScreen`), implementing `supportsWindowedSubScreen()` across `NewGameScreen` and `SetupSubScreen` so setup flows respect `windowed_subscreens` over `MainMenuScreen`, presenting `@LOADERROR` and returning to `MainMenuScreen` if `AMER2.MP` fails to load.
- [`LoadGameScreen.h`](../src/viceroy/include/screens/LoadGameScreen.h) / `.cpp`: Save slot browser (`COLONY00.SAV`–`COLONY09.SAV` and `.VSV`), implementing `supportsWindowedSubScreen()` so it respects `windowed_subscreens` over `MainMenuScreen`.
- [`GameScreen.h`](../src/viceroy/include/screens/GameScreen.h) / [`GameScreen.cpp`](../src/viceroy/src/screens/GameScreen.cpp) / [`GameScreenDialogs.cpp`](../src/viceroy/src/screens/GameScreenDialogs.cpp): Primary overworld gameplay coordinator. Multiplexes modal dialogs, `GameMenu`, `MapViewportWidget`, `SidePanelWidget`, `UnitMoveAnimation` state machine, drag-to-move GoTo orders, turn execution (`endTurn()`), sequential turn-start alert/woodcut queues (`processNextTurnAlert()`), and sequential tile-by-tile turn-start animations for human `GoTo` and `Trade Route` units (`processNextAutoMoveUnit()`).
- [`ColonyScreen.h`](../src/viceroy/include/screens/ColonyScreen.h) / [`ColonyScreen.cpp`](../src/viceroy/src/screens/ColonyScreen.cpp): Interactive colony management screen coordinating the 5 colony sub-widgets, drag-and-drop citizen/unit reassignment, profession selection dialog (`openSelectProfessionDialog`), build queue dialog (`openConstructionDialog`), rush buying (`promptRushBuyDialog`), arming/equipping via warehouse bins, and colony abandonment (`@ABANDON`, `@KEEPSTOCKADE`).
- [`EuropeScreen.h`](../src/viceroy/include/screens/EuropeScreen.h) / `.cpp`: European home port screen.
- [`EditTradeRouteScreen.h`](../src/viceroy/include/screens/EditTradeRouteScreen.h) / `.cpp`: 320×200 trade route editor (`PaletteIndex::TradeRouteBg`) displaying up to 4 stops, 6 unload/load commodity icons per stop (`ICONS.SS`), route renaming (`@TRADENAME`), paginated stop editing (`@TRADESTART` / `(Delete Destination)`), and cargo pickers (`@CARGOUNLOAD` / `@CARGOLOAD`).
- [`LaborAdviserScreen.h`](../src/viceroy/include/screens/LaborAdviserScreen.h) / `.cpp`: Interactive colonial labor census report (`REPORT4.PIK`, `F4`) tabulating all 26 professions across 3 columns with zoom-to-location navigation.
- [`CongressScreen.h`](../src/viceroy/include/screens/CongressScreen.h) / `.cpp`: Two-phase Continental Congress sequence (`F3` / Reports menu). Phase 1 renders `REPORT3.PIK` ("CONTINENTAL CONGRESS ACTIVITIES", next candidate with bell progress, national Rebel/Tory sentiment with crown icons, Royal Expeditionary Force composition, and elected fathers list with OK button). Any keypress or mouse click seamlessly transitions to Phase 2 rendering `CCBKGD.PIK` with all 25 elected Founding Fathers composited in authentic Z-index order.
- [`TerrainInfoScreen.h`](../src/viceroy/include/screens/TerrainInfoScreen.h) / `.cpp`: `F1` Terrain Information Screen rendering `WOODPANL.PIK` with tile coordinates, terrain names, road/plowing status, movement cost, defense/ambush bonuses, pioneer improvements, and 8-commodity yield matrix with deep-linking to Colonizopedia.
- [`ReligiousAdviserScreen.h`](../src/viceroy/include/screens/ReligiousAdviserScreen.h) / `.cpp`: `F2` Religious Adviser Screen rendering `REPORT2.PIK` with national crosses accumulation, immigrant progress bar, docks recruit queue, and colony church/cathedral/preacher census with click-to-zoom navigation.
- [`EconomicAdviserScreen.h`](../src/viceroy/include/screens/EconomicAdviserScreen.h) / `.cpp`: `F5` Economic Adviser Screen rendering `REPORT5.PIK` with 16-commodity volume, European prices, net yield after taxes, active boycotted goods highlighted in `DeficitRed`, building upkeep breakdown, and treasury gold balances.
- [`ColonyAdviserScreen.h`](../src/viceroy/include/screens/ColonyAdviserScreen.h) / `.cpp`: `F6` Colony Adviser Screen rendering `REPORT6.PIK` with tabulated overview of colonies, populations, food balances, construction projects, turns remaining, and Sons of Liberty percentages with click-to-zoom.
- [`NavalAdviserScreen.h`](../src/viceroy/include/screens/NavalAdviserScreen.h) / `.cpp`: `F7` Naval Adviser Screen rendering `REPORT7.PIK` with fleet census, locations (in colonies, high seas with voyage turns, European port), destinations, and cargo holds summary with direct map unit focus or Europe screen opening.
- [`ForeignAffairsScreen.h`](../src/viceroy/include/screens/ForeignAffairsScreen.h) / `.cpp`: `F8` Foreign Affairs Adviser Screen rendering `REPORT8.PIK` with European rival portraits (`MYR0.SS`..`MYR3.SS`), peace/war status, colonies, population, and military strength intelligence (disclosed via Jan de Witt).
- [`IndianAdviserScreen.h`](../src/viceroy/include/screens/IndianAdviserScreen.h) / `.cpp`: `F9` Indian Adviser Screen rendering `REPORT1.PIK` with 8 native tribes, chieftain portraits (`IND*A*.SS`), attitude/alarm status, settlements discovered, active missions, and skills taught.
- [`ScoreScreen.h`](../src/viceroy/include/screens/ScoreScreen.h) / `.cpp`: `F10` & Endgame Colonization Score Screen rendering `WOODPAN2.PIK` with population icons (`ICONS.SS`), Congress roster, Gold/Rebel Sentiment (`TextGreen`), Total Score (`BrightYellow`), and progress bar; chains via `onDismiss` into `RankScreen` on retirement/completion.
- [`RankScreen.h`](../src/viceroy/include/screens/RankScreen.h) / `.cpp`: Second screen in the DOS retirement/completion sequence (`WOODPAN2.PIK`), playing rank-based endgame music (`SmokyTune`, `JineTheCavalry`, `FiddlersDance`), rendering `@EXPLOITS` rating header, sunken-framed `SCORE%02d.SS` portrait with `%STRING0` dedication caption at `y=142`, and the bottom-right `@SCORE` rank ladder ascending to the achieved rank before transitioning to `HallOfFameScreen`.
- [`ColonizopediaScreen.h`](../src/viceroy/include/screens/ColonizopediaScreen.h) / `.cpp`: Interactive 2-mode Colonizopedia encyclopedia (`WOODPANL.PIK`) supporting category/complete paginated topic grids (`MENU.TXT @PEDIA`: Cargo, Units, Terrain, Skills, Buildings, Founding Fathers, Miscellaneous, Complete) with sunken wooden bevel buttons and fitted sprites, plus DOS-authentic article pages rendered directly on `WOODPANL.PIK` (`PediaGold` tiny header/emphasis, `TextGreen` body text parsed from `PEDIA.TXT`, Cargo production chain rows showing profession + single + 6 compacted resource icons, and Unit showcases displaying all unframed icon variations from `ICONS.SS` with single-line `Combat`/`Moves`/`Cargo Holds` stats from `NAMES.TXT` & `LABELS.TXT` directly above the unit title), exiting directly back to the caller.
- [`WoodcutScreen.h`](../src/viceroy/include/screens/WoodcutScreen.h) / `.cpp`: Modal overlay (`isOverlay() == true`) rendering `WOODFRAM.SS`, `WDCUT01.SS`–`WDCUT13.SS`, 3-slice `NAMEPLAT.SS` plaque, `FONT-NP.FF` engraved title from `WOODCUT.TXT`, and milestone fanfare.
- [`KingAudienceScreen.h`](../src/viceroy/include/screens/KingAudienceScreen.h) / `.cpp`: Data-driven Royal Audience modal overlay (`isOverlay() == true`, `isResponsiveFullWindow() == true`, `KING.SS` base + `KING2.SS` 8-frame pinky-ring animation composited via `DialogRenderer`, `PaletteIndex` colors, track `0x3E`) handling `@KINGTAX`/`@KINGWIFE`/`@KINGWAR`/`@KINGNAVACT`/`@KINGSTAMPACT`, `@TAXOPTIONS`, `@KINGVICTORY`, `@KINGMERCY`, `@KINGFRIGATE`, `@KINGFUND`, `@KINGRAISE`, `@KINGLOWER`, and `@KINGNOTHING`.
- [`HallOfFameScreen.h`](../src/viceroy/include/screens/HallOfFameScreen.h) / `.cpp`: Top-5 campaign Hall of Fame viewer (`WOODPANL.PIK`, `@MISC[192]` header) backed by [`HallOfFame`](../src/viceroy/include/game/HallOfFame.h) (`HALLFAME.DAT`, 210 bytes), rendering 3-line formatted entries sorted by `ratingPercent` with yellow highlighting for newly recorded placements (including 6th-place overflow into row 4).
- [`DeclarationSignatureScreen.h`](../src/viceroy/include/screens/DeclarationSignatureScreen.h) / `.cpp`: Declaration of Independence ceremony screen rendering `DECOIND.PIK` (320x200), animated calligraphic cursive stroke lettering from `DEC-UPP*.SS` and `DEC-LOW*.SS` using palette index 255 transparency and pen ascent ($X=126, Y=148$), followed by the signature flourish underline squiggle (`DEC-SQIG.SS`).
- [`ClosingCelebrationScreen.h`](../src/viceroy/include/screens/ClosingCelebrationScreen.h) / `.cpp`: Victory celebration sequence rendering `CLOSING.TXT` animations with track `0x3D`, followed by the final score rating (`@EXPLOITS`), historical epitaph title from `@SCORE` (24 ranks), and `@SCORED` decision prompt.

---

### 2.4 `src/viewer` — Strategy-Based Asset Inspector & Exporter

`viewer` is a standalone developer tool built around the **Strategy Pattern** ([`ViewerContext.h`](../src/viewer/include/strategies/ViewerContext.h) implemented by [`SDLViewer.h`](../src/viewer/include/SDLViewer.h) / `SDLViewer.cpp`, alongside [`AssetViewer.h`](../src/viewer/include/AssetViewer.h) / `AssetViewer.cpp`, `main.cpp`, and `stb_image_write.h`):

| Strategy (`src/viewer/include/strategies/`) | Supported Formats | Capabilities |
| :--- | :--- | :--- |
| [`PaletteViewer.h`](../src/viewer/include/strategies/PaletteViewer.h) | `.PAL` (`VICEROY.PAL`) | $16\times16$ color swatch grid, index and RGB inspection. |
| [`PictureViewer.h`](../src/viewer/include/strategies/PictureViewer.h) | `.PIK` | Full-screen picture display and transparency mask toggling. |
| [`SpriteViewer.h`](../src/viewer/include/strategies/SpriteViewer.h) | `.SS` | Frame-by-frame sprite sheet browsing, dimensions, and anchor offsets. |
| [`FontViewer.h`](../src/viewer/include/strategies/FontViewer.h) | `.FF` | ASCII glyph grid, character metrics, and sample text rendering. |
| [`AnimationViewer.h`](../src/viewer/include/strategies/AnimationViewer.h) | `OPENING.TXT`, `CLOSING.TXT`, `WOODCUT.TXT` | Cutscene playback and frame stepping. |
| [`MapViewer.h`](../src/viewer/include/strategies/MapViewer.h) | `.MP`, `.SAV` | Full map/savegame terrain & entity rendering, layer toggling, and image export (`--export`). |
| [`AudioViewer.h`](../src/viewer/include/strategies/AudioViewer.h) | `COLDIG.BIN` | Waveform visualization, playback of all 35 digitized SFX, and WAV export (`--export`). |
| [`SoundtrackViewer.h`](../src/viewer/include/strategies/SoundtrackViewer.h) | `GSOUND.COL` | Interactive 38-track MIDI jukebox player, voice activity display, and SMF `.mid` export (`--export`). |

---

## 3. Runtime Control & Data Flows

### 3.1 Startup & Service Injection (`main.cpp`)

[`src/viceroy/src/main.cpp`](../src/viceroy/src/main.cpp) is the composition root:

1. Parses CLI flags (`--native`/`--1x`/`--320x200`, `--2x`, `--3x`, `--assets=<dir>`, `--saves=<dir>`, repeatable `--ext=<dir>`, `--config=<path>`, or positional directory argument; otherwise resolving via `VICEROY_ASSETS_PATH`, `[paths] assets_path` in `viceroy.cfg`, or `ClientConfig::defaultAssetsDir()`) and discovers the built-in `extensions/` directory.
2. Initializes SDL2 (`VIDEO | EVENTS | AUDIO`); if no valid assets directory was resolved, runs `promptForAssetsSetup()` (before `VICEROY.PAL`/`GAME.TXT` exist, using pure SDL2 and an embedded 8×8 font) to validate and optionally copy assets into `ClientConfig::defaultAssetsDir()` or persist `assets_path` in `viceroy.cfg`. Then creates the resizable game window (default $640 \times 400$ at $2\times$, or selected `--1x`/`--2x`/`--3x` scale over virtual $320 \times 200$) and hardware-accelerated `SDL_Renderer`.
3. Instantiates `FontManager`, loads standard `.FF` fonts and `VICEROY.PAL`, failing and terminating immediately if either is missing.
4. Instantiates `Colonize::GameData` and loads all required structured tables and text files (`NAMES.TXT`, `GAME.TXT`, `LABELS.TXT`, `MENU.TXT`, `PEDIA.TXT`, `COLONY.TXT`, `TRIBE.TXT`, `WOODCUT.TXT`) merged with `*.EXT` extension overlays (`ExtensionLoadOptions`), terminating immediately if mandatory base loading fails.
5. Initializes `DialogManager` from `GameData::getGameText()` and `LabelManager` from `GameData::getLabels()`, terminating immediately if either parsed table is empty.
6. Initializes `DialogRenderer` and `AssetManager` with the global palette and renderer, and creates `TextCache`.
7. Initializes `SoundManager` (`COLDIG.BIN` and `GSOUND.COL`).
8. Configures `ScreenManager` with all shared services, pushes `MainMenuScreen` as root, pushes `OpeningCinematicScreen` on top, and enters the 60 FPS main loop.

### 3.2 Screen Stack & Overlay Rendering

`ScreenManager` maintains a `std::vector<std::unique_ptr<Screen>>` stack and processes transitions (`Push`, `Pop`, `Replace`, `SetRoot`) via a deferred queue (`applyPendingTransitions()`) after `handleEvent()` and `update()` to prevent use-after-free bugs when a screen replaces or pops itself. On `Pop`, `ScreenManager` calls `top->onExit()`, calls `onResume()` on the underlying screen, invokes `top->onPopped()` (not called on `Replace`, `SetRoot`, or `~ScreenManager()` teardown), and resets `top`. `~ScreenManager()` sets `_destroying = true`, ignores nested transition requests, and drains screens top-down while clearing pending transitions.

- **Normal Screens:** Only the top screen on the stack is rendered.
- **Overlay Screens (`screen->isOverlay() == true`, e.g., `WoodcutScreen`):** `ScreenManager::render()` first renders the underlying screen (`_screens[size - 2]`) and then renders the overlay screen on top, allowing decorative woodcut frames (`WOODFRAM.SS`) to sit directly over the live overworld map.

### 3.3 Gameplay Action Dispatch & Turn Lifecycle

```mermaid
sequenceDiagram
    participant Player
    participant GS as GameScreen
    participant Move as MovementSystem / FogOfWarSystem / ExplorationSystem
    participant Act as UnitActionSystem
    participant Turn as TurnSystem / Colony
    participant State as GameState

    Player->>GS: Input (Key / Mouse Click / Drag / Menu)
    alt Unit Step or Drag-Move GoTo
        GS->>Move: findPath() & startUnitMoveAnimation()
        Note over GS: Interpolate subpixel position (0.50s or 0.25s)
        GS->>Move: executeMove(state, gameData, unitIdx, toX, toY)
        Move->>State: Deduct sub-points, move contained passengers, reveal FoW
        opt First New World Land Sighted
            GS->>Player: Push WoodcutScreen(DiscoveryOfNewWorld) -> @LANDHO dialog
        end
        opt Lost City Rumor Entered
            Move->>GS: RumorResolution (@LOSTCITY1..9 / @SCREWED)
            GS->>Player: Advisor Dialog (MSS3.SS) / @BURIAL1..3 / @LOSTCITY0
        end
        Note over GS: Inter-step pause (0.20s) then advance or cycle unit
    else Stationary Order (F, S, R, P, B, Space, Shift-D)
        GS->>Act: setUnitOrder() / executeFoundColony() / disbandUnit()
        Act->>State: Update UnitData / Create ColonyData
        GS->>Act: focusNextMovableUnit(state)
    end

    opt All Movable Units Exhausted (or Player Ends Turn)
        GS->>Turn: TurnSystem::advanceTurn(state, gameData, nullptr, true, true)
        Turn->>State: 1. Colony production, growth, starvation, builds, SoL, schools
        Turn->>State: 2. UnitActionSystem::advanceTurnUnits (reset MP, pioneers, fortify)
        Turn->>State: 3. Advance calendar (1492-1600 annual / 1600+ Spring-Autumn)
        Turn-->>GS: TurnExecutionResult (TurnAlerts + WoodcutEvents)
        GS->>Player: Execute AI factions one-by-one (Native 0..7, Euro 0..3, REF, Macro), animating moves observed adjacent to human units/colonies
        GS->>Player: Sequentially present Woodcuts & TurnAlerts (centering camera)
        GS->>Player: Animate human GoTo & Trade Route units tile-by-tile (processNextAutoMoveUnit)
    end
```

---

## 4. Core Architectural Invariants (Mandatory Rules)

All code and documentation changes **must** uphold these three core policies:

### 4.1 Palette-Driven Color Policy
- Every color rendered in UI widgets, dialogs, borders, text, mini-maps, colonies, units, and map tiles **must** come from the 256-color palette (`VICEROY.PAL`) via `PaletteIndex` constants in [`PaletteConstants.h`](../src/viceroy/include/PaletteConstants.h) and `Screen::getColor(index)` / `ScreenManager::getColor(index)`.
- **Never** hardcode ad-hoc `SDL_Color{r, g, b, a}` literals in UI or rendering code when a palette index exists.

### 4.2 Data-Driven Architecture & Zero Hardcoding Policy
- `GameState` stores **only mutable session state** (unit coordinates, colony stockpiles, building flags, fog of war bits).
- `Colonize::GameData` is the **single canonical source of truth** for all numerical gameplay rules and user-facing text:
  - Terrain yields, movement costs, defense bonuses: `NAMES.TXT` (`@UNFORESTED`, `@FORESTED`, `@OTHER`)
  - Resource bonuses: `NAMES.TXT` (`@RESOURCE`)
  - Building hammer/tool costs, population prerequisites: `NAMES.TXT` (`@BUILDING`)
  - Unit movement, attack/defense, cargo holds, costs: `NAMES.TXT` (`@UNIT`, `@ORDERS`)
  - Profession titles, education levels, Europe recruit costs: `NAMES.TXT` (`@PROFESSION`)
  - Commodity prices, floors/ceilings, volatility: `NAMES.TXT` (`@CARGO`)
  - Nations, leaders, tribes, Founding Fathers, difficulties: `NAMES.TXT`, `TRIBE.TXT`, `COLONY.TXT`
  - All dialogs, labels, menus, and Colonizopedia entries: `GAME.TXT`, `LABELS.TXT`, `MENU.TXT`, `PEDIA.TXT`, `WOODCUT.TXT`
- **Never** hardcode gameplay numbers or user-facing strings in C++ source files.

### 4.3 Living Documentation & `docs/` Sanctity Policy
- Whenever engine mechanics, formulas, or architectural structures change, update the relevant permanent specifications under `docs/` (`architecture-overview.md`, `dev-guide.md`, `game-formulas.md`, `game-state.md`, `gameplay-mechanics-epics-stories.md`, `codebase-inconsistencies.md`, `index.md`, `README.md`) immediately.
- Keep temporary walkthroughs, scratch scripts, and verification screenshots strictly outside `docs/`, and always use `.png` format for images.

### 4.4 Token Efficiency & File Editing Policy
- **Targeted IDE Edits by Default**: Use `edit_file` (or `write_file` with `Append: true` / for brand-new files) for localized edits so open editor buffers remain synchronized.
- **No Full-File Overwrites**: Avoid `write_file` (`Overwrite: true`) on large existing files when targeted `edit_file` edits apply.
- **Shell/Python Bypass for Bulk Edits ("Token Maxxing")**: Whenever an edit would cost significantly more tokens with `edit_file` / `write_file` (cross-file renames, bulk repetitive edits, large table reformatting, or multi-hundred-line mechanical transformations), bypass the in-editor tools and run a concise shell command or Python script via `run_command`.

---

## 5. Quick Reference: Where to Extend the Codebase

| Task | Primary Files to Inspect / Modify |
| :--- | :--- |
| Add or modify binary/text asset parsers | `src/colonize/include/colonize/GameData.h`, `TextParser.h`, `SaveGame.h` |
| Add or modify overworld unit movement, pathfinding, or transports | `src/viceroy/include/game/MovementSystem.h`, `FogOfWarSystem.h`, `UnitSelectionDialog.h`, `tests/test_movement_system.cpp` |
| Add or modify unit orders, pioneering, or colony founding | `src/viceroy/include/game/UnitActionSystem.h`, `src/viceroy/src/screens/GameScreenDialogs.cpp`, `tests/test_colony_founding.cpp` |
| Add or modify colony economics, yields, buildings, or citizen jobs | `src/viceroy/include/models/Colony.h`, `src/viceroy/include/screens/ColonyScreen.h`, `src/viceroy/src/widgets/colony/` |
| Add or modify combat mechanics, odds, or sieges | `src/viceroy/include/game/CombatSystem.h`, `tests/test_combat_system.cpp` |
| Add or modify revolution, REF, intervention, or scoring | `src/viceroy/include/game/CombatSystem.h`, `TurnSystem.h`, `GameState.h`, `tests/test_revolution_system.cpp` |
| Add or modify turn progression, alerts, or woodcuts | `src/viceroy/include/game/TurnSystem.h`, `src/viceroy/include/screens/WoodcutScreen.h`, `tests/test_turn_system.cpp` |
| Add or modify modal dialogs or advisor portraits | `src/viceroy/include/widgets/Dialog.h`, `src/viceroy/include/rendering/DialogRenderer.h` |
| Add a new game screen or adviser report | `src/viceroy/include/screens/`, `src/viceroy/include/game/GameAction.h`, `src/viceroy/src/screens/GameScreen.cpp`, `src/viceroy/CMakeLists.txt` |
| Add a new format inspector to `viewer` | `src/viewer/include/strategies/ViewerContext.h`, `src/viewer/include/SDLViewer.h`, `src/viewer/CMakeLists.txt` |

See also:
- [AI Engines & Diplomacy Specification](ai-engines-specification.md)
- [Development Guide](dev-guide.md)
- [Game State Documentation](game-state.md)
- [Game Formulas & Engine Rules Reference](game-formulas.md)
- [Gameplay Mechanics: Epics & User Stories](gameplay-mechanics-epics-stories.md)
- [Display Scaling, Smooth Zoom & Sub-Screen Windowing (Post-1.0)](display-scaling-and-zoom-roadmap.md)
- [Asset & Savegame Extension Framework (Post-1.0)](asset-and-save-extension-roadmap.md)
- [Codebase Inconsistencies](codebase-inconsistencies.md)
