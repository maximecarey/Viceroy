# Post-1.0 Roadmap: Non-Destructive Asset & Savegame Extension Framework

**Target Milestone:** Post-1.0 Release  
**Status:** Design Specification (Initial Architecture & Open Questions)

This specification defines Viceroy's planned **non-destructive extension framework** for augmenting or overriding original Colonization text/script assets (`GAME.TXT`, `MENU.TXT`, `LABELS.TXT`, `NAMES.TXT`, `PEDIA.TXT`, `COLONY.TXT`) without modifying the original game files, alongside classic-compatible `.SAV` extensions, save slot management beyond 10 slots, and a versioned native save format for maps exceeding classic MS-DOS limits (`> 227×255`).

---

## 1. Purpose & Asset Sanctity Principles

1. **Zero Modification of Original Game Assets:** Original DOS files shipped under `assets/` (`GAME.TXT`, `MENU.TXT`, `LABELS.TXT`, `NAMES.TXT`, `PEDIA.TXT`, `COLONY.TXT`, `TRIBE.TXT`, palettes, sprite sheets) must remain untouched on disk so vanilla MS-DOS assets can be verified byte-for-byte or swapped cleanly between installations.
2. **Data-Driven Extension for Viceroy Features:** Post-1.0 features that expose new options, menus, labels, or mechanics (for example, new checkboxes in `@GAMEOPTIONS`, new `View` menu presets, or extended simulation toggles such as raised unit/colony caps) should integrate cleanly into `Colonize::GameData` ([GameData.cpp](../src/colonize/src/GameData.cpp)) and `Colonize::TextParser` ([TextParser.h](../src/colonize/include/colonize/TextParser.h)) rather than hardcoding text or fallback definitions in C++.
3. **Classic `.SAV` Compatibility vs. Explicit Native Format Break:** Standard campaigns up to `227×255` using `.SAV` extensions must keep extended state explicitly identifiable via a magic tag and never corrupt standard MS-DOS layouts when reading vanilla `.SAV` files. Features that exceed binary MS-DOS limits—specifically maps larger than `227×255` or widened `> 8`-bit entity coordinates/indices—will intentionally use an explicit, versioned Viceroy native save format rather than silently breaking DOS `.SAV` compatibility.

---

## 2. Companion Text Asset Overlays (`*.EXT`)

### 2.1 Discovery & Load Order
When `Colonize::GameData::load(...)` parses each mandatory base text asset, `TextParser` (or a merge layer in `GameData`) checks for a companion sidecar overlay file in the same assets directory (and/or an optional user extension directory):
- `GAME.TXT` $\to$ optional `GAME.TXT.EXT` (dialogs, `@GAMEOPTIONS`, `@COLONYOPTIONS`, prompts)
- `MENU.TXT` $\to$ optional `MENU.TXT.EXT` (top menu bar / dropdown additions)
- `LABELS.TXT` $\to$ optional `LABELS.TXT.EXT` (UI section labels & captions)
- `NAMES.TXT` $\to$ optional `NAMES.TXT.EXT` (units, buildings, cargo, professions, scenarios)
- `PEDIA.TXT` $\to$ optional `PEDIA.TXT.EXT` (Colonizopedia articles)
- `COLONY.TXT` $\to$ optional `COLONY.TXT.EXT` (colony flavor/text entries)
- `TRIBE.TXT` $\to$ optional `TRIBE.TXT.EXT` & `WOODCUT.TXT` $\to$ optional `WOODCUT.TXT.EXT` (tribal dispersal tables & woodcut titles)

Base files remain mandatory (fail-fast if absent); `.EXT` companion files are merged automatically when present.

### 2.2 Overlay Syntax (`@OVERRIDE` & `@INHERIT`)
`*.EXT` files reuse the exact same Colonization text syntax—`@ENTRY` headers, formatting tags (`^`, `^^`, `{}`, `~`, placeholders such as `%STRING0` / `%NUMBER0`), comments (`;`), and UI directives (`@width=...`, `@smallfont`, `@checkbox`, `@options`, `@default=...`)—extended with explicit entry-level merge directives:

- **`@OVERRIDE`:** Replaces the matching base `@ENTRY` in `TextFile` completely with the UI properties, lines, options, or table rows defined in the `.EXT` entry. Useful when redesigning a prompt, replacing help text, or re-laying out a menu section cleanly.
- **`@INHERIT`:** Retains the existing base `@ENTRY` (UI properties, body lines, options, or table rows) and merges the `.EXT` additions on top without duplicating unchanged base content. Useful for appending new options to existing checkbox dialogs (e.g., adding new post-1.0 toggles at the bottom of `@GAMEOPTIONS` or `@COLONYOPTIONS` in `GAME.TXT.EXT`, or appending commands to `@VIEW` in `MENU.TXT.EXT`).
- **New `@ENTRY` (no base match):** Any `@NAME` not present in the base file is registered as a new `TextEntry` via `TextFile::addEntry(...)`.

```text
; Example conceptual sketch in GAME.TXT.EXT
@GAMEOPTIONS
@INHERIT
Smooth mouse-wheel zooming
Fullscreen adviser/colony sub-screens
```

### 2.3 Handler & Index Stability Contract
- Classic positional options `0..N-1` inside inherited entries must retain their original bit/index semantics (`SaveGameHeader::gameOptions`, `colonyReportOptions`, etc.) so base game logic never shifts.
- Appended options (`>= N`) or explicitly identified items bind to Viceroy's extended configuration state without disturbing classic save bits.

---

## 3. Savegame Extension Persistence & Settings Split

### 3.1 Global Config vs. Per-Save State
Before writing any flag into `.SAV`, extended options must be partitioned clearly:
- **Global Machine / Display Preferences (outside `.SAV`):** Client presentation settings that should apply regardless of which save file is loaded—such as UI pixel multiplier (`uiScale`), `Fullscreen` vs. `Windowed` sub-screen presentation mode (see [display-scaling-and-zoom-roadmap.md](display-scaling-and-zoom-roadmap.md)), window geometry, or audio device volume—belong in a local user config file rather than inside savegames.
- **Per-Campaign / Per-Save Rules & State (inside `.SAV`):** Gameplay rules or world flags tied to a specific match—such as extended unit/colony caps (`MAX_UNITS` / `MAX_COLONIES` overrides), custom ruleset toggles enabled for that campaign, or extended simulation counters—must persist with the savegame.

### 3.2 Candidate `.SAV` Extension Storage Mechanisms
Based on the current binary layout in [SaveGame.h](../src/colonize/include/colonize/SaveGame.h) and sequential loader in [SaveGame.cpp](../src/colonize/src/SaveGame.cpp), two primary storage strategies (plus a hybrid) are under evaluation:

1. **Option A — In-Place Unused Header Bits:**
   - All 614 bytes of `TailData` are occupied by live MS-DOS DGROUP globals (there is no reserved padding), and `GameOptions` bits `0..6` carry active DOS revolution/state flags (`revolutionActive`..`dosRevFlag6`).
   - Only `ColonyReportOptions::unused` (`6` bits) remains unused in packed header structs, provided MS-DOS `VICEROY.EXE` does not repurpose those bits internally.
   - *Pros:* Preserves exact classic `.SAV` byte length (`sizeof(TradeRouteData) * 12` trailing block unchanged).
   - *Cons:* Severely bounded (`6` bits total in `ColonyReportOptions::unused`), cannot store variable-length data, and risks colliding with undocumented DOS usage unless verified against `VICEROY.EXE`.

2. **Option B — Magic-Tagged Appended Trailer Chunk:**
   - Appends a self-describing extension container immediately after the standard `TradeRouteData[12]` (`888` bytes) block at the end of `.SAV`:
     - **Magic Header:** Fixed signature (e.g., 8-byte `"VCRYEXT\0"`), format version (`uint16_t`), payload byte size (`uint32_t`), CRC/checksum, and extensible TLV/keyed records for extended options, custom caps, or future subsystem blocks.
   - *Reading Behavior:* `SaveGame::load(...)` reads classic sections as usual; if EOF follows `TradeRouteData[12]` or no valid magic header is present, Viceroy loads with default vanilla extension state. When the magic signature and checksum validate, Viceroy decodes the extended state.
   - *Pros:* Unbounded extensibility, zero risk of clobbering undiscovered DOS struct fields or checksums inside `Header`..`TailData`, and easy backward/forward versioning.
   - *Cons:* Extends file size beyond vanilla `.SAV` when extended options are present.

3. **Option C — Hybrid Strategy:**
   - Always keep vanilla `.SAV` byte-identical when no campaign extensions are active; write the magic-tagged trailer chunk (and/or a lightweight detection flag if verified safe) only when extended campaign data needs persistence.

### 3.3 Unlimited Save Slots (Beyond Classic 10-Slot Limit)
Classic `VICEROY.EXE` restricts saving and loading to 10 fixed filenames (`COLONY00.SAV`–`COLONY09.SAV`). Post-1.0 save management will remove that cap while staying compatible with classic files:
- **Paginated / Scrollable Save Browser:** Extend the Load and Save UI (`SaveSlotEnumerator` / `GameScreenDialogs`, via `*.EXT` layout/dialog definitions) beyond 10 fixed slots to support scrolling/pagination, user-defined save labels or expanded numbering, deletion/confirmation prompts, and rotating autosave slots.
- **Classic Slot Coexistence:** Continue scanning and loading `COLONY00.SAV`–`COLONY09.SAV` alongside additional Viceroy save files stored cleanly in a dedicated save directory (or expanded naming pattern) without crowding original asset folders.

### 3.4 Native Extended Save Format & Large Maps (`> 227×255`)
While runtime `MapData` already supports dynamic map sizing up to `MAX_MAP_WIDTH = 227` × `MAX_MAP_HEIGHT = 255` with MS-DOS `.SAV` compatibility, pushing past `227×255` inherently breaks classic DOS `.SAV` binary compatibility due to four structural constraints in [SaveGame.h](../src/colonize/include/colonize/SaveGame.h):
- **`uint8_t` Coordinates Everywhere:** `UnitData::x`/`y`, `UnitData::gotoX`/`gotoY`, `ColonyData::x`/`y`, `TribeData::x`/`y`, and `IndianRelationsData::capitalX`/`capitalY` are all 1-byte unsigned integers (`0..255`).
- **Overloaded `EuropeTransitState` X Sentinels:** `UnitData::x` values `228..247` represent in-Europe and High Seas transit states, reserving `x <= 227` (`MAX_MAP_WIDTH = 227`) for physical world tiles.
- **Fixed-Size Connectivity & Summary Arrays:** `TailData::seaCoarseConnectivity[15][18]` and `landCoarseConnectivity[15][18]` cover 4×4 coarse cells for classic-scale grids, while `StuffData` uses `uint8_t` counts and `UnitData::homeSettlementIdx` is `int8_t` (`<= 127` settlements).
- **Hardware Texture Limits:** `MapViewportWidget` and `MapViewer` currently render a single `mapW * 16 × mapH * 16` master texture, hitting `4096×4096` GPU texture caps once a map reaches `256` tiles on an axis.

Planned solution:
- **Versioned Native Format (e.g., `.VSV`):** Introduce an explicit magic-tagged, self-describing Viceroy save container with `uint16_t` map dimensions and entity coordinates, a dedicated `EuropeTransitState` field (eliminating `x >= 228` sentinels), dynamically sized coarse connectivity/continent tables, and widened `uint16_t` / `int16_t` / `uint32_t` counts and indices for `> 127` settlements/units.
- **Dual-Format Coexistence:** Keep byte-exact classic `.SAV` import/export intact for vanilla `<= 227×255` campaigns; automatically select the native format whenever a campaign uses larger maps or extended entity caps.
- **Chunked Map Texture Caching:** Refactor `MapViewportWidget` and `MapViewer` from one monolithic master texture to chunked/tiled GPU textures so multi-hundred-tile maps render cleanly without exceeding GPU texture dimensions.

---

## 4. Open Design Questions (To Finalize Before Implementation)

1. **`@INHERIT` Merge Granularity:**
   - Should `@INHERIT` support only appending lines/options/rows, or also explicit positional directives (e.g., `@SET LINE <n>`, `@REPLACE OPTION <idx>`, `@INSERT`) and `NAMES.TXT` CSV table row patching by key/index?
2. **Symbolic Action / Option Binding:**
   - Adding lines blindly to `@GAMEOPTIONS` or `@VIEW` relies on fragile numeric offsets (`optIdx == 10`). Should `.EXT` options carry an explicit symbolic identifier (e.g., `@id=smooth_zoom` or `@action=...`) parsed by `TextParser` so C++ handlers bind by name rather than brittle array index?
3. **MS-DOS `VICEROY.EXE` Compatibility Testing (via DOSBox-X):**
   - Before using `ColonyReportOptions::unused` (`6` bits) or appending a trailer after `TradeRouteData[12]`, verify in live MS-DOS `VICEROY.EXE` via DOSBox-X whether `VICEROY.EXE` checks exact file length or cleanly ignores bytes appended past `TradeRouteData[12]`, and whether `ColonyReportOptions::unused` is safe.
4. **Overlay Layering & Scope:**
   - Should Viceroy support a single flat `*.EXT` per file (built-in engine extensions), or an ordered overlay stack (built-in `*.EXT` + scenario/user override directory)?
   - Should future phases extend non-destructive overrides to binary graphics/audio containers (`.SS`, `.PIK`, `.FF`) or stay scoped to structured text/table definitions first?
5. **Save Directory Layout & Native Large-Map Format Naming:**
   - For `> 10` saves, what directory layout and filename convention best keeps user campaigns cleanly separated from read-only `assets/COLONY00..09.SAV` fixtures while keeping classic slot numbering intuitive?
   - Should large-map (`> 227×255`) saves use a distinct file extension (such as `.VSV`) to signal the intentional DOS `.SAV` compatibility break explicitly, or reuse `.SAV` with an alternative magic header that `SaveSlotEnumerator` filters cleanly from MS-DOS builds?
