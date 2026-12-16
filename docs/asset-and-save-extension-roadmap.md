# Post-1.0 Roadmap: Non-Destructive Asset & Savegame Extension Framework

**Target Milestone:** Post-1.0 Release  
**Status:** Stories 14.1–14.3 (**Epic 14**) **Implemented**; Large-Map Completion & Custom World/AI Setup UI moved to **Epic 15** (Stories 15.1–15.2)

This specification defines Viceroy's **non-destructive extension framework** for augmenting or overriding original Colonization text/script assets (`GAME.TXT`, `MENU.TXT`, `LABELS.TXT`, `NAMES.TXT`, `PEDIA.TXT`, `COLONY.TXT`, `TRIBE.TXT`, `WOODCUT.TXT`) without modifying the original game files, alongside classic-compatible `.SAV` extensions, save slot management beyond 10 slots, and a versioned native save format for worlds exceeding classic MS-DOS limits (`> 227×255`).

---

## 1. Purpose & Asset Sanctity Principles

1. **Zero Modification of Original Game Assets:** Original DOS files in `<assetsPath>` (`GAME.TXT`, `MENU.TXT`, `LABELS.TXT`, `NAMES.TXT`, `PEDIA.TXT`, `COLONY.TXT`, `TRIBE.TXT`, palettes, sprite sheets) must remain untouched on disk so vanilla MS-DOS assets can be verified byte-for-byte or swapped cleanly between installations.
2. **Data-Driven Extension for Viceroy Features:** Post-1.0 features that expose new options, menus, labels, or mechanics (for example, new checkboxes in `@GAMEOPTIONS`, new `View` menu presets, or extended simulation toggles such as raised unit/colony caps) should integrate cleanly into `Colonize::GameData` ([GameData.cpp](../src/colonize/src/GameData.cpp)) and `Colonize::TextParser` ([TextParser.h](../src/colonize/include/colonize/TextParser.h)) rather than hardcoding text or fallback definitions in C++.
3. **Classic `.SAV` Compatibility vs. Explicit Native Format Break:** Standard campaigns up to `227×255` using `.SAV` extensions must keep extended state explicitly identifiable via a magic tag and never corrupt standard MS-DOS layouts when reading vanilla `.SAV` files. Features that exceed binary MS-DOS limits—specifically maps larger than `227×255` or widened `> 8`-bit entity coordinates/indices—will intentionally use an explicit, versioned Viceroy native save format rather than silently breaking DOS `.SAV` compatibility.

---

## 2. Companion Text Asset Overlays (`*.EXT`) `[IMPLEMENTED - Story 14.1]`

### 2.1 Discovery & Layered Load Precedence
When `Colonize::GameData::load(...)` parses each text asset, `TextParser` and `GameData` merge layers in ascending order of precedence (later layers win):
1. **Mandatory Base Files:** `<assetsPath>/<FILE>.TXT` (`TRIBE.TXT` and `WOODCUT.TXT` are optional for synthetic asset-less test fixtures).
2. **Built-in Extensions:** `extensions/<FILE>.TXT.EXT` (`ExtensionLoadOptions::builtinOverlayDirs`, auto-discovered from `./extensions` or relative to the `viceroy` binary).
3. **Asset Sidecar Overlays:** `<assetsPath>/<FILE>.TXT.EXT` (when `ExtensionLoadOptions::loadCompanionExt == true`).
4. **User / Scenario Overlays:** `--ext=<dir>/<FILE>.TXT.EXT` (`ExtensionLoadOptions::userOverlayDirs`, repeatable CLI flag; later directories take precedence).

Supported base/overlay pairs:
- `GAME.TXT` $\to$ `GAME.TXT.EXT` (dialogs, messageboxes, `@GAMEOPTIONS`, `@COLONYOPTIONS`, prompts)
- `MENU.TXT` $\to$ `MENU.TXT.EXT` (top menu bar sections & dropdown additions)
- `LABELS.TXT` $\to$ `LABELS.TXT.EXT` (UI section labels & captions; also merged by `LabelManager::loadFromFile`)
- `NAMES.TXT` $\to$ `NAMES.TXT.EXT` (units, buildings, cargo, professions, terrain, leaders, scenarios)
- `PEDIA.TXT` $\to$ `PEDIA.TXT.EXT` (Colonizopedia articles & Founding Father bios/effects)
- `COLONY.TXT` $\to$ `COLONY.TXT.EXT` (ordered historical colony names per nation)
- `TRIBE.TXT` $\to$ `TRIBE.TXT.EXT` & `WOODCUT.TXT` $\to$ `WOODCUT.TXT.EXT` (tribal dispersal tables & woodcut titles)

### 2.2 Overlay Syntax (`@OVERRIDE`, `@INHERIT`, & Positional Patching)
`*.EXT` files reuse the exact same Colonization text syntax—`@ENTRY` headers, formatting tags (`^`, `^^`, `{}`, `~`, placeholders such as `%STRING0` / `%NUMBER0`), comments (`;`), and UI directives (`@width=...`, `@x=...`, `@y=...`, `@smallfont[=true|false]`, `@checkbox[=true|false]`, `@options`, `@default=...`)—extended with merge and binding directives:

- **`@OVERRIDE`:** Replaces the matching base `@ENTRY` in `TextFile` in place (preserving entry order) with the UI properties, lines, options, or table rows defined in the `.EXT` entry.
- **`@INHERIT`:** Retains the existing base `@ENTRY` and selectively merges UI properties (`@width`, `@x`, `@y`, `@default`, `@smallfont`, `@checkbox`, `@advisor`, `@portrait`), body lines (`@lines`), options (`@options` or `@checkbox` shorthand), or CSV table rows.
  - Positional patch cursors inside `@INHERIT`: `@append` *(default)*, `@insert=<0-based-index>`, `@before=<target>`, `@after=<target>`, `@replace=<target>` (replaces the next single item while preserving `baseOrdinal` on classic menu options), and `@remove=<target>`. Targets match `@id=...`, 0-based index, normalized plain text, or CSV column-0 keys (e.g., `@replace=Caravel` in `NAMES.TXT.EXT`).
- **New `@ENTRY` (no base match):** Any `@NAME` not present in the base file is registered cleanly via `TextFile::addEntry(...)`.

### 2.3 Symbolic Handler, Action, Dialog & Portrait Binding
- **Classic Positional Stability:** Base `GameMenu` options record `TextOption::baseOrdinal`; inserting items via `@before=`/`@after=` or replacing text via `@replace=` without `@action=`/`@dialog=` never shifts classic `ActionId` assignments.
- **Symbolic Metadata Tags (inline at end of option line or on preceding lines):**
  - `@id=<name>`: Stable symbolic identifier exposed on `MenuItem::id` / `DialogOption::id` (`GameMenu::setItemEnabled`, `Dialog::findOptionById`, `Dialog::isOptionCheckedById`, `Dialog::setOptionCheckedById`, `Dialog::getOptionChoiceValueById`).
  - `@action=<ActionIdOrCustom>`: Binds a menu item or dialog option to a built-in `Viceroy::ActionId` (resolved case-insensitively via `actionIdFromName`) or a custom handler registered on `GameScreen::registerCustomMenuAction`.
  - `@dialog=<ENTRY_NAME>`: Opens or chains directly to a `GAME.TXT` / `GAME.TXT.EXT` dialog entry on activation.
  - `@type=<default|checkbox|dropdown|input|dir|file>` & `@choices=<A|B|C>`: Enables mixed-control dialogs mixing standard buttons, checkboxes, drop-down selector boxes (with static `|`-separated choices or dynamic choices populated by `OptionRegistry::ChoiceOptionBinding`), and inline text-input boxes (`OptionRegistry::TextOptionBinding`), including native OS directory/file picker `"..."` buttons (`dir` / `file` via `NativeFileDialog` and `Ctrl/Cmd+O`).
- **Dialog Advisor & Portrait Directives:** `@advisor=<naval|military|economic|exploration|religious|colony|none>` assigns authentic `MSS0.SS`–`MSS5.SS` portraits and `@portrait=<ASSET.SS|none>` sets a custom portrait sprite sheet (priority: `@portrait` > `@advisor` > `getAdvisorAssetForDialog`).

### 2.4 Practical Examples (`*.EXT` & C++ Binding)

#### 1. Menu Entries & New Top-Level Menus (`MENU.TXT.EXT`)
Add items to existing dropdowns (`@INHERIT`) using positional cursors without shifting classic `ActionId` bindings, or define brand-new top-level menu sections:

```text
@GAME
@INHERIT
@after=Sound Options
  ~Quick Save... @id=quick_save @action=OpenSaveGameDialog
@before=Exit to DOS
  Viceroy ~About... @id=viceroy_about @dialog=VICEROY_ABOUT
  Run ~Custom Tool @id=custom_tool @action=RunCustomTool
@replace=Exit to DOS
  ~Quit to Desktop

@VIEW
@INHERIT
@remove=Center View

@TOOLS
~TOOLS
  ~Display Options... @id=display_opts @dialog=DISPLAYOPTIONS
  ~Inspect World @id=inspect_world @action=RunWorldInspector

@END
```

#### 2. Custom Messageboxes, Portraits & Dialog Chaining (`GAME.TXT.EXT`)
Create new messageboxes with `@width`, `@advisor=`, `@portrait=`, `@smallfont`, `@checkbox`, formatting markers (`^`, `{}`, `~`, `_`), and declarative `@dialog=` / `@action=` / `@id=` option bindings:

```text
@VICEROY_ABOUT
@width=230
@advisor=colony
^Viceroy Engine Extension
_
This messagebox was added in GAME.TXT.EXT
without altering original DOS assets.

View ~Credits @id=open_credits @dialog=VICEROY_CREDITS
Open ~Game Options @id=open_opts @action=OpenGameOptionsDialog
~Close @id=close

@VICEROY_CREDITS
@width=210
@portrait=MYR0.SS
@smallfont
^Viceroy Contributors
_
Thank you for playing!

~OK

@NO_PORTRAIT_NOTICE
@width=190
@advisor=none
Plain notice without an advisor portrait.

~Dismiss

@DISPLAYOPTIONS
@width=210
@checkbox
Display Settings
@options
UI ~Scale @id=ui_scale @type=dropdown @choices=Auto|1x|2x|3x
Smooth mouse-wheel ~zooming @id=smooth_zoom
~Windowed sub-screens @id=windowed_subscreens

@END
```

#### 3. Extending or Overriding Existing Dialogs (`GAME.TXT.EXT`)
Append new checkboxes to `@GAMEOPTIONS` (keeping classic indices `0..7` untouched for `SaveGameHeader::gameOptions`), patch an option in place, or replace an entry completely with `@OVERRIDE`:

```text
@GAMEOPTIONS
@INHERIT
@id=smooth_zoom
Smooth mouse-wheel ~zooming
@id=windowed_subscreens
~Windowed adviser sub-screens

@RETIRE
@OVERRIDE
@default=2
End your campaign now?

Yes, ~retire
No, ~continue playing

@END
```

#### 4. Patching Tables, Labels, Colony Names & Woodcuts
All remaining `.TXT` assets support the same `*.EXT` overlay syntax:

```text
; NAMES.TXT.EXT — Patch a CSV row by column-0 key or append new rows
@UNIT
@INHERIT
@replace=Caravel
Caravel,       3, 5, 0, 2, 3, 3, 4, 0, 0, 2, 00100011

; LABELS.TXT.EXT — Append custom UI labels to an existing section
@MISC
@INHERIT
Custom Status Label

; COLONY.TXT.EXT — Insert a colony name after an existing entry
@ENGLISH
@INHERIT
@after=Newport
New Plymouth
@STOP

; WOODCUT.TXT.EXT — Override a woodcut plaque title by 0-based line index
@WOODCUT
@INHERIT
@replace=1
BRAVE NEW WORLD
```

#### 5. Launching with `--ext=<dir>` & C++ Handler Binding
Load overlays at runtime by placing `*.EXT` files in `extensions/` (auto-discovered), alongside `<assetsPath>`, or in one or more user/mod directories passed via `--ext=<dir>`:

```bash
./build/bin/viceroy --ext=mods/balance --ext=mods/ui_tweaks
```

Custom actions and symbolic options bind cleanly in C++ without brittle numeric offsets:

```cpp
// Bind a menu item or dialog option (@action=RunCustomTool) on GameScreen:
gameScreen.registerCustomMenuAction("RunCustomTool", [&gameScreen](const std::string& itemId) {
    // Enable/disable menu items dynamically by @id=
    gameScreen.getMenu().setItemEnabled(itemId, true);
});

// Read or update extended checkboxes by @id= in Dialog / DialogManager:
dialogManager.registerOptionActivatedCallback("DISPLAYOPTIONS", [](Viceroy::Dialog& dlg, int /*idx*/) {
    const bool smoothZoom = dlg.isOptionCheckedById("smooth_zoom");
    dlg.setOptionCheckedById("windowed_subscreens", !smoothZoom);
});
```

---

## 3. Savegame Extension Persistence & Settings Split `[IMPLEMENTED - Story 14.2]`

### 3.1 Global Config vs. Per-Save State (`ClientConfig` & `OptionRegistry`)
Extended options are cleanly partitioned between machine-local client preferences and per-campaign save state via [`OptionRegistry`](../src/viceroy/include/game/OptionRegistry.h):
- **Global Machine / Display Preferences (`OptionScope::GlobalConfig` $\to$ [`ClientConfig`](../src/viceroy/include/game/ClientConfig.h)):** Stored outside `.SAV` and outside the Colonization game directory in `viceroy.cfg` (macOS `~/Library/Application Support/Viceroy/viceroy.cfg`, Linux `$XDG_CONFIG_HOME/viceroy/viceroy.cfg` or `~/.config/viceroy/viceroy.cfg`, Windows `%APPDATA%/Viceroy/viceroy.cfg`, or `--config=<path>` / `VICEROY_CONFIG_PATH`). Persists `[display]` (`ui_scale`, `fullscreen`, `window_width`/`window_height`, `pixel_aspect`, `scaling_filter`, `vsync`, `windowed_subscreens`), `[controls]` (`edge_scroll`, `edge_scroll_speed`, `animation_speed`, `smooth_zoom`, `skip_intro`), `[audio]` (`master_volume`, `music_volume`, `sfx_volume`, `music_echo`, `use_custom_soundfont`, `soundfont`), `[paths]` (`assets_path`), and custom bool/string keys.
- **Per-Campaign / Per-Save Rules (`OptionScope::CampaignSave` $\to$ `GameState` & `.VSV` / `.SAV` `"VCRYEXT\0"`):** Persisted with the campaign inside `.VSV`/`.SAV`—including `enforce_classic_limits` (`@id=enforce_classic_limits`, toggling classic `300/100` vs expanded `16384/4096` caps in `@VICEROY_GAMEPLAY`), `allow_river_navigation` (`@id=allow_river_navigation`), `max_units`/`max_colonies` (`GameState` / save fields), and custom bool/int keys (`GameState::getCustomBoolOption` / `getCustomIntOption`).
- **Declarative `@VICEROYOPTIONS` Hub UI:** Built-in shipped overlays ([extensions/MENU.TXT.EXT](../extensions/MENU.TXT.EXT) and [extensions/GAME.TXT.EXT](../extensions/GAME.TXT.EXT), copied into `build/extensions/` by `copy_extensions`) insert `Viceroy Options` into both `MENU.TXT` `@GAME` (right after `Sound Options`) and `GAME.TXT` `@BEGINMENU` (`MainMenuScreen`, with campaign-only `Gameplay & Caps...` disabled when no `GameState` is active) and open `@VICEROYOPTIONS`, which chains to `@VICEROY_DISPLAY`, `@VICEROY_CONTROLS`, `@VICEROY_AUDIO`, `@VICEROY_GAMEPLAY`, and `@VICEROY_PATHS` mixing dropdown selectors, checkboxes, and text inputs synced live via `OptionRegistry` (`@id=`, dynamic `isEnabled`, `ScreenManager::applyDisplayConfig`, `SoundManager::syncFromClientConfig`).

### 3.2 Implemented `.SAV` Extension Storage & Native `.VSV` Container (`"VCRYEXT\0"` & `"VCRYVSV\0"`)
Viceroy supports both classic `.SAV` files and the native **`.VSV` (`"VCRYVSV\0"`)** save container in [`SaveGame.h`](../src/colonize/include/colonize/SaveGame.h), [`SaveGame.cpp`](../src/colonize/src/SaveGame.cpp), [`GameState.h`](../src/viceroy/include/game/GameState.h), [`SaveGameLoader.cpp`](../src/viceroy/src/game/SaveGameLoader.cpp), and [`SaveSlotEnumerator.cpp`](../src/viceroy/src/game/SaveSlotEnumerator.cpp):
- **Byte-Exact Vanilla Parity:** When `SaveExtensions::isDefault()` is true (no non-default campaign extensions active), `SaveGame::save()` writes **zero** trailer bytes, keeping standard `.SAV` files 100% byte-identical to MS-DOS `VICEROY.EXE`.
- **20-Byte Magic Header (`.SAV` `"VCRYEXT\0"` trailer or `.VSV` v1 envelope):**
  - `magic[8]` = `"VCRYEXT\0"` (`.SAV` trailer after `TradeRouteData[12]`) or `"VCRYVSV\0"` (`.VSV` file header)
  - `uint16_t version` (`1`), `uint16_t flags` (`0x0001` `kVsvFlagClassicSavIncompatible` for `.VSV`)
  - `uint32_t payloadSize`, `uint32_t payloadCrc32` (IEEE 802.3 CRC32)
- **TLV Payload Records:** `[uint8_t valueType (1=Bool, 2=Int32, 3=UInt32, 4=String)][uint16_t keyLen][key][uint16_t valueLen][value]` (little-endian), encoding `classic_sav_incompatible`, `enforce_classic_limits`, `max_units`, `max_colonies`, `allow_river_navigation`, and custom campaign keys.
- **`GameState` Compatibility Tracking & Strict `.VSV` Routing:**
  - `GameState` tracks `_classicSavIncompatible` (`isClassicSavIncompatible()` / `requiresNativeSaveFormat()`). It latches `true` automatically whenever a campaign exceeds classic limits (`> 300` units, `> 100` colonies, `> 100` tribes, map bounds outside `4..227 × 4..255`), uses non-default campaign extensions (`enforceClassicLimits == false`, `allowRiverNavigation`, custom keys), or loads from a non-compatible `.VSV` (`kVsvFlagClassicSavIncompatible`), and also checks for 16-bit entity coordinates (`> 227`/`255`) or `homeSettlementIdx` outside `-128..127` (while pure classic campaigns saved in `.VSV` remain `.SAV`-compatible on reload).
  - `.VSV` serializes the widened runtime structs directly via `uint32_t` counts and dimensions (`uint16_t` `x`/`y`/`gotoX`/`gotoY`/`capitalX`/`capitalY`/`lastSeaLaneX`/`lastSeaLaneY`, `int16_t homeSettlementIdx`, explicit `europeTransitEncoded`, `TRADE_ROUTE_DEST_EUROPE = 0xFFFF`, `MAX_VSV_UNITS = 16384`, `MAX_VSV_COLONIES = 4096`, `MAX_VSV_TRIBES = 1024`, `MAX_VSV_MAP_WIDTH/HEIGHT = 4096`), validates full-payload CRC32 on load and summary inspection, and blocks `saveGameToFile` from writing an incompatible `GameState` to a `.SAV` file. Meanwhile `SaveGame.cpp` converts between widened runtime structs and packed MS-DOS wire structs (`DosUnitData` 28B, `DosColonyData` 202B, `DosNationData` 316B, `DosTribeData` 18B, `DosIndianRelationsData` 78B, `DOS_TRADE_ROUTE_DEST_EUROPE = 999`) for byte-identical `.SAV` fidelity.
  - Both manual Save (`openSaveGameDialog`) and end-of-turn autosave (`AUTOSAVE_DECADE.VSV` / rotating `AUTOSAVE_01..NN.VSV` in the user saves directory) route automatically to `.VSV` when `requiresNativeSaveFormat()` is true.
  - In Save and Load dialogs (`SaveSlotEnumerator`, `createSaveGameDialog`, `createLoadGameDialog`, `LoadGameScreen`), `.VSV` saves are listed **underneath the `.SAV` slots** with `[VSV]` tags and automatic vertical dialog scrolling (`SDL_MOUSEWHEEL` / `PageUp` / `PageDown` / arrow keys). When saving an incompatible `GameState`, `.SAV` slots are disabled so only `.VSV` slots underneath can be chosen.

### 3.3 Unlimited Save Slots (Beyond Classic 10-Slot Limit) `[IMPLEMENTED - Story 14.3]`
Classic `VICEROY.EXE` restricts saving and loading to 10 fixed filenames (`COLONY00.SAV`–`COLONY09.SAV`) inside `<assetsPath>`. Story 14.3 lifts that cap without touching `<assetsPath>` with Viceroy-only save files:
- **Scrollable Save/Load Browser & Custom Names:** `SaveSlotEnumerator`, `SaveGameLoader`, `GameScreenDialogs`, and `LoadGameScreen` (backed by `extensions/GAME.TXT.EXT` `@VICEROY_SAVE_LABELS`, `@VICEROY_NEWSAVE`, `@VICEROY_OVERWRITESAVE`, and `@VICEROY_DELETESAVE`) prepend `New Viceroy Save...` under the 10 `COLONY00.SAV`–`COLONY09.SAV` rows, let any campaign (classic or extended) create or overwrite (with confirmation) named `*.VSV` saves (`sanitizeVsvSaveStem`, `buildDefaultVsvSaveStem`), support `[VSV]`/`[AUTO]` badges and newest-first manual `.VSV` ordering above rotating autosaves, and allow deleting `.VSV` files (`Delete`/`Backspace`) while protecting `.SAV` slots.
- **Separated User Saves Directory & Rotating Autosaves:** All `.VSV` files are saved strictly inside the platform user saves directory (`ClientConfig::defaultSavesDir()`, overridable via `VICEROY_SAVES_PATH`, `viceroy.cfg` `[paths] saves_path` in `@VICEROY_PATHS`, or `--saves=<dir>`), leaving `<assetsPath>` strictly for MS-DOS `COLONY00.SAV`–`COLONY09.SAV`. Non-compatible campaigns rotate `AUTOSAVE_01..NN.VSV` (`[saves] autosave_slots`, default `5`) plus `AUTOSAVE_DECADE.VSV` inside that user saves directory.

### 3.4 Native Extended Save Format & Large Maps (`> 227×255`) `[IN PROGRESS - Moved to Epic 15, Story 15.1]`
While runtime `MapData` already supports dynamic map sizing up to `MAX_MAP_WIDTH = 227` × `MAX_MAP_HEIGHT = 255` with MS-DOS `.SAV` compatibility, pushing past `227×255` inherently breaks classic DOS `.SAV` binary compatibility due to four structural constraints in [SaveGame.h](../src/colonize/include/colonize/SaveGame.h):
- **`uint8_t` Coordinates Everywhere:** `UnitData::x`/`y`, `UnitData::gotoX`/`gotoY`, `ColonyData::x`/`y`, `TribeData::x`/`y`, and `IndianRelationsData::capitalX`/`capitalY` are all 1-byte unsigned integers (`0..255`).
- **Overloaded `EuropeTransitState` X Sentinels:** `UnitData::x` values `228..247` represent in-Europe and High Seas transit states, reserving `x <= 227` (`MAX_MAP_WIDTH = 227`) for physical world tiles.
- **Fixed-Size Connectivity & Summary Arrays:** `TailData::seaCoarseConnectivity[15][18]` and `landCoarseConnectivity[15][18]` cover 4×4 coarse cells for classic-scale grids, while `StuffData` uses `uint8_t` counts and `UnitData::homeSettlementIdx` is `int8_t` (`<= 127` settlements).
- **Hardware Texture Limits:** `MapViewportWidget` and `MapViewer` currently render a single `mapW * 16 × mapH * 16` master texture, hitting `4096×4096` GPU texture caps once a map reaches `256` tiles on an axis.

Remaining large-map follow-ups (for maps `> 227×255`):
- **Dynamic Connectivity Tables & World-Gen Size Scaling:** Upgrade `TailData` fixed `15×18` coarse connectivity matrices to scale dynamically beyond `227×255`.
- **Chunked Map Texture Caching:** Refactor `MapViewportWidget` and `MapViewer` from one monolithic master texture to chunked/tiled GPU textures so multi-hundred-tile maps render cleanly without exceeding GPU texture dimensions.
- **`CustomizeSubScreen` Selectors (Story 15.2):** Expose interactive selectors for world dimensions, registered terrain generators (`MapGeneratorRegistry`), and AI personality profiles (`AIPersonalityRegistry`).

---

## 4. Open Design Questions (Remaining for Epic 15)

1. **`@INHERIT` Merge Granularity *(Resolved in Story 14.1)*:**
   - Implemented `@append`, `@insert=<idx>`, `@before=<target>`, `@after=<target>`, `@replace=<target>`, `@remove=<target>`, `@lines`, `@options`, and key/index patching across `TextParser` CSV tables (`NAMES.TXT`, `TRIBE.TXT`) and ordered colony lists (`COLONY.TXT`).
2. **Symbolic Action / Option Binding *(Resolved in Story 14.1)*:**
   - Implemented inline and preceding `@id=...`, `@action=...`, and `@dialog=...` tags in `TextParser` / `GameAction` / `GameMenu` / `Dialog` / `GameScreen`, plus `baseOrdinal` preservation so classic positional menu/option indices never shift.
3. **MS-DOS `VICEROY.EXE` Compatibility Testing (via DOSBox-X):**
   - Before using `ColonyReportOptions::unused` (`6` bits) or appending a trailer after `TradeRouteData[12]`, verify in live MS-DOS `VICEROY.EXE` via DOSBox-X whether `VICEROY.EXE` checks exact file length or cleanly ignores bytes appended past `TradeRouteData[12]`, and whether `ColonyReportOptions::unused` is safe.
4. **Overlay Layering & Scope *(Text Scope Resolved in Story 14.1)*:**
   - Layered text overlays (`base` $\to$ `extensions/` $\to$ `<assetsPath>/*.EXT` $\to$ `--ext=<dir>`) are implemented in `GameData::ExtensionLoadOptions`.
   - Open for future phases: whether to extend non-destructive overrides to binary graphics/audio containers (`.SS`, `.PIK`, `.FF`).
5. **Save Directory Layout & Native Large-Map Format Naming *(Resolved in Stories 14.3 & 15.1)*:**
   - Implemented `.VSV` native saves (`"VCRYVSV\0"`) separated cleanly inside the platform user saves directory (`ClientConfig::defaultSavesDir()`, `VICEROY_SAVES_PATH`, `--saves=<dir>`, `@VICEROY_PATHS`), keeping `<assetsPath>` dedicated to classic MS-DOS `COLONY00..09.SAV`.
