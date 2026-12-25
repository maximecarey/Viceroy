# Game State Documentation

## Overview

The runtime `GameState` class represents the complete state of a running Colonization game. It mirrors the save file structure from `SaveGame.h` but is designed for runtime manipulation during gameplay.

> [!IMPORTANT]
> **Separation of Mutable State and Static Game Assets (Zero Hardcoding)**
> `GameState` stores **only mutable session state** (player possessions, colony structures present, unit locations, current cargo counts, diplomacy standings, fog of war).
> - All static game rules, unit combat statistics, movement points, terrain yields, building construction costs, tool requirements, market price drift tables, and text strings **must never be duplicated or hardcoded** in `GameState`.
> - Gameplay services query static parameters dynamically through `Colonize::GameData` and `Colonize::TextParser`.
> - See [Gameplay Mechanics, Epics & Stories](gameplay-mechanics-epics-stories.md) for full architecture detailing the relationship between `GameState`, `GameData`, and Domain Simulation Services.
> - Palette/color ownership is handled by `ScreenManager` (`getColor(PaletteIndex)`) using indices from `PaletteConstants.h` and `VICEROY.PAL`.

The save file format and the runtime state are intentionally aligned so that:
- Loading a save file populates `GameState` directly
- Saving writes `GameState` back to the binary format
- Domain services mutate `GameState` while evaluating rules from `GameData`

## API Coverage Status

`GameState` now exposes both:

- Structural parity access for all mirrored save blocks (`Header`, `Players`, `Other`, `Nations`, `Units`, `Colonies`, `Tribes`, `IndianRelations`, `Stuff`, `Map`, `Tail`, `TradeRoutes`).
- Convenience helpers for frequently used gameplay fields (tax, boycott flags per cargo, recruit slots, liberty bells, expeditionary force, founding father ownership, nation relations, European market volume drift counters, and viewport/active-unit map position).

This means consumers can choose between:

- direct struct-level access (`getHeader()`, `getNation()`, `getStuff()`, etc.)
- typed helper methods for common operations (`isCargoBoycotted`, `setCargoBoycotted`, `getRecruit`, `setNationRelation`, etc.)

Additional helper groups now include:

- Player control helpers (`getPlayerControl`, `setPlayerControl`)
- Nation recruitment/progression helpers (`getRecruitCount`, `getVillagesBurned`, founding-father owner access via index or typed `FoundingFatherId` enum, `hasFoundingFather(nation, father)`)
- Trade-array helpers for all cargo-indexed metrics (`getEuroPrice`, `getTradeCounterNr`, `getTradeGold`, `getTradeTons`, `getTradeTons2` and setters)
- Game option toggles (`setAutosaveEnabled`, `setTutorialHintsEnabled`, move-visibility toggles)
- Woodcut/event flag helpers (`isWoodcutEventShown`, `setWoodcutEventShown`)

---

## Constants

```cpp
// Classic MS-DOS default map dimensions (runtime MapData dimensions are dynamic via
// SaveGameHeader::mapSizeX x SaveGameHeader::mapSizeY, e.g., 58x72 classic or larger)
constexpr int MIN_MAP_WIDTH = 4;        // Minimum dynamic map width
constexpr int MIN_MAP_HEIGHT = 4;       // Minimum dynamic map height
constexpr int MAX_MAP_WIDTH = 227;      // Below Europe/High Seas sentinel X coords (228..247)
constexpr int MAX_MAP_HEIGHT = 255;     // Maximum dynamic map height (uint8_t Y coord)
constexpr int MAP_WIDTH = 58;           // Classic full map width including border
constexpr int MAP_HEIGHT = 72;          // Classic full map height including border
constexpr int MAP_VISIBLE_WIDTH = 56;   // Classic playable area width
constexpr int MAP_VISIBLE_HEIGHT = 70;  // Classic playable area height
constexpr int MAP_SIZE = 58 * 72;       // Classic 4176 tiles

// Entity limits
constexpr int MAX_UNITS = 300;
constexpr int MAX_COLONIES = 100;
constexpr int MAX_EXTENDED_SAV_UNITS = 4096;
constexpr int MAX_EXTENDED_SAV_COLONIES = 127; // Fits int8_t homeSettlementIdx in .SAV
constexpr int MAX_VSV_UNITS = 16384;          // Fits int16_t TransportChain indices in .VSV
constexpr int MAX_VSV_COLONIES = 4096;        // Native .VSV colony cap (TRADE_ROUTE_DEST_EUROPE is 0xFFFF)
constexpr int MAX_TRIBES = 100;               // Classic MS-DOS Indian villages cap
constexpr int MAX_VSV_TRIBES = 1024;          // Native .VSV Indian villages cap
constexpr int MAX_VSV_MAP_WIDTH = 4096;
constexpr int MAX_VSV_MAP_HEIGHT = 4096;
constexpr int MAX_TRADE_ROUTES = 12;

// Player counts
constexpr int NUM_NATIONS = 4;          // European powers
constexpr int NUM_INDIAN_NATIONS = 8;   // Native tribes
constexpr int NUM_FOUNDING_FATHERS = 25;
constexpr int NUM_CARGO_TYPES = 16;
```

> [!NOTE]
> `MAX_MAP_WIDTH = 227` and `MAX_MAP_HEIGHT = 255` are structural MS-DOS `.SAV` binary format limits (`uint8_t` coordinates across `UnitData`/`ColonyData`/`TribeData`, plus `UnitData::x` values `228..247` overloaded for `EuropeTransitState`). Unlocking larger maps (alongside `> 10` save slots) is tracked for Post-1.0 via a dedicated native Viceroy save format in [asset-and-save-extension-roadmap.md](asset-and-save-extension-roadmap.md) and [gameplay-mechanics-epics-stories.md](gameplay-mechanics-epics-stories.md) (Stories 14.3 & 15.1).

---

## State Categories

### 1. Game Header / Global State

Core game progression and settings.

| Field | Type | Description |
|-------|------|-------------|
| `year` | uint16_t | Current game year (starts at 1492) |
| `autumn` | uint16_t | Season: `0` = Spring, non-zero = Autumn |
| `turn` | uint16_t | Turn counter |
| `difficulty` | Difficulty (`uint8_t`) | Game difficulty (0-4) |
| `activeUnit` | uint16_t | Index of currently selected unit |
| `foundingFather[25]` | int8_t[] | Nation owning each father (-1 = unclaimed) |
| `nationRelation[4]` | int16_t[] | Per-nation diplomatic relation reference (`-1` = unmet / no audience, `0` = combat war trigger, `> 0` = `turn + 16` peace treaty expiry ref) |
| `eofMarker` | uint8_t | DOS text EOF sentinel (`kSaveEofMarker = 0x1A`) |
| `saveVersion` | uint16_t | Authentic save format version (`kSaveVersionDos = 73`) |
| `isRandomMap` | int16_t | `0` = America map, non-zero = generated random New World |
| `viewMode` | int16_t | Active UI viewport/panel mode (`0` = Move Pieces, `1` = View Map) |
| `currentNation`, `viewingNation`, `humanNation` | int16_t | Active turn nation, displayed nation, and human player index |
| `cheatMapRevealed`, `cheatViewingNation` | int16_t | Cheat reveal toggle and inspected nation (`-1` if none) |
| `kingWifeOrIndepCentury`, `kingWarOrIndepYearMod100` | uint8_t | Royal event / Independence year tracking |
| `gameActive`, `endOfTurnPending`, `humanTurnFlag` | uint16_t | Main loop turn/session flags |
| `rebelSentimentPercent` | int16_t | Global human colonial Rebel Sentiment percentage |
| `kingRefNation`, `interventionAllyNation`, `secondaryForeignNation` | int16_t | Active King REF / Foreign Intervention / secondary foreign nation indices (`-1` if inactive) |
| `rebelTierNotified` | int16_t | Highest Rebel Sentiment milestone notification tier emitted |
| `expeditionaryForce[4]` | uint16_t[] | King's expeditionary force: `[0]=Regulars`, `[1]=Cavalry`, `[2]=Man-O-War`, `[3]=Artillery` |
| `interventionForce[4]` | uint16_t[] | Foreign Intervention force counts (`interventionForce`) |
| `europeMarketVolume[16]` | int16_t[] | Persistent European net commodity market volume accumulators per cargo (`0..15`, Sugar..Muskets trigger price drift) |
| `events` | EventFlags | Woodcut events that have been shown |
| `revolutionFlags` | uint8_t | Legacy Revolution status fallback bitmask (complemented by MS-DOS `GameOptions` low bits `0..6` `DS:0x533a`; Bit 6 `0x40` tracks `isRetirementScored()` so continuing past 1800/1850 via `@SCORED` does not re-trigger time-limit retirement) |
| `headerReserved` | uint8_t | Reserved header padding byte |

#### Difficulty Enum

| Value | Name | Description |
|-------|------|-------------|
| 0 | Discoverer | Easiest |
| 1 | Explorer | |
| 2 | Conquistador | Medium |
| 3 | Governor | |
| 4 | Viceroy | Hardest |

#### GameOptions Bitfield

| Flag | Bit | Description |
|------|:---:|-------------|
| `revolutionActive` | 0 | Revolution declared (`DS:0x533a` `0x01`) |
| `foreignIntervention` | 1 | Foreign intervention occurred (`DS:0x533a` `0x02`) |
| `interventionConsidered` | 2 | Foreign intervention warning emitted (`DS:0x533a` `0x04`) |
| `dosRevFlag3` | 3 | MS-DOS revolution state flag (`DS:0x533a` `0x08`) |
| `revolutionVictory` | 4 | War of Independence won (`DS:0x533a` `0x10`) |
| `revolutionDefeat` | 5 | War of Independence lost (`DS:0x533a` `0x20`) |
| `dosRevFlag6` | 6 | MS-DOS revolution state flag (`DS:0x533a` `0x40`) |
| `tutorialHints` | 7 | Show tutorial hints |
| `waterColorCycling` | 8 | Animate water tiles (inverted MS-DOS polarity in `VICEROY.EXE:0x22f1b`, `0x22fb6`, `0x75a00`: `0 = enabled`, `1 = disabled`) |
| `combatAnalysis` | 9 | Show combat odds |
| `autosave` | 10 | Auto-save each turn |
| `endOfTurn` | 11 | End-of-turn pause prompt (`0 = auto-end after last movable unit` [default], `1 = pause and flash "End of Turn" in right sidebar`; `VICEROY.EXE:0x21d41`, `0x22eef`) |
| `fastPieceSlide` | 12 | Fast unit movement animation |
| `cheat` | 13 | Cheat mode enabled |
| `showForeignMoves` | 14 | Show other European moves |
| `showIndianMoves` | 15 | Show Indian moves |

#### ColonyReportOptions Bitfield (8 `report*` flags default to `1` on new game/construction)

| Flag | Description |
|------|-------------|
| `labelsOnCargoAndTerrain` | Show cargo abbreviations & terrain yield numbers in `ColonyScreen` |
| `labelsOnBuildings` | Show building labels in `ColonyLotWidget` |
| `reportNewCargosAvailable` | Report new cargo ready (`@CARGOREADY0..2`) |
| `reportInefficientGovernment` | Report Tory inefficiency (`@INEFFICIENT` / `@EFFICIENT`) |
| `reportToolsNeededForProduction` | Report tool shortages (`@NEEDTOOLS` / `@NEEDTOOLS0`) |
| `reportRawMaterialsShortages` | Report indoor artisan raw material shortages (`@LUMBER`..`@TOOLS`) |
| `reportFoodShortages` | Report food shortages / starvation (`@FOODLOW`, `@STARVE1`, `@VANISH`) |
| `reportWhenColonistsTrained` | Report school graduation (`@TRAINPROFESSION`, `@TRAININDENTURED`) |
| `reportSonsOfLibertyMembership` | Report Sons of Liberty changes (`@SONSUP`, `@SONSDOWN`) |
| `reportRebelMajorities` | Report rebel/Tory majority flips (`@REBELMAJORITY`, `@REBELUNANIMOUS`, `@TORYMAJORITY`, `@TORYMINORITY`) |

> - **Runtime Engine Extensions & Bitfield Helpers (`GameState`):**
> - **Optional Classic Limits & `.SAV` Extensions (`"VCRYEXT\0"`):** `GameState::_enforceClassicLimits` (default `true`), `_maxUnits` (`300`), `_maxColonies` (`100`), `_allowRiverNavigation` (`false`), and extensible `_customBoolOptions`/`_customIntOptions` persist inside `.SAV` files via a CRC32-verified `"VCRYEXT\0"` trailer block appended after `TradeRouteData[12]` when non-default (vanilla `.SAV` files keep zero extra bytes and load with defaults; extended `.SAV` saves support up to `4096` units and `127` colonies). Exposed interactively via `GAME -> Viceroy Options` (`@VICEROYOPTIONS` + `OptionRegistry`).
> - **Session UI Toggles:** `GameState::_colonyNumberMode` (`isColonyNumberModeEnabled()` / `setColonyNumberModeEnabled()`) keeps `ColonyScreen` Number Mode active across colonies for the current session without modifying `.SAV` bitfields.
> - **Tutorial Hints:** `GameState::isTutorialShown(int id)` / `setTutorialShown(int id)` map `@TUTORIAL1..19` across `tut2.nr1..nr4`, `tut3.nr5..nr12`, `tut1.nr13..nr17`, `tut1.unk7` (18), and `tut1.nr19`.
> - **REF Colony Occupation:** `UnitActionSystem::isRefOccupiedColony` identifies colonies controlled by `SaveGameHeader::kingRefNation` (`col.nation == kingRefNation`) during the War of Independence (`@LOSING1..3`). `ColonyData::statusFlags & 0x40` (`kColonyFlagCoastalPort`) marks coastal settlements founded on ocean access.

#### EventFlags (Woodcut Events Shown)

| Flag | Event |
|------|-------|
| `discoveryOfTheNewWorld` | First landfall |
| `buildingAColony` | First colony founded |
| `meetingTheNatives` | First native contact |
| `theAztecEmpire` | Met Aztecs |
| `theIncaNation` | Met Incas |
| `discoveryOfThePacificOcean` | Reached Pacific |
| `enteringIndianVillage` | Entered village |
| `theFountainOfYouth` | Found fountain |
| `cargoFromTheNewWorld` | First cargo to Europe |
| `meetingFellowEuropeans` | Met other Europeans |
| `colonyBurning` | Colony attacked |
| `colonyDestroyed` | Colony destroyed |
| `indianRaid` | Indian raid occurred |

#### Revolution Status Flags (`gameOptions` & `revolutionFlags`)

In `GameState`, the accessors read **either** `SaveGameHeader::gameOptions` flags OR `SaveGameHeader::revolutionFlags` masks (preserving compatibility with MS-DOS `.SAV` flags while keeping getters/setters consistent). Mutators set the corresponding `gameOptions.*` field and clear the `revolutionFlags` mask when passed `false` (except `setIndependenceSigned`, which directly sets/clears `revolutionFlags & 0x02`):

| Mask | Flag / Accessor | Description |
|:---:|---|---|
| `0x01` | `isRevolution()` / `setRevolution()` | Writes `gameOptions.revolutionActive`; reads `revolutionActive != 0 \|\| (revolutionFlags & 0x01) != 0`. Closes European docks; begins War of Independence. |
| `0x02` | `isIndependenceSigned()` / `setIndependenceSigned()` | Directly sets/clears `revolutionFlags & 0x02` (`kRevFlagSigned`) when the Declaration signature ceremony completes. |
| `0x04` | `isInterventionConsidered()` / `setInterventionConsidered()` | Writes `gameOptions.interventionConsidered`; reads `interventionConsidered != 0 \|\| (revolutionFlags & 0x04) != 0` at 75% bell threshold (`@CONSIDER`). |
| `0x08` | `isForeignInterventionOccurred()` / `setForeignInterventionOccurred()` | Writes `gameOptions.foreignIntervention`; reads `foreignIntervention != 0 \|\| (revolutionFlags & 0x08) != 0`. Triggers French Foreign Intervention. |
| `0x10` | `isRevolutionVictory()` / `setRevolutionVictory()` | Writes `gameOptions.revolutionVictory`; reads `revolutionVictory != 0 \|\| (revolutionFlags & 0x10) != 0` (`@WINNING`). |
| `0x20` | `isRevolutionDefeat()` / `setRevolutionDefeat()` | Writes `gameOptions.revolutionDefeat`; reads `revolutionDefeat != 0 \|\| (revolutionFlags & 0x20) != 0` (`@LOSING1`..`@LOSING3`). |

---

### 2. Players (4 European Powers)

One `PlayerData` per nation, tracks identity and control.

| Field | Type | Size | Description |
|-------|------|------|-------------|
| `name` | char[] | 24 | Leader/player name |
| `country` | char[] | 24 | Country name (e.g., "England") |
| `discoveryFlags` | uint8_t | 1 | Persistent exploration flags (`kPlayerFlagLostCity = 0x40`, `kPlayerFlagLandfall = 0x80`) |
| `control` | PlayerControl | 1 | Human (0), AI (1), or Withdrawn (2) |
| `foundedColonies` | uint8_t | 1 | Counter for colony naming |
| `diplomacy` | uint8_t | 1 | Diplomacy stance |

#### OtherData (`nationViewport[4]`, 24 bytes)

Stores per-European-nation camera state (`NationViewport nationViewport[4]`): `viewportX`, `viewportY`, and `zoomLevel` (active nation viewport/zoom synced with `StuffData` and `GameState::setViewport`/`setZoomLevel`).

#### PlayerControl Enum

| Value | Name | Description |
|-------|------|-------------|
| 0 | Human | Human-controlled |
| 1 | AI | Computer-controlled |
| 2 | Withdrawn | Eliminated from game |

---

### 3. Nations (4 European Powers)

One `NationData` per nation, tracks economy and progress.

| Field | Type | Description |
|-------|------|-------------|
| `taxRate` | uint8_t | Current tax rate (0-100) |
| `recruit[3]` | uint8_t[] | 3 colonist types available in Europe |
| `recruitCount` | uint8_t | Recruitment penalty counter |
| `libertyBellsTotal` | uint16_t | Total accumulated liberty bells |
| `libertyBellsLastTurn` | uint16_t | Bells produced last turn |
| `nextFoundingFather` | int16_t | Father being recruited (-1 = none) |
| `foundingFatherCount` | uint16_t | Number of founding fathers obtained |
| `foundingFatherBitmap[5]` | uint8_t[5] | Per-nation claimed Founding Father bitmask (synced with `SaveGameHeader::foundingFather[25]`) |
| `taxIncreaseCount` | uint8_t | Number of royal tax increases issued |
| `rebelPercent` | uint8_t | Cached per-nation Rebel Sentiment percentage |
| `villagesBurned` | uint8_t | Indian villages destroyed |
| `artilleryCount` | uint16_t | Artillery penalty counter |
| `boycottBitmap` | uint16_t | 16-bit flags for boycotted goods |
| `gold` | uint32_t | Treasury amount |
| `crosses` | uint16_t | Accumulated crosses |
| `crossesNeeded` | int16_t | Next immigration threshold (`initialized to 10`) |
| `kingRefTaxPool`, `netTradeRevenue` | int32_t | Crown tax revenue & net European trade revenue accumulators |
| `lastSeaLaneX`, `lastSeaLaneY` | uint8_t | Last High Seas departure coordinates (`NationData` offsets 50–51, `VICEROY.EXE [bx-0x7820]`), inherited by newly purchased ships in Europe |
| `treatyCooldown[4]` | uint8_t[] | Per-nation peace treaty lock duration (synced with `AIBlackboard` `peaceLockTurns`) |
| `fatherOfferState`, `fatherOfferOffset` | uint8_t / uint8_t | Congress selection UI/offer progression state |
| `lastColonyActionTurn` | int16_t | Last turn this nation performed AI colony logic |
| `aiFreeBuyCredits`, `aiEuropeMusketsReserve`, `aiEuropeHorsesReserve` | uint8_t / uint8_t / uint16_t | AI European reserve/procurement budgets |
| `euroRelation[4]` | uint8_t[] | Bilateral European diplomatic status bitmask vs. powers `0..3`: `0x01` = broken/expired treaty (`kEuroRelBrokenTreaty`), `0x02` = hostile/grudge (`kEuroRelHostile`), `0x08` = war intent (`kEuroRelWarIntent`), `0x10` = King's European war (`kEuroRelKingsWar`), `0x20` = first contact met (`kEuroRelMet`), `0x40` = active peace treaty (`kEuroRelPeaceTreaty`), `0x80` = Privateer piracy suspicion (`kEuroRelPiracy`, NOT war) |
| `indianRelation[8]` | uint8_t[] | Relation with each Indian nation |
| `trade` | TradeData | Economic/trade statistics |

#### TradeData

| Field | Type | Description |
|-------|------|-------------|
| `euroPrice[16]` | uint8_t[] | Current European price per cargo type |
| `nr[16]` | int16_t[] | Trade counters |
| `gold[16]` | int32_t[] | Gold earned per cargo type |
| `tons[16]` | int32_t[] | Tons traded per cargo type |
| `tons2[16]` | int32_t[] | Secondary tonnage tracking |

#### Boycott Bitmap

Each bit corresponds to a cargo type (0-15). When set, that good is boycotted by the King.

---

### 4. Units (up to 300)

Each unit represents a colonist, ship, wagon, or military unit.

| Field | Type | Description |
|-------|------|-------------|
| `x`, `y` | uint8_t | Position on map |
| `type` | UnitType | Unit type (0-22) |
| `owner` | uint8_t (4 bits) | Owner nation (0-3 European, 4-11 Indian) |
| `royalFlags` | uint8_t (4 bits) | In MS-DOS `.SAV` files, high nibble encodes `seenByNationMask` (`1 << nation` for spotting European nations); synthetically set to `0xF` on REF Artillery / Men-O'-War during Independence. Viceroy distinguishes REF/Tory units via `UnitActionSystem::isREFUnit(state, unit)` (`ToryRegular`/`ToryCavalry`, or `state.isRevolution() && (Artillery || ManOWar) && royalFlags != 0`) rather than testing raw `royalFlags != 0` |
| `statusFlags` | uint8_t | Unit flags (`0x01` GoTo Europe `isGoToEurope()`/`setGoToEurope()` auto-cleared by `setGotoTarget(0, 0)`, `0x80` Damaged, bits `4..6` transatlantic transit turns countdown) |
| `moves` | uint8_t | Accumulated movement sub-points spent this turn ($0$ = fresh turn / unmoved; $S_{\text{max}} = \text{baseMovement} \times 3$; moves remaining = $\max(0, S_{\text{max}} - \text{moves})$) |
| `order` | UnitOrder | Current order |
| `gotoX`, `gotoY` | uint8_t | GoTo target coordinates / High Seas departure coordinates |
| `holdsOccupied` | uint8_t | Active compacted commodity bays used (`0..holdsOccupied-1`; passengers do NOT increment `holdsOccupied`, counted separately via `transportChain`) |
| `cargoItem[0-5]` | uint8_t (4 bits each) | Cargo type in each bay |
| `cargoHold[6]` | uint8_t[] | Quantity in active bays `0..holdsOccupied-1`, plus overloaded MS-DOS metadata: `cargoHold[5]` = Pioneer tools (`0..100`, `20` per job), `[2..3]` = native brave LE turn stamp, `[4]` = Wagon Train state flag |
| `turnsWorked` | uint8_t | Turns spent on current task |
| `profession` | uint8_t / Profession | Innate profession (or `gold / 100` for Treasure units, max `255` = `25,500` gold) |
| `homeSettlementIdx` | int8_t | Origin colony (European) or village (Native) index (`-1` if none/cleared) |
| `aiRole` | char | Persistent ASCII AI mission tag (`'X'` = unassigned, `'A'`, `'G'`, `'E'`, etc.) |
| `lastMoveDir` | uint8_t | Last movement direction (`0..7`, `8` = none) |
| `transportChain` | TransportChain | Linked list (`prevUnitIdx`, `nextUnitIdx`, carrier flags) for units aboard transports |

#### Unit Orders (`NAMES.TXT @ORDERS` & `UnitActionSystem`)

| Order ID | Constant | Name | Hotkey | Description & State Transition |
| :---: | :--- | :--- | :---: | :--- |
| `0` | `kOrderNone` | **No Orders** | `-` | Unit is active and ready to receive commands |
| `1` | `kOrderSentry` | **Sentry** | `S` | Unit rests (or rides in a carrier transport), skipped in active unit cycling until awakened |
| `2` | `kOrderTradeRoute` | **Trade Route** | `T` | Wagon train or merchant ship follows an automated trade route |
| `3` | `kOrderGoTo` | **GoTo** | `G` | Unit follows an A* path toward target coordinates `(getGotoX(), getGotoY())` in `gotoX` / `gotoY` |
| `4` | `kOrderLiveInVillage` | **Live in Village** | `L` | Colonist living among natives to learn a specialty skill |
| `5` | `kOrderFortify` | **Fortifying** | `F` | Unit begins preparing defenses (takes 1 full turn before becoming `Fortified`; order badge text is black; $+0\%$ bonus) |
| `6` | `kOrderFortified` | **Fortified** | `F` | Unit defense rating increased by $+50\%$ (`+0.5f`); order badge text color changes from black to nation's dark tone; skipped in turn cycling |
| `7` | `kOrderBuildColony` | **Build Colony** | `B` | Colonist or Pioneer founds a new colony settlement |
| `8` | `kOrderClearPlow` | **Plow / Clear Forest** | `P` | Pioneer works on plowing field ($5$ turns) or clearing forest ($8$ turns, yields 20 lumber; Hardy Pioneer $2\times$ speed) |
| `9` | `kOrderBuildRoad` | **Build Road** | `R` | Pioneer works on road improvement ($3$ turns required, $20$ tools consumed; Hardy Pioneer $2\times$ speed) |

#### Transport Chains & Hold Management
Transports maintain an intrusive doubly-linked list of passengers and cargo (`transportChain`):
- `prevUnitIdx`: Index of the preceding unit in the chain (carrier or previous passenger/cargo), or `-1` (`0xFFFF`) if free/unboarded.
- `nextUnitIdx`: Index of the next unit in the chain (carrier or next passenger/cargo), or `-1` at list termination.
- **Bidirectional Traversal**: In original DOS save files and runtime state, the chain can originate from either `nextUnitIdx` or `prevUnitIdx` on the carrier. `MovementSystem::getContainedUnits` traverses the intrusive list bidirectionally (BFS) without crossing into other naval units/carriers.
- **Direct Carrier Resolution**: `MovementSystem::getCarrierUnitIndex` directly traverses the unit's `transportChain` to locate the parent naval transport, supporting multi-passenger chains regardless of transient coordinate updates, falling back to same-tile matching for unlinked sentry units.
- **Map Viewport Rendering & Active Passenger Flashing**: Units contained within a carrier (`getCarrierUnitIndex >= 0`) are suppressed from standalone map piece rendering in `MapViewportWidget::renderUnits` unless the carried unit is currently the active unit (`activeUnitIndex`). When any unit is active on a tile (including a passenger aboard a boat), no other units are drawn on that tile; only the active unit flashes on and off against the terrain (the boat is not drawn while the passenger is active). Carried units without active status are excluded from direct map click cycling. In viewport rendering, colony labels (population counts and colony names via `renderColonyLabels`) are rendered first on top of the terrain/settlement background, and all map units (`renderUnits` — including both inactive units stationed on adjacent/overlapping tiles and active flashing units) are rendered above colony labels, ensuring that unit sprites and badges cleanly overlay colony text. During the hidden phase of the active unit's blink cycle, the active unit sprite is skipped so the underlying colony icon and labels show through.
- **Multi-Ship Co-Location**: When multiple ships share the same map or port tile, each ship strictly retains only the passenger units linked to its distinct transport chain. Units belonging to Ship A will not move with Ship B, and vice-versa.
- **Sentry Units on Transports**: Boarded land units typically have `order = kOrderSentry` (`1`) and share the carrier ship's coordinates `(x, y)`. When a ship moves via `MovementSystem::executeMove` or multi-step GoTo drag-orders, all contained units are translated synchronously to the destination tile `(toX, toY)` without consuming their movement points.
- **Awake Passenger Turn Cycling**: When a passenger unit aboard a ship has its orders cleared (`order = kOrderNone`), it becomes movable (`isUnitMovable == true`) and participates in standard turn cycling (`focusNextMovableUnit`), allowing it to be played and active during the player's turn.
- **End-of-Turn Auto-Sentry**: At turn advance (`UnitActionSystem::advanceTurnUnits`), any unit aboard a carrier ship that remains without orders (`kOrderNone`) automatically transitions to sentry (`kOrderSentry`).
- **Colony Entry Awakening**: When a carrier ship enters a friendly colony tile (`MovementSystem::executeMove`), all sentry units aboard automatically lose their orders (`order = kOrderNone`), have their moves reset to `0` so they are fully refreshed, and will be played/cycled during that turn.
- **Orders Restrictions at Sea**: The only order that can be assigned to a unit aboard a boat on a water tile (at sea) is Sentry (`kOrderSentry`). Orders such as Fortify, Build Road, Plow, Colony, or GoTo are forbidden while aboard a ship at sea.
- **Boat-to-Boat Transfer**: A unit aboard a carrier ship can move directly onto an adjacent friendly carrier ship with available capacity. The unit is unlinked from the old carrier's transport chain and linked into the new ship's transport chain.
- **Multi-Unit Tile Selection Dialog**: Clicking on a map cell containing multiple player units (including carrier transports with sentry units aboard) opens a modal selection dialog (`UnitSelectionDialog`):
  - **Tile-Sized Icons**: Each entry displays a 16x16 native tile-sized unit icon on the left, complete with drop shadow, nationality badge, and orders glyph ('S', 'F', '-', etc.).
  - **Text Formatting**: Formatted dynamically as `{Country} {Unit type} ({Colonist profession})` (e.g., `Spanish Dragoons (Soldier)`, `Spanish Soldier (Fisherman)`, or `Spanish Caravel`).
  - **Active Unit Indicator**: The active unit's tile icon is framed by a 1-pixel border in palette white (`PaletteIndex::White`).
  - **Hierarchical Ordering**: Units without active orders (`kOrderNone`) are listed first (unordered transports followed immediately by their carried units, then unordered ground units), and units with active orders are pushed to the end (ordered transports with their carried units, then ordered ground units). Both the tile unit selection modal and the side panel tile unit list follow this ordering.
  - **Clearing Active Orders**: Clicking on a unit that has an active order (e.g. Sentry 'S', Fortify 'F', Plow 'P', Road 'R', GoTo 'G') clears the order to `kOrderNone`, resets its moves to 0 (so it will be played and active), and updates its displayed orders badge to '-' while keeping the message box open.
  - **Unit Activation**: Clicking on a unit that has no active order activates it, closes the message box, and centers the viewport if required.
- **Save Game State Lifecycle**: When loading saves via `GameScreenDialogs`, `GameState::setGameData` is bound immediately upon transfer to ensure carrier lookups, unit movement rules, and viewport rendering have full access to unit definitions.
- **Boarding Sources**: Units may board ships via field movement onto a transport's tile, dock interactions in `ColonyScreen`, or initial savegame/Europe placement.
- **Disembarkation**: Disembarkation unlinks the unit from the transport chain, resets unit order to `kOrderNone` (`0`), and exhausts remaining movement points ($S \leftarrow 0$); commodity-only `holdsOccupied` is unchanged.

#### Unit Location States

Units can exist in several location contexts:

| Location | Description | Position Values |
|----------|-------------|-----------------|
| **On Map** | Walking/sailing on the world map | `x`, `y` = dynamic map coordinates (`0..mapSizeX-1`, `0..mapSizeY-1`; classic default `0-57`, `0-71`) |
| **In Colony** | Working or garrisoned in a colony | `x`, `y` = colony coordinates |
| **On Transport** | Aboard a ship or wagon train | `x`, `y` = transport's coordinates, linked via `transportChain` |
| **Expected Soon in America** | Approaching American sea lanes (1 turn away; displayed in `Bound For`) | $x = y = 228 + \text{nation}$; transit turns in `statusFlags >> 4` |
| **Bound for America** | Sailing westward across the Atlantic (2+ turns; displayed in `Bound For`) | $x = y = 232 + \text{nation}$; transit turns in `statusFlags >> 4` |
| **In Europe (Harbor / Docks)** | Ships docked in Harbor Basin & non-naval units on Docks | $x = y = 236 + \text{nation}$ |
| **Expected Soon in Europe** | Approaching European harbor (1 turn away; displayed in `Expected Soon`) | $x = y = 240 + \text{nation}$; transit turns in `statusFlags >> 4` |
| **Bound for Europe** | Sailing eastward across the Atlantic (2+ turns; displayed in `Expected Soon`) | $x = y = 244 + \text{nation}$; transit turns in `statusFlags >> 4` |

*Note: In authentic MicroProse save files, European entity locations are encoded via $x = y = 228 + 4 \times \text{state} + \text{nation}$. Bits 4–6 of `statusFlags` (`(statusFlags >> 4) & 0x07`) track remaining transit voyage turns; `gotoX` and `gotoY` store the ship's High Seas departure/return square (defaulting to `NationData::lastSeaLaneX` / `lastSeaLaneY` for newly purchased ships). Upon transatlantic completion in `TurnSystem::advanceTurn`, `MovementSystem::findHighSeasArrivalTile` returns the ship to that High Seas square or the nearest unblocked Sea Lane tile if an enemy occupies it.*

#### Unit Equipment & Transformation

Units transform between types based on equipment:

| Base Unit | + Equipment | = Result |
|-----------|-------------|----------|
| Colonist | + 50 Muskets | Soldier |
| Colonist | + 100 Tools | Pioneer |
| Colonist | + 50 Horses | Scout |
| Soldier | + 50 Horses | Dragoon |
| Scout | + 50 Muskets | Dragoon |
| Colonist | (in church) | Missionary |
| Brave | + 50 Muskets | Armed Brave |
| Brave | + 50 Horses | Mounted Brave |
| Armed Brave | + 50 Horses | Mounted Warrior |

When a unit is de-equipped (e.g., Soldier loses muskets), it reverts to the base Colonist type but retains its profession.

#### Unit Profession vs Type

- **Type**: What the unit currently IS (Soldier, Pioneer, Ship, etc.) — determines movement, combat, abilities
- **Profession**: What the colonist's specialty IS (Expert Farmer, Master Blacksmith, etc.) — determines production bonuses

A "Veteran Soldier" is a Soldier (type) with profession = VeteranSoldier, giving combat bonuses.
A "Master Carpenter working as Pioneer" is a Pioneer (type) with profession = MasterCarpenter.

#### Movement Points

| Terrain | Cost | Notes |
|---------|------|-------|
| Grassland, Plains, Prairie, Savannah, Desert | 1 | Base land terrain |
| Forest (any type) | 2 | Forested terrain |
| Hills | 2 | Hilly terrain |
| Marsh, Swamp | 2-3 | Wetlands |
| Mountains | 3 | Impassable for wagons |
| Road | 1/3 | Roads reduce movement cost |
| River | 1/3 | Rivers aid movement |
| Ocean/Sea | 1 | Ships only |

Movement points are restored at the start of each turn. Base movement varies by unit type (see UnitType table).

#### Combat Values

| Value | Description |
|-------|-------------|
| **Attack** | Offensive strength when initiating combat |
| **Combat** | Defensive strength when attacked |

Combat is modified by:
- Attacker surprise bonus in open wilderness (+50%)
- Mounted charge bonus in open land (+50% for Dragoons/Cavalry/Mounted Braves)
- Terrain defense bonuses (Forest +50%, Hills +100%, Mountains +150%, Swamp/Marsh +50%)
- Fortifications (Stockade +100%, Fort +150%, Fortress +200%)
- Fortified order (`kOrderFortified`, +50%)
- Veteran status (+50%)
- Artillery in open (-75%)
- Artillery defending inside fortified colony vs Indian raids (+75%, manual p. 132)
- Native ambush in rough terrain (+terrain defense against European non-scouts; Scouts immune)
- Colonial forces ambush against King's regulars in countryside (+terrain defense)
- Spanish vs Indian settlements / braves (+50%)
- Fatigue penalty (proportional reduction up to -100% when attacking with $< 1$ MP; prompts `@HALF` dialog when Combat Analysis is disabled)
- Founding Fathers (George Washington guaranteed 100% veteran promotion; Paul Revere minuteman response; Francis Drake +50% Privateer strength; Hernan Cortes +50% village plunder & free treasure transport)

#### UnitType Enum

| Value | Name | Move | Attack | Combat | Cargo | Notes |
|-------|------|------|--------|--------|-------|-------|
| 0 | Colonist | 1 | 0 | 1 | 0 | Base colonist |
| 1 | Soldier | 1 | 2 | 2 | 0 | Armed with muskets |
| 2 | Pioneer | 1 | 0 | 1 | 0 | Has tools |
| 3 | Missionary | 2 | 0 | 1 | 0 | Converts natives |
| 4 | Dragoon | 4 | 3 | 3 | 0 | Mounted soldier |
| 5 | Scout | 4 | 1 | 1 | 0 | Mounted explorer |
| 6 | ToryRegular | 1 | 5 | 5 | 0 | King's infantry |
| 7 | ContinentalCavalry | 4 | 5 | 5 | 0 | Revolutionary cavalry |
| 8 | ToryCavalry | 4 | 6 | 6 | 0 | King's cavalry |
| 9 | ContinentalArmy | 1 | 4 | 4 | 0 | Revolutionary infantry |
| 10 | Treasure | 1 | 0 | 0 | 0 | Treasure transport |
| 11 | Artillery | 1 | 7 | 5 | 0 | Cannon |
| 12 | WagonTrain | 2 | 0 | 1 | 2 | Land transport |
| 13 | Caravel | 4 | 0 | 2 | 2 | Small ship |
| 14 | Merchantman | 5 | 0 | 6 | 4 | Medium ship |
| 15 | Galleon | 6 | 0 | 10 | 6 | Large ship |
| 16 | Privateer | 8 | 8 | 8 | 2 | Fast warship |
| 17 | Frigate | 6 | 16 | 16 | 4 | Warship |
| 18 | ManOWar | 5 | 24 | 24 | 6 | Battleship |
| 19 | Brave | 1 | 1 | 1 | 0 | Indian warrior |
| 20 | ArmedBrave | 1 | 2 | 2 | 0 | Armed Indian |
| 21 | MountedBrave | 4 | 2 | 2 | 0 | Mounted Indian |
| 22 | MountedWarrior | 4 | 3 | 3 | 0 | Elite mounted Indian |

#### Unit Categories

| Category | Types | Abilities |
|----------|-------|-----------|
| **Land Units** | Colonist, Soldier, Pioneer, Missionary, Dragoon, Scout, Artillery, Treasure | Walk on land, enter colonies |
| **Mounted Units** | Dragoon, Scout, MountedBrave, MountedWarrior, ContinentalCavalry, ToryCavalry | 4 move points, can retreat |
| **Naval Units** | Caravel, Merchantman, Galleon, Privateer, Frigate, ManOWar | Sail on water, transport cargo/units |
| **Transport Units** | WagonTrain, Caravel, Merchantman, Galleon, Privateer, Frigate, ManOWar | Carry other units |
| **Combat Ships** | Privateer, Frigate, ManOWar | Attack other ships |
| **Indian Units** | Brave, ArmedBrave, MountedBrave, MountedWarrior | Controlled by Indian nations |
| **King's Units** | ToryRegular, ToryCavalry, ManOWar (in expeditionary force) | Attack player during revolution |

#### UnitOrder Values (`UnitActionSystem`)

| Value | Constant | Key | Description |
|-------|----------|-----|-------------|
| 0 | `kOrderNone` | - | No orders, awaiting commands |
| 1 | `kOrderSentry` | S | Skip turns until awakened (or aboard transport) |
| 2 | `kOrderTradeRoute` | T | Follow automated trade route |
| 3 | `kOrderGoTo` | G | Move toward destination `(getGotoX(), getGotoY())` each turn |
| 4 | `kOrderLiveInVillage` | L | Colonist living in Indian village (learning) |
| 5 | `kOrderFortify` | F | Preparing defensive stance (transitions to `kOrderFortified` next turn; black 'F' order text; $+0\%$ bonus) |
| 6 | `kOrderFortified` | F | Currently fortified ($+50\%$ defense bonus; dark tone nation 'F' order text) |
| 7 | `kOrderBuildColony` | B | Founding new colony |
| 8 | `kOrderClearPlow` | P | Pioneer clearing forest (8 turns) or plowing field (5 turns) |
| 9 | `kOrderBuildRoad` | R | Pioneer building road (3 turns) |

#### Pioneer Work Progress

`turnsWorked` tracks progress on current task (`UnitActionSystem`):
- **Build Road (`kOrderBuildRoad`)**: 3 turns required, consumes 20 tools
- **Plow Field (`kOrderClearPlow` on unforested land)**: 5 turns required, consumes 20 tools
- **Clear Forest (`kOrderClearPlow` on forested land)**: 8 turns required, consumes 20 tools, delivers 20 lumber to nearest friendly colony
- **Hardy Pioneer (`Profession::HardyPioneer`)**: Performs work at double speed (+2 turns worked per turn)

#### Cargo System

Ships and wagon trains have cargo holds:

| Unit Type | Cargo Capacity | Notes |
|-----------|---------------|-------|
| WagonTrain | 2 | Land transport |
| Caravel | 2 | Small ship |
| Merchantman | 4 | Medium ship |
| Galleon | 6 | Large ship |
| Privateer | 2 | Fast warship |
| Frigate | 4 | Warship |
| ManOWar | 6 | Battleship |

Each hold can contain:
- **Cargo goods**: 100 units of any cargo type (0-15)
- **Units**: One colonist/soldier/etc. per slot used

The `cargoItem[0-5]` and `cargoHold[6]` arrays track active compacted commodity holds in `0..holdsOccupied-1` plus overloaded unit state:
- For goods: `cargoItem[0..holdsOccupied-1]` = cargo type, `cargoHold[0..holdsOccupied-1]` = quantity (`1..100`, compacted left on unload; unloaded tail slots `>= holdsOccupied` may contain stale DOS scratch values or overloaded state)
- For units: Tracked strictly via `transportChain` linked list without incrementing `holdsOccupied`; combined load is checked via `MovementSystem::getTotalUsedHolds`

##### Cargo Drag-and-Drop & Transfer Mechanics (`Colony::transferCargoToCarrier`)
- **Drag Source**: Warehouse bottom bar (16 cargo bins, `stock[0..15]`).
- **Drop Target**: Harbor dock area (docked ships, wagon trains, or pier cargo bay slots).
- **Hold Allocation & Capacity Rules**:
  - The carrier's capacity is determined dynamically from game data (or unit defaults: Wagon Train: 2, Caravel: 2, Merchantman: 4, Galleon: 6, Privateer: 2, Frigate: 4, Man-O-War: 6).
  - Embarked units (passengers) occupy capacity conceptually via `transportChain` (1 hold each, Treasure occupies 6) without incrementing `holdsOccupied`.
  - If a carrier already holds a partially filled active bay of the same commodity (`cargoHold[s] < 100` for `s < holdsOccupied`), additional stock is topped up into that bay up to the 100-unit cap.
  - If no matching partial bay exists and total holds used (`passengers + commodities`) is below capacity, a new commodity bay is appended at `holdsOccupied++`.
  - Transfer amount is between 1 and 100 units (`std::min(colonyStock, remainingHoldCapacity)`).
  - Colony warehouse stock is debited by the exact transferred amount, and the carrier's `cargoItem`, `cargoHold`, and commodity-only `holdsOccupied` are updated synchronously in `GameState`.
- **Cargo Unloading (`Colony::unloadCargoFromCarrier`)**:
  - Clicking on an occupied cargo bay on the pier or dragging it back to the warehouse bar unloads the commodity into the colony stock and frees the carrier's cargo hold.
- **Side Panel Transport Unit Display (`SidePanelWidget::renderActiveUnitContext`)**:
  - Directly below the unit order line, `renderActiveUnitContext` renders the tile terrain type (e.g. `(Grassland)`), terrain features (`(Minor River)`/`(Major River)`, `(Road)` including colonies, `(Plowed)`), and prime resources/rumors.
  - When an active carrier unit possesses commodity cargo (`cargoHold[s] > 0`) or embarked passengers, `With:` is rendered after the terrain lines with vertical padding, followed by passenger icons and commodity icons (sprites 22..37 for full 100t loads, 38..53 for partial loads), then the settlement block (if on a colony/village) and the sorted list of other units present on the tile (excluding the active unit and its displayed passengers).

#### TransportChain

Units aboard ships/wagons form a doubly-linked list:

| Field | Type | Description |
|-------|------|-------------|
| `nextUnitIdx` | int16_t | Next unit index in transport (-1 = end of list) |
| `prevUnitIdx` | int16_t | Previous unit index / transport unit index (-1 = none) |

> [!IMPORTANT]
> Unlinked units not aboard any transport must always have both `nextUnitIdx = -1` and `prevUnitIdx = -1` initialized by default (`struct TransportChain { int16_t nextUnitIdx = -1; int16_t prevUnitIdx = -1; };`). A value of `0` points to unit index 0 in `GameState::_units`, which would cause unlinked ground units to be falsely detected as loaded cargo/passengers aboard unit 0.

To find all units on a transport:
1. Get transport unit's first passenger from separate tracking
2. Follow `nextUnitIdx` chain until -1

#### Treasure Units

The Treasure unit type (10) is special:
- `profession` field stores `gold / 100` (e.g., `50` = `5,000` gold; `uint8_t` max `255` = `25,500` gold)
- Cannot fight, must be escorted
- Delivers gold to King when reaching Europe (player gets 50% on Galleon, less without)
- Created when conquistadors defeat Aztec/Inca cities

#### Special Unit States

| State | Description | Tracked By |
|-------|-------------|------------|
| **Active** | Currently selected unit | `header.activeUnit` |
| **Awaiting Orders** | No orders, turn not ended | `order == None`, `moves < maxSubPoints` |
| **Turn Complete** | Has moved or ordered | `moves >= maxSubPoints` or `order != None` |
| **In Combat** | Attacking/defending | Transient, not persisted |
| **Learning** | Colonist in Indian village | `order == LiveInVillage` |
| **Training** | Unit being trained in school | Tracked in colony data |
| **Damaged** | Ship damaged in combat | Tracked via special flag |

---

### 5. Colonies (up to 100)

Each colony tracks buildings, population, and production.

| Field | Type | Description |
|-------|------|-------------|
| `x`, `y` | uint8_t | Map position |
| `name` | char[24] | Colony name |
| `nation` | uint8_t | Owning nation (0-3) |
| `layoutIndex` | uint8_t | Settlement building visual layout index (`196 (0xC4)` = Layout 0 [Isabella], `216 (0xD8)` = Layout 1 [Recife], `16 (0x10)` = Layout 2 [Trois-Rivières]) |
| `statusFlags` | uint8_t | Settlement flags (`0x02` SoL 100%, `0x04` SoL >=50%, `0x08` Tory inefficiency, `0x40` coastal port, `0x80` flash CHANGE button) |
| `population` | uint8_t | Number of colonists |
| `occupation[32]` | uint8_t[] | Current job of each colonist slot (maps directly to Profession IDs, e.g. 9=Distiller, 10=Tobacconist, 11=Weaver, 12=FurTrader, 13=Carpenter, 14=Blacksmith, 15=Gunsmith, 16=Preacher, 17=Statesman, 18=Teacher, 19=Grass; students tracked via `schoolSlots`) |
| `profession[32]` | uint8_t[] | Innate profession of each colonist slot |
| `tiles[8]` | int8_t[] | Colonist index working each surrounding tile (-1 = none). Indexed in compass-axis order: 0:North, 1:East, 2:South, 3:West, 4:NorthWest, 5:NorthEast, 6:SouthEast, 7:SouthWest |
| `buildings` | BuildingFlags | What buildings exist |
| `customHouse` | CustomHouseFlags | Auto-export settings |
| `hammers` | uint16_t | Accumulated production hammers |
| `buildingInProduction` | uint8_t | Building or unit being constructed (0-41 = buildings, 42 = Wagon Train, 43 = Artillery, 44 = Caravel, 45 = Merchantman, 46 = Galleon, 47 = Privateer, 48 = Frigate, 255 = none) |
| `warehouseLevel` | uint8_t | Effective warehouse level stored in saves (`0`=none, `1`=Warehouse, `2`=Warehouse Expansion) |
| `stock[16]` | int16_t[] | Cargo stockpiles (can be negative) |
| `rebelDividend` | uint32_t | Rebel sentiment numerator |
| `rebelDivisor` | uint32_t | Rebel sentiment denominator |
| `aiColonyFlags`, `aiGarrisonNeeded` | uint8_t | Persistent AI colony flags (`kColonyAiFlagEarlyGrowth = 0x80`) & garrison demand |
| `colonistSkillProgress[16]` | uint8_t[] | Packed 4-bit training/field experience nibbles (`get/setColonistSkillProgress`) |
| `turnsSinceAIReeval` | uint8_t | Turns since AI worker reallocation (capped 127) |
| `aiPrimaryExportCargo` | int8_t | AI primary export commodity (`-1` = none) |
| `aiExtraDefendersNeeded`, `turnsSinceShipVisit` | uint8_t | Additional AI field defenders needed & turns since AI ship pickup |
| `warehouseOverflowMask`, `capitolCount`, `colonyTickAccum`, `rushedOrBonusHammers` | uint8_t / uint16_t | Overflow notifications, Capitol count, tick accumulator, rushed/bonus hammers |
| `seenPopulation[4]`, `seenFortLevel[4]` | uint8_t[] | Last scouting/visibility snapshot of colony population & fort tier per foreign nation |
| `schoolSlots[3]` | SchoolSlotData[3] | School faculty slots: 3 slots of 4 bytes (`teacherIdx`, `studentIdx`, `turnsWorked`, `turnsRequired`) |

#### BuildingFlags

Buildings are tracked as upgrade levels. In binary DOS save files (`.SAV`), multi-tier buildings are stored as cumulative bitmasks (`0` = none, `1` = Tier 1 [bit 0], `3` = Tier 2 [bits 0, 1], `7` = Tier 3 [bits 0, 1, 2]):

| Field | Bits | Bitmask Values | Buildings |
|-------|------|----------------|-----------|
| `stockade` | 3 | 0, 1, 3, 7 | None (`0`) → Stockade (`1`) → Fort (`3`, e.g. Bahia) → Fortress (`7`, e.g. Isabella) |
| `armory` | 3 | 0, 1, 3, 7 | None (`0`) → Armory (`1`) → Magazine (`3`) → Arsenal (`7`) |
| `docks` | 3 | 0, 1, 3, 7 | None (`0`) → Docks (`1`) → Drydock (`3`) → Shipyard (`7`) |
| `townHall` | 3 | 1, 3, 7 | Town Hall (`1`) → Tier 2 (`3`) → Tier 3 (`7`) |
| `schoolhouse` | 3 | 0, 1, 3, 7 | None (`0`) → Schoolhouse (`1`) → College (`3`) → University (`7`) |
| `warehouse` | 2 | 0, 1, 3 | None (`0`) → Warehouse (`1`) → Expansion (`3`) |
| `stables` | 1 | 0, 1 | None → Stable |
| `customHouse` | 1 | 0, 1 | None → Custom House |
| `printingPress` | 2 | 0, 1, 3 | None (`0`) → Printing Press (`1`) → Newspaper (`3`) |
| `weaversHouse` | 3 | 0, 1, 3, 7 | None (`0`) → House (`1`) → Shop (`3`) → Textile Mill (`7`) |
| `tobacconistsHouse` | 3 | 0, 1, 3, 7 | None (`0`) → House (`1`) → Shop (`3`) → Cigar Factory (`7`) |
| `rumDistillersHouse` | 3 | 0, 1, 3, 7 | None (`0`) → House (`1`) → Distillery (`3`) → Rum Factory (`7`) |
| `capitol` | 2 | 0, 1, 3 | None → Capitol → Expansion |
| `furTradersHouse` | 3 | 0, 1, 3, 7 | None (`0`) → House (`1`) → Post (`3`) → Fur Factory (`7`) |
| `carpentersShop` | 2 | 0, 1, 3 | None (`0`) → Carpenter's Shop (`1`) → Lumber Mill (`3`) |
| `church` | 2 | 0, 1, 3 | None (`0`) → Church (`1`) → Cathedral (`3`) |
| `blacksmithsHouse` | 3 | 0, 1, 3, 7 | None (`0`) → House (`1`) → Shop (`3`) → Iron Works (`7`) |

#### CustomHouseFlags

One bit per cargo type (0-15), indicating auto-export when a Custom House is built. Newly founded colonies initialize this 16-bit mask to `Colonize::CUSTOM_HOUSE_DEFAULT_MASK` (`0x1ED6`).

#### Tile Assignment

The 8 tiles surrounding a colony are indexed 0-7 in compass-axis order (`0:N, 1:E, 2:S, 3:W, 4:NW, 5:NE, 6:SE, 7:SW`). `tiles[i]` contains the colonist slot index working that tile, or -1 if unworked.

#### Education Slots (`schoolSlots[3]`)

Educational pairings are tracked in 3 slots of 4 bytes:
- `Slot 0`: Bytes 0-3 (`teacherIdx`, `studentIdx`, `turnsWorked`, `turnsRequired`)
- `Slot 1`: Bytes 4-7 (`teacherIdx`, `studentIdx`, `turnsWorked`, `turnsRequired`)
- `Slot 2`: Bytes 8-11 (`teacherIdx`, `studentIdx`, `turnsWorked`, `turnsRequired`)
Available slots depend on institution tier: Schoolhouse (1 slot), College (2 slots), University (3 slots).

#### Settlement Building Layouts

The settlement screen lot displays buildings and natural scenery according to 6 fallback static spatial layout variants (`0..5`: Isabella, Recife, Trois-Rivières, Vlissingen, New Amsterdam, Roanoke) when `TailData::colonyLayoutSeed == 0` or overridden, alongside the authentic DOS 15-slot PRNG layout generator driven by `TailData::colonyLayoutSeed`:
- **Layout 0 (`layoutIndex == 196`)**: Default layout (e.g. Isabella). Town Hall at `{87, 12}`, Carpenters Shop at `{15, 103}`, Weavers House at `{67, 55}`, Tobacconists House at `{56, 14}`, Stables at `{68, 97}`.
- **Layout 1 (`layoutIndex == 216`)**: Recife layout. Town Hall at `{66, 87}`, Carpenters Shop at `{10, 76}`, Blacksmiths House at `{96, 53}`, dense trees at top-center `{87, 11}`.
- **Layout 2 (`layoutIndex == 16`)**: Trois-Rivières layout. Town Hall at `{66, 87}`, Stables at `{10, 76}`, Carpenters Shop at `{128, 53}`, Blacksmiths House at `{56, 13}`, Tobacconists House at `{173, 18}`, Fur Traders House at `{8, 41}`, Weavers House at `{37, 45}`, Rum Distillers at `{145, 15}`, Fortification at `{123, 106}`, Docks at `{123, 55}`. Natural scenery: Sprite 43 (Rolling hills) at `{6, 14}` and `{15, 102}`, Sprite 42 (Dense trees) at `{87, 11}`, Sprite 44 (Tree clusters) at `{67, 54}` and `{96, 53}`.
- **Layout 3**: Vlissingen layout variant. Town Hall at `{66, 87}`, Carpenters Shop at `{6, 14}`, Blacksmiths House at `{8, 41}`, Weavers House at `{173, 18}`, Tobacconists House at `{96, 53}`, Rum Distillers at `{56, 13}`, Fur Traders House at `{37, 45}`, Warehouse at `{10, 76}`, Fortification at `{123, 106}`, Docks at `{123, 55}`. Natural scenery: Sprite 43 (Rolling hills) at `{128, 53}` and `{15, 102}`, Sprite 42 (Dense trees) at `{87, 11}`, Sprite 44 (Tree clusters) at `{145, 15}` and `{67, 54}`.
- **Layout 4**: New Amsterdam layout variant. Church at `{87, 12}`, Armory at `{6, 14}`, Blacksmiths House at `{145, 15}`, Tobacconists House at `{173, 18}`, Fur Traders House at `{8, 41}`, Weavers House at `{37, 45}`, Carpenters Shop / Lumber Mill at `{128, 53}`, Schoolhouse at `{15, 77}`, Stables at `{10, 102}`, Town Hall at `{66, 87}`, Fortification at `{123, 106}`, Docks at `{123, 55}`. Natural scenery: Sprite 43 (Rolling hills) at `{15, 102}` and `{128, 53}`, Sprite 42 (Dense trees) behind Church at `{87, 11}`, Sprite 44 (Tree clusters) at `{56, 13}` and `{96, 53}`, Sprite 47 (Arbor) at `{67, 54}`.
- **Layout 5**: Roanoke layout variant. Town Hall at `{66, 87}`, Church at `{87, 12}`, Carpenters Shop at `{15, 102}`, Blacksmiths House at `{173, 18}`, Tobacconists House at `{145, 15}`, Rum Distillers at `{56, 13}`, Fur Traders House at `{96, 53}`, Weavers House at `{37, 45}`, Warehouse at `{128, 53}`, Stables at `{68, 97}`, Custom House at `{170, 55}`, Fortification at `{123, 106}`, Docks at `{123, 55}`. Natural scenery: Sprite 43 (Rolling hills) at `{6, 14}` and `{10, 76}`, Sprite 44 (Tree clusters) at `{56, 13}`, `{145, 15}`, `{8, 41}`, `{37, 45}`, and `{67, 54}`.

---

### 6. Indian Tribes/Villages (up to 100)

Each village tracks population and relations.

| Field | Type | Description |
|-------|------|-------------|
| `x`, `y` | uint8_t | Map position |
| `nation` | IndianNation | Tribe (0-7) |
| `state` | TribeState | State flags |
| `population` | uint8_t | Village population |
| `mission` | int8_t | Mission owner (-1 = none, 0-3 = nation) |
| `growthProgress` | uint8_t | Population growth accumulator (`+population` per turn; `>= 20` grows village or spawns a Brave at cap) |
| `lastCargoBought` | int8_t | Last cargo type bought (-1 = none) |
| `lastCargoSold` | int8_t | Last cargo type sold (-1 = none) |
| `refusedTradeCargo` | int8_t | Haggle/trade rejection state (-1=none, -2=angry/refused, 0..15=cargo rejected) |
| `alarm[4]` | int16_t[4] | Per-European-nation alarm level (`0..3`; accessed via `getAlarm`, `setAlarm`, `hasAnyAlarm`) |

#### IndianNation Enum

| Value | Name | Tech Level | Treasure |
|-------|------|------------|----------|
| 0 | Inca | Civilized | Jewelled Relics |
| 1 | Aztec | Advanced | Gold Bars |
| 2 | Arawak | Agrarian | Bone Jewelry |
| 3 | Iroquois | Agrarian | Wood Carvings |
| 4 | Cherokee | Agrarian | Turquoise |
| 5 | Apache | Semi-Nomadic | Beads |
| 6 | Sioux | Semi-Nomadic | Beads |
| 7 | Tupi | Semi-Nomadic | Gems |

#### TribeState Flags

| Flag | Description |
|------|-------------|
| `needsBrave` | Bit `0` (`0x01`): Village lacks a living brave (`1` = eligible to spawn 1 replacement; `0` = brave alive) |
| `learned` | Skill has been learned from village |
| `capital` | Is tribal capital |
| `scouted` | Visited by scout |

---

### 7. Indian Relations (8 tribes × per nation data)

Global relations between Indian nations and European powers.

| Field | Type | Description |
|-------|------|-------------|
| `level` | uint8_t | Civilization level |
| `armedBraves` | uint8_t | +2 per 100 muskets sold to tribe |
| `horseHerds` | uint8_t | Horse population from trades |
| `aiFlags` | uint8_t | Tribal AI persistent bitflags (`0x20` joined Tories in Revolution [`kIndianAiFlagJoinedTories`], `0x40` permanent war grudge toward human [`kIndianAiFlagGrudge`], `0x80` extinction notification emitted [`kIndianAiFlagExtinct`]) |
| `horsePool` | int16_t | Tribal horse pool reserve (`TribeAIState::horsePool`; 25 horses mount 1 Brave) |
| `capitalX`, `capitalY` | uint8_t | Coordinates of the tribe's capital village |
| `landEncroachmentCount` | uint8_t | Accumulated colonial land encroachment counter |
| `tribalGoldTreasury` | int16_t | Tribe's accumulated treasury for trade/tribute |
| `stock[16]` | int16_t[] | Trading stock per cargo (can be negative) |
| `turnContactState[4]` | int16_t[4] | Per-nation turn contact flags |
| `tensionAccumulator[4]` | int8_t[4] | Global per-nation tension accumulator |
| `meeting[4]` | MeetingStatus[] | Met each European nation |
| `aggr[4]` | AggressionLevel[] | Aggression toward each nation |

---

### 8. Map (58 × 72 × 4 layers)

The map consists of 4 layers of tile data.

#### Map Layers

| Layer | Purpose |
|-------|---------|
| 0 | Base terrain + forest + water + physical features |
| 1 | Tile flags & improvements (`0x01` unit present on inner map tile `1..mapSizeX-2`, `1..mapSizeY-2`; `0x02` settlement [colony or village] present; `0x04` depleted prime resource / explored rumor; `0x08` road; `0x10` settlement radius/claimed land; `0x20` Pacific Ocean on water tiles or companion plow bit on plowed land; `0x40` plowed field/improvement) |
| 2 | Regional territory & Indian tribal ownership zone ID (`(l2 >> 4) & 0x0F`: 0–3 European, 4–11 Indian, 15 Wilderness) |
| 3 | Fog of War / Exploration bitmask per nation (Upper nibble: European powers via `0x10 << playerNation`: Bit 4: English, Bit 5: French, Bit 6: Spanish, Bit 7: Dutch; Lower nibble: Native American trail/exploration) |

> [!IMPORTANT]
> **MS-DOS `.SAV` Map Flag & Tile Chain Invariants (`VICEROY.EXE` `@UNITFLAG` / `@COLONYFLAG`):**
> Original `VICEROY.EXE` (`0x65b4`, `0x5e48`, `0x5e76`, `0x5eb0`, `0x6792..0x68b8`) enforces four strict invariants when loading `.SAV` files:
> 1. **Layer 1 `0x01`**: Set iff an active on-map unit occupies an inner tile (`1 <= x < mapSizeX - 1`, `1 <= y < mapSizeY - 1`); stale `0x01` triggers `@UNITFLAG` (`"Unit Flags Error (%NUMBER0, %NUMBER1) (%STRING0)."`).
> 2. **Layer 1 `0x02`**: Set iff a Colony or Native village occupies `(x, y)`; stale `0x02` with European owner `< 4` triggers `@COLONYFLAG`.
> 3. **Layer 2 `(l2 >> 4)`**: Must match the occupying Colony (`0..3`), Tribe (`4..11`), or active inner-map Unit (`u.owner`, including ships at sea); `0x0F` causes `VICEROY.EXE` to treat the unit as missing.
> 4. **Per-tile `transportChain` list**: All units sharing the exact same `(x, y)` coordinate (on-map and in Europe `228..247`) must form a single symmetric doubly-linked list (`prevUnitIdx` / `nextUnitIdx`).
> `GameState::syncDosMapFlags()` and `GameState::hasInvalidDosMapFlags()` enforce and repair these invariants (called automatically by `refreshDosSummaryTables()` and `saveGameToFile()` whenever dirty or invalid, while preserving byte-identical round-trips for clean DOS saves).

#### MapTile Union (Layer 0)

| Field | Bits | Description |
|-------|------|-------------|
| `tile` | 3 | Base terrain type (0-7) |
| `forest` | 1 | Has forest |
| `water` | 1 | Is water tile |
| `phys` | 3 | Physical feature overlay |

#### Base Terrain Types (Unforested)

| Value | Name |
|-------|------|
| 0 | Tundra |
| 1 | Desert |
| 2 | Plains |
| 3 | Prairie |
| 4 | Grassland |
| 5 | Savannah |
| 6 | Marsh |
| 7 | Swamp |

#### Forested Terrain (forest bit = 1)

| Value | Name |
|-------|------|
| 0 | Boreal Forest |
| 1 | Scrub Forest |
| 2 | Mixed Forest |
| 3 | Broadleaf Forest |
| 4 | Conifer Forest |
| 5 | Tropical Forest |
| 6 | Wetland Forest |
| 7 | Rain Forest |

#### Water Terrain (water bit = 1)

| Value | Name |
|-------|------|
| 0 | Arctic |
| 1 | Ocean |
| 2 | Sea Lane |

#### Physical Features (phys field)

| Value | Feature |
|-------|---------|
| 0x00 | None |
| 0x08 | Light Forest |
| 0x10 | Heavy Forest |
| 0x18 | Sea (water flag) |
| 0x20 | Hills |
| 0x40 | River |
| 0x80 | Mountain |
| 0xC0 | Major River |

#### Tail Data (`TailData`, 614 bytes) & StuffData (`StuffData`, 727 bytes)

`TailData` is a 614-byte block situated immediately after `MapData` ($4 \times \text{mapSizeX} \times \text{mapSizeY}$ bytes; `16,704` bytes for classic $58 \times 72$) and preceding optional `TradeRouteData`. Unmodified MS-DOS `.SAV` loads preserve `StuffData` and `TailData` verbatim for byte-for-byte identical round-trips (`_dosStatsDirty == false`), while turn advance / explicit saves refresh summary tables on demand (`recomputeTailConnectivity()` and `refreshDosSummaryTables()`). Disassembly of MS-DOS `VICEROY.EXE` (`LoadGame` / `SaveGame`) identified the exact DGROUP fields serialized across `StuffData` (30 UI/engine globals plus `uint16_t zoomLevel`) and `TailData`:

| Field | Size | Description |
| :--- | :--- | :--- |
| `seaCoarseConnectivity[15][18]` | 270 B | **Coarse Naval Connectivity Grid**: $15 \times 18$ coarse region sea reachability matrix (covering scaled blocks across `mapSizeX x mapSizeY`, $4 \times 4$ tiles at $58 \times 72$). |
| `landCoarseConnectivity[15][18]` | 270 B | **Coarse Land Connectivity Grid**: $15 \times 18$ coarse region continent/land reachability matrix. |
| `continentFertileTiles[16]` | 16 B (`uint8_t[16]`) | **Continent Fertile Tiles**: Plains/Prairie/Grassland/Savannah tile counts per continent. |
| `continentStatsExtra[16]` | 16 B (`uint8_t[16]`) | **Companion Continent Metrics**: Secondary continent terrain counters. |
| `continentTotalTiles[16]` | 32 B (`uint16_t[16]`) | **Continent Total Tiles**: Total land tiles per continent. |
| `prngState` | 4 B | **PRNG State**: Persisted MS-DOS pseudorandom generator state. |
| `colonyLayoutSeed` | 4 B | **Colony Layout Seed**: Master 32-bit unsigned seed for procedural colony building lot permutations (`s = colonyLayoutSeed + (colony.y << 8) + colony.x`). |
| `mapFeatureSeed` | 2 B (`uint16_t`) | **Natural Resource & Lost City Rumors Seed**: Master 16-bit seed for procedural $8 \times 8$ grid feature placement (`prime_offset = mapFeatureSeed & 0x0F`, `lcr_offset = (mapFeatureSeed >> 4) & 0x0F`). |

*(Note: European commodity net volume accumulators reside in `SaveGameHeader::europeMarketVolume[16]`, not `TailData`.)*

##### Dynamic Feature Placement Formula
Natural resources and Lost City Rumors are not stored statically in the tile map layers. They are calculated dynamically using `TailData::mapFeatureSeed`:
- `offsetByte = getMapFeatureSeed()` (`prime = (offsetByte != 0) ? (offsetByte & 0x0F) : 8`, `lcr = (offsetByte != 0) ? ((offsetByte >> 4) & 0x0F) : 7`)
- **Lost City Rumor** (`ExplorationSystem.cpp`, `TileRenderer.cpp`): Unforested wilderness land (`(l2 >> 4) == 0x0F`, `l1 & 0x04 == 0`) where:
  $$r_{\text{val}} = (x + 64 \cdot \text{lcr} + 68 \cdot \text{prime} + \lfloor y / 4 \rfloor \cdot 12) \bmod 128$$
  matches `rumorPatterns[y % 4]` (`{2,19,96,113}`, `{36,53,70,87}`, `{10,27,104,121}`, `{44,61,78,95}`).
- **Prime Resource** (`TileRenderer.cpp`): Uses `primePatterns[y % 4]` (`{0,10,17,27,34,40,51,57}`, `{4,14,21,31,38,44,55,61}`, `{2,8,19,25,32,42,49,59}`, `{6,12,23,29,36,46,53,63}`):
  - **Forested**: `(x + 4 * prime + (y / 4) * 12 + 60) % 64` (requires `l1 & 0x04 == 0`)
  - **Unforested**: `(x + 4 * prime + (y / 4) * 12) % 64` (Mountains `0xA0` downgrade from Big Silver to Small Silver when `l1 & 0x04 != 0`; coastal Fisheries require land within Chebyshev distance `2` and `l1 & 0x04 == 0`).

---

### 9. Trade Routes (up to 12)

Automated cargo transport routes. When a transport (`WagonTrain` or naval cargo carrier) has `order == kOrderTradeRoute (2)`, its `UnitData::profession` byte stores the assigned route and stop via nibble helpers: low nibble (`0x0F`) = `routeIdx` (`0..11`), high nibble (`0xF0`) = `stopIdx` (`0..3`).

| Field | Type | Description |
|-------|------|-------------|
| `name` | char[32] | Route name |
| `type` | uint8_t | 0 = land (wagon), 1 = sea (ship) |
| `entries` | uint8_t | Number of stops (1-4) |
| `entry[4]` | TradeRouteEntry[] | Up to 4 destinations |

#### TradeRouteEntry

| Field | Type | Description |
|-------|------|-------------|
| `destination` | uint16_t | Colony index, or `TRADE_ROUTE_DEST_EUROPE` (`999` / `0x03E7`) for Europe |
| `unloadingSize` | uint8_t (4 bits) | Low nibble: number of cargo types to unload (`0..6`) |
| `loadingSize` | uint8_t (4 bits) | High nibble: number of cargo types to load (`0..6`) |
| `cargo[2]` | TradeRouteCargo[] | `[0]` = load list, `[1]` = unload list (`getLoadCargo`/`getUnloadCargo`) |

#### TradeRouteCargo

Six 4-bit cargo type indices packed into 3 bytes (accessed via `getItem(slot)` / `setItem(slot, cargo)`).

---

### 10. Viewport / UI State

Camera and view settings.

| Field | Type | Description |
|-------|------|-------------|
| `x`, `y` | uint16_t | Active unit position |
| `zoomLevel` | uint16_t | Map zoom: 0=15×12, 1=30×24, 2=60×48, 3=120×96 |
| `viewportX`, `viewportY` | uint16_t | Camera position |

---

## Cargo Types

| Index | Name | Raw/Processed |
|-------|------|---------------|
| 0 | Food | Raw |
| 1 | Sugar | Raw |
| 2 | Tobacco | Raw |
| 3 | Cotton | Raw |
| 4 | Furs | Raw |
| 5 | Lumber | Raw |
| 6 | Ore | Raw |
| 7 | Silver | Raw |
| 8 | Horses | Special |
| 9 | Rum | Processed (from Sugar) |
| 10 | Cigars | Processed (from Tobacco) |
| 11 | Cloth | Processed (from Cotton) |
| 12 | Coats | Processed (from Furs) |
| 13 | Trade Goods | Special |
| 14 | Tools | Processed (from Ore) |
| 15 | Muskets | Processed (from Tools) |

---

## Professions

| Index | Name | Specialty |
|-------|------|-----------|
| 0 | Expert Farmer | Food production |
| 1 | Master Sugar Planter | Sugar production |
| 2 | Master Tobacco Planter | Tobacco production |
| 3 | Master Cotton Planter | Cotton production |
| 4 | Expert Fur Trapper | Fur trapping |
| 5 | Expert Lumberjack | Lumber production |
| 6 | Expert Ore Miner | Ore mining |
| 7 | Expert Silver Miner | Silver mining |
| 8 | Expert Fisherman | Fishing |
| 9 | Master Distiller | Rum production |
| 10 | Master Tobacconist | Cigar production |
| 11 | Master Weaver | Cloth production |
| 12 | Master Fur Trader | Coat production |
| 13 | Master Carpenter | Construction |
| 14 | Master Blacksmith | Tool production |
| 15 | Master Gunsmith | Musket production |
| 16 | Firebrand Preacher | Cross production |
| 17 | Elder Statesman | Liberty bell production |
| 18 | Student | Learning |
| 19 | Free Colonist | No specialty |
| 20 | Hardy Pioneer | Road/field building |
| 21 | Veteran Soldier | Combat bonus |
| 22 | Seasoned Scout | Exploration |
| 23 | Veteran Dragoon | Mounted combat |
| 24 | Jesuit Missionary | Native conversion |
| 25 | Indentured Servant | Penalty to production |
| 26 | Petty Criminal | Penalty to production |
| 27 | Indian Convert | Native convert |

---

## GameState Class Interface

```cpp
class GameState {
public:
    // Factory methods
    static std::unique_ptr<GameState> createNewGame(
        Colonize::Difficulty difficulty,
        Colonize::Nation nation,
        const std::string& leaderName,
        int mapWidth = Colonize::MAP_WIDTH,
        int mapHeight = Colonize::MAP_HEIGHT,
        bool initializeEmptyMap = true
    );
    
    static std::unique_ptr<GameState> loadFromSaveGame(
        const Colonize::SaveGame& save
    );
    
    // Serialization
    Colonize::SaveGame toSaveGame() const;
    
    // Time
    uint16_t getYear() const;
    bool isAutumn() const;
    uint16_t getTurn() const;
    void advanceTurn();
    
    // Difficulty
    Colonize::Difficulty getDifficulty() const;
    
    // Players
    Colonize::Nation getHumanNation() const;
    const Colonize::PlayerData& getPlayer(int index) const;
    
    // Nations
    const Colonize::NationData& getNation(int index) const;
    uint32_t getGold(Colonize::Nation nation) const;
    
    // Map
    uint16_t getMapWidth() const;
    uint16_t getMapHeight() const;
    const Colonize::MapData& getMapData() const;
    Colonize::MapData& getMapData();
    void resizeMap(int width, int height);
    void setMapData(const Colonize::MapData& map);
    Colonize::MapTile getTile(int layer, int x, int y) const;
    void setTile(int layer, int x, int y, Colonize::MapTile tile);
    bool isDosStatsDirty() const;
    void markDosStatsDirty(bool dirty = true);
    void recomputeTailConnectivity();
    void refreshDosSummaryTables(const Colonize::GameData* gameData = nullptr);
    void updateUnitLayer1Bit(int x, int y);
    void updateSettlementLayer1Bit(int x, int y);
    void syncUnitPresenceLayer1();
    void syncDosMapFlags();
    bool hasInvalidDosMapFlags() const;
    void setGameData(const Colonize::GameData* gameData);
    const Colonize::GameData* getGameData() const;
    
    // Units
    const std::vector<Colonize::UnitData>& getUnits() const;
    Colonize::UnitData* getUnit(int index);
    int addUnit(const Colonize::UnitData& unit);
    void removeUnit(int index);
    
    // Colonies
    const std::vector<Colonize::ColonyData>& getColonies() const;
    Colonize::ColonyData* getColony(int index);
    int addColony(const Colonize::ColonyData& colony);
    void removeColony(int index);
    
    // Tribes
    const std::vector<Colonize::TribeData>& getTribes() const;
    void removeTribe(int index);
    
    // Trade Routes
    uint16_t getTradeRouteCount() const;
    void setTradeRouteCount(uint16_t count);
    const std::array<Colonize::TradeRouteData, 12>& getTradeRoutes() const;
    std::array<Colonize::TradeRouteData, 12>& getTradeRoutes();
    const Colonize::TradeRouteData* getTradeRoute(int index) const;
    Colonize::TradeRouteData* getTradeRoute(int index);
    
    // Viewport
    int getViewportX() const;
    int getViewportY() const;
    void setViewport(int x, int y);
    int getZoomLevel() const;
    void setZoomLevel(int level);
    
    // Active unit
    int getActiveUnitIndex() const;
    void setActiveUnitIndex(int index);

    // Configurable Engine Limits
    uint32_t getMaxColonies() const;
    void setMaxColonies(uint32_t limit);
    uint32_t getMaxUnits() const;
    void setMaxUnits(uint32_t limit);
    bool canCreateUnit(int count = 1) const;
    bool canCreateColony() const;

private:
    // Mirror of SaveGame structures
    Colonize::SaveGameHeader _header{};
    std::array<Colonize::PlayerData, 4> _players{};
    Colonize::OtherData _other{};
    std::array<Colonize::NationData, 4> _nations{};
    std::vector<Colonize::UnitData> _units;
    std::vector<Colonize::ColonyData> _colonies;
    std::vector<Colonize::TribeData> _tribes;
    std::array<Colonize::IndianRelationsData, 8> _indianRelations{};
    Colonize::StuffData _stuff{};
    Colonize::MapData _map{};
    Colonize::TailData _tail{};
    std::array<Colonize::TradeRouteData, 12> _tradeRoutes{};
    const Colonize::GameData* _gameData = nullptr;
    bool _enforceClassicLimits = true;
    bool _classicSavIncompatible = false;
    uint32_t _maxColonies = 100;
    uint32_t _maxUnits = 300;
    bool _pendingNewWorldDiscovery = false;
};
```

- **Classic `.SAV` Compatibility Flag (`_classicSavIncompatible`):** `GameState::isClassicSavIncompatible()` / `GameState::requiresNativeSaveFormat()` returns `true` whenever `_classicSavIncompatible` is latched (`> 300` units added, `> 100` colonies founded, loaded from a non-compatible `.VSV` with `kVsvFlagClassicSavIncompatible`, or explicitly set), runtime counts/map dimensions exceed classic bounds, or `hasNonDefaultExtensions()` is true. Non-compatible states save exclusively to `.VSV` (`"VCRYVSV\0"`), never overwriting `.SAV` files (while pure classic campaigns saved in `.VSV` keep `kVsvFlagClassicSavIncompatible` clear on reload).

---

## New Game Initialization

When `createNewGame()` is called:

1. **Header**
   - Year: 1492
   - Season: Annual / Spring (`autumn = 0`)
   - Turn: 0
   - Difficulty: As specified
   - All founding fathers: -1 (unclaimed)
   - All events: Not shown
   - Expeditionary force: Based on difficulty (`[15 + 8*diff, 5*(diff+1), 2 + 3*diff, 2 + 6*diff]`)

2. **Players**
   - Slot `static_cast<int>(nation)`: Human, specified country & leader name
   - Remaining 3 nation slots (`0..3`): AI, default leader names from `GameData::getLeaders()` (with fallbacks)

3. **Nations**
   - Tax rate: 0%
   - Gold: Based on difficulty
   - No boycotts
   - No founding fathers
   - Generate initial recruit pool

4. **Map**
   - Generate empty ocean (placeholder) or use specified map
   - All tiles: Sea (0x18)

5. **Units**
   - Starting ship at Europe port
   - Starting colonists aboard

6. **Colonies**: Empty

7. **Tribes**: Generated based on map (placeholder: none)

8. **Trade Routes**: Empty

### 12. Hall of Fame (`HALLFAME.DAT`, 210 bytes) & Autosave Slots

- **`HALLFAME.DAT` (5 entries × 42 bytes = 210 bytes, `HallOfFameEntry`):**
  - `+0x00` `char name[24]`
  - `+0x18` `int16_t nation` (`0..3`, `-1` = empty)
  - `+0x1A` `int16_t inRevolution` (`1` = independence declared)
  - `+0x1C` `int16_t wonIndependence` (`1` = War of Independence won)
  - `+0x1E` `int16_t year`
  - `+0x20` `int16_t season` (`0` = Spring, `1` = Autumn)
  - `+0x22` `int16_t difficulty` (`0..4`, `-1` = empty)
  - `+0x24` `int16_t score` (`-1` = empty)
  - `+0x26` `int16_t ratingPercent` (`-1` = empty)
  - `+0x28` `int16_t rankIndex` (`0..23` `@SCORE` index, `-1` = unranked at 0% / empty)
  - Entries sort descending by **`ratingPercent`** (ties keep existing entries ahead).
- **Autosave Cadence (`VICEROY.EXE 0x05638`):** When `GameOptions::autosave` is enabled, `GameScreen::endTurn()` writes `COLONY08.SAV` (inside `assetsPath`) on decade Springs (`year % 10 == 0 && !autumn && turn > 2`) and `COLONY09.SAV` on all other turns — or, when `gameState().requiresNativeSaveFormat()` is true, `AUTOSAVE_DECADE.VSV` and rotating `AUTOSAVE_01..NN.VSV` (`ClientConfig::getVsvAutosaveSlots()`, default `5`) inside the user saves directory (`Screen::getEffectiveVsvSavesPath()`).

---

### 11. AI Engines State (`NationData`, Unit AI Orders & `AIBlackboard`)

Beyond the persistent save blocks above, `VICEROY.EXE` and `Viceroy::AI` track autonomous state across European AI nations, Native villages, and Royal Expeditionary Force landings:

1. **Independence & Rebel Bit (`NationData::nationFlags`)**:
   - Bit `0x04` on `NationData::nationFlags` (`Colonize::NationData::nationFlags & Colonize::kNationFlagIndependent`) denotes that the European power has declared independence (switching displayed name to `Country::independentName` from `NAMES.TXT @INDEPENDENT`).
2. **DOS Internal AI Unit Orders (`AI1`–`AI19` / `UnitData::order` `0x10..0x22`)**:
   - Standard user orders occupy `0x00..0x0F`, whereas autonomous European AI task assignments use `0x10` (`AI1`) through `0x22` (`AI19`): defense/garrison (`AI1`, `AI2`, `AI6`, `AI7`), scouting (`AI3`), pioneering (`AI4`), colony founding (`AI5`), naval transport & trade (`AI8`–`AI11`, `AI18`–`AI19`), warship patrol & privateering (`AI12`, `AI13`), land warfare (`AI14`, `AI15`), missionary (`AI16`), and inland wagon hauling (`AI17`).
   - Transient runtime goal, continent posture, diplomatic reputation/cooldown, and Native ambush/grudge bookkeeping reside in `Viceroy::AI::AIBlackboard` (see [AI Engines & Diplomacy Specification](ai-engines-specification.md)).
