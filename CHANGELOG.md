# Changelog

All notable changes to Viceroy are documented in this file.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [0.9.7] - 2026-12-24

### Added
- Added **Play Sequences** (`@VICEROY_SEQUENCES`) to the **Cheat** menu via `extensions/MENU.TXT.EXT` (`@CUP`) and `extensions/GAME.TXT.EXT`, allowing on-demand preview of the King's Audience (Tax Demand), Opening Cinematic, Declaration of Independence signature ceremony, and Closing Celebration without mutating campaign state.
- Added a foreign nation / native tribe turn indicator at the bottom of the right sidebar (`SidePanelWidget`): during another nation's or tribe's turn, displays `"Waiting for your turn"` and `"(Press space to skip)"` (in gold when skippable, loaded from `extensions/LABELS.TXT.EXT` `@MISC[222..223]`), plus an 8px-high full-width color stripe in the faction's palette color with the faction name (`NAMES.TXT @COUNTRY` / `@TRIBES`) centered on top of the stripe in the tiny font using the faction's darker palette tone. Pressing `Space` during AI turn playback skips all remaining turn animations while still applying all AI moves and advancing directly to the player's next turn.
- Added **Foreign Move Sight Radius** (`foreign_move_sight_radius`, default `1 tile`, choices `1/2/3/4/5/8/12 tiles`) to the **Gameplay & Engine Caps** (`@VICEROY_GAMEPLAY`) dialog and `GameState` (`getForeignMoveSightRadius` / `setForeignMoveSightRadius`), allowing players to expand the watched tile radius around their colonies and units over explored terrain while defaulting to the authentic MS-DOS 1-tile adjacency rule.
- Display `Go To` order destinations in the right side panel (`SidePanelWidget`) for all units with a `Go To` order: shows the nation's `@HOMEPORT` name from `NAMES.TXT` (plus `(<Pacific>)` loaded from `extensions/LABELS.TXT.EXT` `@MISC[221]` when routing through the Pacific Ocean), the target colony name when heading to a colony, or `(x,y)` coordinates otherwise, with automatic line wrapping to fit the 80px panel.

### Changed
- Reaching the 1800 / 1850 forced retirement year (`@RETIRING` / `@RETIRING2`) now prompts `@SCORED` (`"That's all."` / `"Keep playing anyway."`) after `ScoreScreen` → `RankScreen` → `HallOfFameScreen`, matching the post-independence victory flow; continuing sets `GameState::isRetirementScored()` (persisted in `SaveGameHeader::revolutionFlags` bit 6) so retirement alerts do not re-trigger on subsequent turns. Manual `GAME -> Retire` continues to return directly to the Main Menu.

### Fixed
- Fixed missing macOS window decorations (title bar and window controls) after disabling Fullscreen in display options: created the initial window bordered/resizable before entering fullscreen (`main.cpp`) and forced Cocoa to re-apply the titled/resizable style mask (`SDL_SetWindowBordered` / `SDL_SetWindowResizable`) when exiting fullscreen in `ScreenManager::applyDisplayConfig()`.
- Fixed the King Audience display (`KingAudienceScreen`) and pinky-ring animation (`Dialog` / `DialogRenderer`): rendered royal audiences as authentic responsive overlays over the map (instead of using the War of Independence `KINGLSS1.PIK` / `KINGLOSE.SS` / `KINGWIN.SS` throne-room backdrops), mapped all King audience dialogs to `KING.SS`, and composited the 8-frame `KING2.SS` right-arm/pinky-ring overlay on top of `KING.SS` matching the original pacing (initial pause before raising the ring, advancing frames `0 → 7` once and holding on the extended ring frame).
- Rendered `EuropeScreen` action buttons (`RECRUIT`, `PURCHASE`, `TRAIN`) in their sunken/pressed state matching the original behavior (inverted `ButtonHighlight`/`InactiveBorder` bevel, `White` interior fill, `LightGray` hotkey, `Black` label) for as long as the opened message dialog remains open.
- Adjusted the colony screen lower-left rebel and Tory sentiment percentage labels in `ColonyMiddleSectionWidget` 4px outward (rebel sentiment moved left from `x=19` to `x=15`, Tory sentiment moved right from `x=100` to `x=104`).
- Fixed AI foreign and native unit move visibility (`AITurnManager::isForeignMoveVisibleToPlayer`) matching the original behavior: removed the permanent Layer 3 map-exploration check (`FogOfWarSystem::isTileVisible`) so distant moves across explored terrain are no longer animated—only moves starting or ending within Chebyshev distance ≤ 1 of a human colony or on-map non-REF human unit (or when Cheat → Reveal Map is active) are shown, still gated by `Show Foreign Moves` / `Show Indian Moves` for non-combat moves.
- Fixed spurious `DISCOVERY OF THE PACIFIC OCEAN` woodcut triggers during/after AI turns: removed the end-of-turn full-map visibility scan from `TurnSystem::advanceTurn()`, updated `TurnSystem::isPacificOceanTile()` to use authentic MS-DOS Layer 1 bit `0x20` Pacific markers (with a fallback that excludes eastern Atlantic halves of all-water rows), checked the 3×3 neighborhood around moving human units in `TurnSystem::checkMapExploreMilestonesWithContacts()` so land and sea discoveries trigger immediately on the human player's move (and strictly once via `events.discoveryOfThePacificOcean`), and gated exploration milestones on `actingNation == humanNation` with `PlayerControl::Human`.
- Fixed missing or stale `GAME.TXT` messagebox placeholder substitutions across `@DEMOTE` (all combat demotion branches in `CombatSystem::resolveCombat`), `@ARTILLERY` / `@ARTILLERY2` (routed damaged/destroyed artillery away from `@DEMOTE` with nationality and unit name tokens), `@CONTINENTAL` and `@VETERAN` (populated winning unit class and cleared stale loser tokens), `@SUREDISBAND` (populated active unit name), `@NOTENOUGH` in native war-incitement (populated treasury gold), `@TRADE1` (populated `%NUMBER1$` haggle counter-offer), `@KINGGALLEON3` (`%NUMBER0` key cleanup), and zero-valued `%NUMBER0..2` substitutions in `GameScreen::processNextTurnAlert()`.
- Fixed `NativeSystem::computeVillageMarket` to query `GameData::getOtherTerrain()` for Mountain and Hill tiles so tribal silver (`silverBonus`) and ore yields are properly counted instead of falling back to base terrain tables.
- Fixed tribal supply depletion on negative `IndianRelationsData::stock[]` values (`traded < 0`) in `NativeSystem::computeVillageMarket` so buying 100 tons depletes supply symmetrically instead of truncating toward zero.
- Fixed `NativeSystem::evaluateTradeOffer` haggle `counterOffer` increments to scale proportionally with partial cargo lot sizes and used `std::stable_sort` for deterministic `BADCARGO` alternative recommendations.
- Fixed AI unit-loop index invalidation in `ClassicUnitTactics` when `CombatSystem::resolveCombat` removes embarked passengers at indices `<= attackerUnitIndex` (`CombatResult::removedAtOrBeforeAttacker`).
- Fixed AI naval units stalling on coastal Indian villages during greedy 1-step fallback in `ClassicUnitTactics::executeMoveStep` by skipping intermediate native villages.
- Fixed dragging colonists onto Muskets or Tools warehouse bins in `ColonyScreen::handleWarehouseBinCitizenInteraction` to honor the **Allow Abandoning Fortified Colonies** (`allow_abandon_fortified_colony`) option.
- Fixed `Screen::handleModalDialog` to consume numpad, `Home`, and `End` keys in its fallback path when a text input field is focused.
- Fixed `AssetSetup` BFS discovery (`resolveSourceAssetsDirectory`) to enforce `kMaxVisitedDirs` inside the inner directory loop using non-throwing `directory_iterator::increment(iterEc)`, and isolated `detectInstalledAssetsDirectory` from host Steam roots when custom `extraSteamRoots` are supplied.
- Fixed `SidePanelWidget` long-word wrapping (`wrapPanelTextLines`), bottom-overflow clipping in `renderTileUnitList` for multi-line wrapped `Go To` labels, and `(0,0)` coordinate formatting.
- Fixed `ORDERS -> Go to Port` (`@SAILPORT`) when selecting **Europe** (and Europe-bound trade route sea-lane selection) to route ships to the reachable High Seas (`SeaLane`) tile minimizing total travel turns via `MovementSystem::findBestSeaLaneForEurope`, factoring in naval sailing turns plus transatlantic transit time (including the +2-turn Pacific Ocean malus until **Ferdinand Magellan** joins the Continental Congress, evaluating Atlantic shortcuts even when starting on a Pacific `SeaLane`, and not prematurely departing on an intermediate Pacific `SeaLane`).
- Fixed clicking or activating `(More)` in the colony colonist profession selection dialog (and other chained `ColonyScreen` modal dialogs) closing the dialog instead of opening the outside-colony profession assignment dialog (`SELECT_BARRIER_PROFESSION`) or next page, by routing all `ColonyScreen` dialog replacements/closures through `setActiveDialog()`/`closeActiveDialog()` and retaining the active dialog `shared_ptr` across `handleModalDialog()`.
- Fixed AI land units moving or appearing over water by forbidding intermediate water tiles in `MovementSystem::findPath` for land units, guarding `ClassicUnitTactics::executeMoveStep` and `ClassicNativeController` against stepping land units onto water, removing embarked passengers when a ship is damaged or sunk in `CombatSystem::resolveCombat`, and resolving carrier membership/passenger positions and `transportChain` unlinking against `_aiPlayback.playbackUnits` during AI move playback (`MapViewportWidget` / `GameScreen::applyAIPlaybackMoveUpdate`).
- Fixed foreign AI nations failing to sail their starting ships off the High Seas, disembark their Pioneer/Soldier expeditions, and found colonies on generated maps (`ClassicUnitTactics`): added water-BFS passenger delivery (`findPassengerDeliveryTarget` / `disembarkAllPassengers`) so ships carrying passengers sail to a reachable friendly coastal colony or best coastal colony site and disembark ashore, assigned `kOrderAI5` to Pioneers (and fallback land units when no Colonist/Pioneer is present) when the nation has no colony on the continent, and routed idle empty transports back to Europe (`kOrderAI18`) when dock units are waiting.
- Fixed additional AI logic bugs across `ClassicUnitTactics`, `ClassicEuropeLogistics`, `ClassicColonyGovernor`, `ClassicDiplomacyStrategy`, and `ClassicNativeController`: routed partially loaded AI ships to Europe (`kOrderAI18`) when no other coastal surplus remains and switched `kOrderAI18` to `MovementSystem::findBestSeaLaneForEurope` so ships never stall on unreachable opposite-ocean sea lanes; initialized AI-recruited `HardyPioneer` units in Europe with `100` tools; allowed AI indoor-specialist colonists (and colonists at colony cap or with no valid settlement site) to join existing friendly colonies via `Colony::addUnitToColony`; preserved teacher occupation `18` (instead of invalid `20`/`21`) in `ClassicColonyGovernor::reassignCitizens`; capped native horse breeding at `(activeVillages + 25) * 2` (`OVL12:1816`), applied tangible cargo/building damage on AI colony `@RAIDWREAK` raids, and used `cres.removedAtOrBeforeAttacker` for native field-combat indexing; and allowed foreign colony `@TRADEWITH` offers to draw from AI warehouse stocks `> 100` tons (clamped to `100` tons per hold).

## [0.9.6] - 2026-12-23

### Added
- Made ordinary (`unit_move_speed_ms`, default `500 ms`) and fast piece slide (`unit_fast_move_speed_ms`, default `250 ms`) unit movement animation speeds independently configurable in `ClientConfig` (`viceroy.cfg`) and exposed them in the **Gameplay & Engine Caps** (`@VICEROY_GAMEPLAY`) dialog.
- Added Steam (`libraryfolders.vdf` + Windows/macOS Boxer/Linux native, Flatpak, and Snap roots) and GOG Colonization asset auto-detection (`detectInstalledAssetsDirectory`) to pre-populate the first-run asset setup prompt without requiring Steam APIs.
- Added **Allow Abandoning Fortified Colonies** (`allow_abandon_fortified_colony`, off by default) to the **Gameplay & Engine Caps** (`@VICEROY_GAMEPLAY`) dialog, allowing colonists to leave colonies with a Stockade, Fort, or Fortress and abandon/destroy the colony when population reaches 0.

### Fixed
- Disabled macOS Fullscreen Spaces (`SDL_HINT_VIDEO_MAC_FULLSCREEN_SPACES=0`) so desktop fullscreen uses a borderless window without vertical mouse coordinate offsets under `sdl2-compat`/SDL3 or the macOS menu bar sliding down over the top game menu.
- Initialized `DialogRenderer` with actual renderer output dimensions on startup when launching directly into fullscreen.
- Added full numpad arrow (`KP_8/2/4/6/7/9/1/3`) and `Home`/`PageUp`/`End`/`PageDown` support across overworld movement/scrolling (`GameScreen`) and dialog/menu navigation (`Screen::handleModalDialog`, `MainMenuScreen`, `KingAudienceScreen`, `NewGameScreen`, `GameMenu`), while preserving numpad digit entry in focused text inputs.
- Hardened `AssetSetup` (`resolveSourceAssetsDirectory` / `copyRequiredAssets`) with bounded depth-6 BFS subfolder discovery for non-standard Colonization directory layouts, writable-permission handling when overwriting read-only CD-ROM/GOG files, required validation of `COLDIG.BIN` and `GSOUND.COL`, and post-copy validation of all 9 required core files.
- Managed `SDL_StartTextInput()` / `SDL_StopTextInput()` automatically via `Screen::wantsTextInput()` in `ScreenManager`, fixing broken keyboard text entry in colony naming, leader naming, save naming, trade route naming, and other text input dialogs (especially after first-run asset setup and under `sdl2-compat`/SDL3).
- Fixed naval trading with coastal Indian villages by allowing European ships to target adjacent coastal villages in `MovementSystem::canTraverse` (keeping the ship on its adjacent water tile and opening the village trade dialog).
- Replaced placeholder native trading prices in `NativeSystem` with the original village supply/demand, selling (`@TRADE0`/`@TRADE1`), and buying (`@BUY0`/`@BUY1`) pricing formulas (factoring 5×5 local terrain yields, capital bonuses, tribe `armedBraves`/`horseHerds`, difficulty, alarm, and `IndianRelationsData::stock[]` trade saturation).

## [0.9.5] - 2026-12-21

### Added
- Added `macos-15-intel` (`x86_64`) runner to the `.github/workflows/release.yml` macOS matrix so releases build both Apple Silicon (`arm64`) and Intel (`x86_64`) macOS app bundles.

## [0.9.4] - 2026-12-21

### Fixed
- Removed invalid `$<COMPILE_LANGUAGE:CXX>` `filesystem` link library rule in `src/viceroy/CMakeLists.txt` that broke Windows/MSVC CMake generation.
- Fixed Windows MSVC `CVT1100` duplicate manifest resource error by passing `viceroy.manifest` directly to `target_sources` on MSVC instead of embedding a second `RT_MANIFEST` in `viceroy.rc`.
- Resolved MSVC `/W4` narrowing conversion (`C4244`/`C4267`), local shadowing (`C4456`), nameless-struct (`C4201`), and CRT deprecation (`C4996`) warnings across `colonize` and `viceroy`.
- Added missing standard library headers for GCC 13 and MSVC builds (`<cstring>` in `ColonyScreen.cpp`, `<limits>` in `MovementSystem.cpp`, `<array>` in `ClassicNativeController.cpp`, and `<filesystem>` in `src/viewer/src/main.cpp`).
- Resolved GCC 13 compiler warnings and tightened cargo-hold bounds checks across `HallOfFame.cpp`, `GameScreenDialogs.cpp`, `Colony.cpp`, `ColonizopediaScreen.cpp`, `ColonyScreen.cpp`, and `ColonyMiddleSectionWidget.cpp`.
- Updated `scripts/build-appimage.sh` to populate top-level `AppDir/.DirIcon`, provide the `appdata.xml` AppStream alias, and use `LINUXDEPLOY_OUTPUT_VERSION` instead of deprecated `VERSION`.

## [0.9.3] - 2026-12-16

### Added
- Windows release builds use the official prebuilt SDL2 / SDL2_mixer packages (SHA-256 pinned) instead of compiling dependencies with vcpkg. Note: the official SDL2_mixer Windows build has no FluidSynth, so custom SoundFonts are not supported in the prebuilt Windows release (it uses the Windows built-in MIDI synthesizer); they are still honored on Linux and macOS, and on Windows when building from source against an SDL2_mixer with FluidSynth.

### Changed
- Updated documentation and metadata files in regards to the project's copyright.

## [0.9.2] - 2026-12-16

### Added
- GitHub Actions release workflow (`.github/workflows/release.yml`) building a Linux AppImage (Viceroy only), a self-contained macOS `Viceroy.app` (zipped), and a Windows x64 ZIP bundle on every version tag, then publishing them with SHA-256 checksums to a GitHub Release.
- Windows release builds use the official prebuilt SDL2 / SDL2_mixer packages (SHA-256 pinned) instead of compiling dependencies with vcpkg. Note: the official SDL2_mixer Windows build has no FluidSynth, so custom SoundFonts are not supported in the prebuilt Windows release (it uses the Windows built-in MIDI synthesizer); they are still honored on Linux and macOS, and on Windows when building from source against an SDL2_mixer with FluidSynth.
- `scripts/build-appimage.sh` for building the Viceroy Linux AppImage locally (bundles shared libraries via `linuxdeploy` plus their Debian copyright files).
- Original application icons (`SVG`, `PNG`, `ICO`, `ICNS`) and platform metadata for macOS (`Info.plist`), Windows (`viceroy.rc` / `viewer.rc` / High-DPI manifest), and Linux (`.desktop` and AppStream `.metainfo.xml`).
- Release packaging pipeline (`package_release` CMake target + `VICEROY_BUNDLE_RUNTIME_DEPS`) bundling required runtime shared libraries and third-party license texts alongside stripped Release binaries.
- Release helper (`scripts/release.sh`) and tag validation hook (`scripts/hooks/pre-push`) to keep `cmake/GitVersion.cmake` and `CHANGELOG.md` synchronized on releases.
- GNU General Public License v3 (`LICENSE`) for clean-room distribution.
- First-launch SDL2 asset setup prompt (`AssetSetup` / `AssetSetupPrompt`) allowing players to type, paste, browse, or drag-and-drop an existing Colonization installation folder and optionally copy required DOS files into Viceroy's shared user assets directory.
- Reusable cross-platform native OS file and directory picker helper (`NativeFileDialog`) wired into both the first-launch setup prompt and in-game `@type=dir` / `@type=file` configuration dialogs (`...` button and `Ctrl/Cmd+O`).
- CMake installation targets for `viceroy`, `viewer`, built-in `extensions/` (`*.EXT`), and `LICENSE` / `README.md`, plus CPack metadata and `GNUInstallDirs` support.

### Changed
- Removed bundled repo-local `assets/` directory assumptions and personal filesystem paths across code, tests, build files, and documentation; asset resolution now uses `ClientConfig::resolveAssetsPath()` (`--assets`, `VICEROY_ASSETS_PATH`, user `viceroy.cfg`, and shared user data directory).
- Updated `VICEROY_PATHS` and `VICEROY_AUDIO` dialog options in `extensions/GAME.TXT.EXT` to declarative `@type=dir` and `@type=file` fields with SoundFont `.sf2` filtering.

### Removed
- Removed repo-local `copy_assets` build/install rules and non-essential map preview image from `docs/`.

## [0.9.1] - 2026-12-15

### Fixed
- Fixed gameplay playthrough bugs across Sections 1–8 and hardened codebase across three review passes with updated engine documentation.

## [0.9.0] - 2026-12-10

### Added
- Epics 13–14: multi-scale display scaling, windowed sub-screens, `*.EXT` data/UI overlay framework, Viceroy Options (`OptionRegistry` + `ClientConfig`), and native `.VSV` user save format.

## [0.8.1] - 2026-12-07

### Fixed
- Code and documentation audit fixes, data-driven policy cleanup, and compiler warning elimination.

## [0.8.0] - 2026-12-04

### Added
- Completed Epic 12 for 1:1 MS-DOS gameplay parity.

## [0.7.1] - 2026-12-03

### Fixed
- Fixed MS-DOS `.SAV` unit/colony flags, Layer 2 owners, and tile chains.

## [0.7.0] - 2026-12-03

### Added
- Modular map generator, native tribe placement, and authentic Turn-0 setup.

## [0.6.0] - 2026-12-01

### Added
- Epic 8 AI engines, DOS save parity, dynamic maps, and new-game expeditions.

## [0.5.0] - 2026-11-23

### Fixed
- Proper end-of-turn handling and turn progression fixes.

## [0.4.0] - 2026-11-20

### Added
- Water color cycling and additional bug fixes.

## [0.3.0] - 2026-11-17

### Changed
- Version bump to 0.3.0.

## [0.2.0] - 2026-11-09

### Changed
- Initial tagged milestone 0.2.0.
