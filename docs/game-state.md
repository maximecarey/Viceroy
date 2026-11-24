# Game State Documentation

## Overview

The runtime `GameState` class represents the complete state of a running Colonization game. It mirrors the save file structure from `SaveGame.h` but is designed for runtime manipulation during gameplay.

> [!IMPORTANT]
> **Separation of Mutable State and Static Game Assets (Zero Hardcoding)**
> `GameState` stores **only mutable session state** (player possessions, colony structures present, unit locations, current cargo counts, diplomacy standings, fog of war).
> - All static game rules, unit combat statistics, movement points, terrain yields, building construction costs, tool requirements, market price drift tables, and text strings **must never be duplicated or hardcoded** in `GameState`.
> - Gameplay services query static parameters dynamically through `Colonize::GameData` and `Colonize::TextParser`.
> - See [Gameplay Mechanics, Epics & Stories](file:///Users/maxime/Projects/Viceroy/docs/gameplay-mechanics-epics-stories.md) for full architecture detailing the relationship between `GameState`, `GameData`, and Domain Simulation Services.
> - Palette/color ownership is handled by `ScreenManager` (`getColor(PaletteIndex)`) using indices from `PaletteConstants.h` and `VICEROY.PAL`.

The save file format and the runtime state are intentionally aligned so that:
- Loading a save file populates `GameState` directly
- Saving writes `GameState` back to the binary format
- Domain services mutate `GameState` while evaluating rules from `GameData`

## API Coverage Status

`GameState` now exposes both:

- Structural parity access for all mirrored save blocks (`Header`, `Players`, `Other`, `Nations`, `Units`, `Colonies`, `Tribes`, `IndianRelations`, `Stuff`, `Map`, `Tail`, `TradeRoutes`).
- Convenience helpers for frequently used gameplay fields (tax, boycott flags per cargo, recruit slots, liberty bells, expeditionary force, founding father ownership, nation relations, countdown timers, and viewport/active-unit map position).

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
// Map dimensions
constexpr int MAP_WIDTH = 58;           // Full map width including border
constexpr int MAP_HEIGHT = 72;          // Full map height including border
constexpr int MAP_VISIBLE_WIDTH = 56;   // Playable area width
constexpr int MAP_VISIBLE_HEIGHT = 70;  // Playable area height
constexpr int MAP_SIZE = 58 * 72;       // 4176 tiles

// Entity limits
constexpr int MAX_UNITS = 300;
constexpr int MAX_COLONIES = 100;
constexpr int MAX_TRIBES = 100;         // Indian villages
constexpr int MAX_TRADE_ROUTES = 12;

// Player counts
constexpr int NUM_NATIONS = 4;          // European powers
constexpr int NUM_INDIAN_NATIONS = 8;   // Native tribes
constexpr int NUM_FOUNDING_FATHERS = 25;
constexpr int NUM_CARGO_TYPES = 16;
```

---

## State Categories

### 1. Game Header / Global State

Core game progression and settings.

| Field | Type | Description |
|-------|------|-------------|
| `year` | uint16_t | Current game year (starts at 1492) |
| `autumn` | bool | Season: false = Spring, true = Autumn |
| `turn` | uint16_t | Turn counter |
| `difficulty` | Difficulty | Game difficulty (0-4) |
| `activeUnit` | uint16_t | Index of currently selected unit |
| `foundingFather[25]` | int8_t[] | Nation owning each father (-1 = unclaimed) |
| `nationRelation[4]` | int16_t[] | Diplomacy between European nations |
| `expeditionaryForce[4]` | uint16_t[] | King's expeditionary force: Regulars, Cavalry, Man-O-War, Artillery |
| `countdown[16]` | uint16_t[] | Various game timers |
| `events` | EventFlags | Woodcut events that have been shown |
| `unkb[2]` | uint8_t[] | Revolution flags and status byte (`unkb[0]` bitmask: Revolution active, Intervention, Victory/Defeat) |

#### Difficulty Enum

| Value | Name | Description |
|-------|------|-------------|
| 0 | Discoverer | Easiest |
| 1 | Explorer | |
| 2 | Conquistador | Medium |
| 3 | Governor | |
| 4 | Viceroy | Hardest |

#### GameOptions Bitfield

| Flag | Description |
|------|-------------|
| `tutorialHints` | Show tutorial hints |
| `waterColorCycling` | Animate water tiles (inverted MS-DOS polarity in `VICEROY.EXE:0x22f1b`, `0x22fb6`, `0x75a00`: `0 = enabled`, `1 = disabled`) |
| `combatAnalysis` | Show combat odds |
| `autosave` | Auto-save each turn |
| `endOfTurn` | End-of-turn pause prompt (`0 = auto-end after last movable unit` [default], `1 = pause and flash "End of Turn" in right sidebar`; `VICEROY.EXE:0x21d41`, `0x22eef`) |
| `fastPieceSlide` | Fast unit movement animation |
| `cheat` | Cheat mode enabled |
| `showForeignMoves` | Show other European moves |
| `showIndianMoves` | Show Indian moves |

#### ColonyReportOptions Bitfield

| Flag | Description |
|------|-------------|
| `labelsOnCargoAndTerrain` | Show labels on map |
| `labelsOnBuildings` | Show building labels |
| `reportNewCargosAvailable` | Report new cargo |
| `reportInefficientGovernment` | Report government issues |
| `reportToolsNeededForProduction` | Report tool shortages |
| `reportRawMaterialsShortages` | Report material shortages |
| `reportFoodShortages` | Report food issues |
| `reportWhenColonistsTrained` | Report training completion |
| `reportSonsOfLibertyMembership` | Report liberty status |
| `reportRebelMajorities` | Report rebel majority |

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

#### Revolution Status Flags (`unkb[0]`)

| Mask | Flag / Accessor | Description |
|:---:|---|---|
| `0x01` | `isRevolution()` / `setRevolution()` | Set when Declaration of Independence is declared. Closes European docks; begins War of Independence. |
| `0x02` | `isIndependenceSigned()` / `isForeignInterventionOccurred()` | Set when Declaration ceremony is signed or French alliance active. |
| `0x04` | `isInterventionConsidered()` | Set when post-declaration bells reach 75% of threshold, prompting royal concern alert `@CONSIDER`. |
| `0x10` | `isRevolutionVictory()` | Set when all colonies are liberated and all REF ground units are defeated (`@WINNING`). |
| `0x20` | `isRevolutionDefeat()` | Set when REF conquers all colonies, all ports, or $\ge 90\%$ population (`@LOSING1`..`@LOSING3`). |

---

### 2. Players (4 European Powers)

One `PlayerData` per nation, tracks identity and control.

| Field | Type | Size | Description |
|-------|------|------|-------------|
| `name` | char[] | 24 | Leader/player name |
| `country` | char[] | 24 | Country name (e.g., "England") |
| `control` | PlayerControl | 1 | Human (0), AI (1), or Withdrawn (2) |
| `foundedColonies` | uint8_t | 1 | Counter for colony naming |
| `diplomacy` | uint8_t | 1 | Diplomacy stance |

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
| `villagesBurned` | uint8_t | Indian villages destroyed |
| `artilleryCount` | uint16_t | Artillery penalty counter |
| `boycottBitmap` | uint16_t | 16-bit flags for boycotted goods |
| `gold` | uint32_t | Treasury amount |
| `crosses` | uint16_t | Accumulated crosses for immigration |
| `lastSeaLaneX`, `lastSeaLaneY` | uint8_t | Last High Seas departure coordinates (`NationData` offsets 50–51, `VICEROY.EXE [bx-0x7820]`), inherited by newly purchased ships in Europe |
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
| `moves` | uint8_t | Accumulated movement sub-points spent this turn ($0$ = fresh turn / unmoved; $S_{\text{max}} = \text{baseMovement} \times 3$; moves remaining = $\max(0, S_{\text{max}} - \text{moves})$) |
| `order` | UnitOrder | Current order |
| `holdsOccupied` | uint8_t | Cargo slots used (0-6 for ships) |
| `cargoItem[0-5]` | uint8_t (4 bits each) | Cargo type in each hold |
| `cargoHold[6]` | uint8_t[] | Quantity in each hold |
| `turnsWorked` | uint8_t | Turns spent on current task |
| `profession` | Profession | Innate profession (or treasure value × 100) |
| `transportChain` | TransportChain | Linked list (`prevUnitIdx`, `nextUnitIdx`, carrier flags) for units aboard transports |

#### Unit Orders (`NAMES.TXT @ORDERS` & `UnitActionSystem`)

| Order ID | Constant | Name | Hotkey | Description & State Transition |
| :---: | :--- | :--- | :---: | :--- |
| `0` | `kOrderNone` | **No Orders** | `-` | Unit is active and ready to receive commands |
| `1` | `kOrderSentry` | **Sentry** | `S` | Unit rests (or rides in a carrier transport), skipped in active unit cycling until awakened |
| `2` | `kOrderTradeRoute` | **Trade Route** | `T` | Wagon train or merchant ship follows an automated trade route |
| `3` | `kOrderGoTo` | **GoTo** | `G` | Unit follows an A* path toward target coordinates `(getGotoX(), getGotoY())` in `unk08[0..1]` |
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
- **Disembarkation**: Disembarkation unlinks the unit from the transport chain, decrements carrier `holdsOccupied`, resets unit order to `kOrderNone` (`0`), and exhausts remaining movement points ($S \leftarrow 0$).

#### Unit Location States

Units can exist in several location contexts:

| Location | Description | Position Values |
|----------|-------------|-----------------|
| **On Map** | Walking/sailing on the world map | `x`, `y` = map coordinates (0-57, 0-71) |
| **In Colony** | Working or garrisoned in a colony | `x`, `y` = colony coordinates |
| **On Transport** | Aboard a ship or wagon train | `x`, `y` = transport's coordinates, linked via `transportChain` |
| **Expected Soon in America** | Approaching American sea lanes (1 turn away; displayed in `Bound For`) | $x = y = 228 + \text{nation}$; transit turns in `unk05 >> 4` |
| **Bound for America** | Sailing westward across the Atlantic (2+ turns; displayed in `Bound For`) | $x = y = 232 + \text{nation}$; transit turns in `unk05 >> 4` |
| **In Europe (Harbor / Docks)** | Ships docked in Harbor Basin & non-naval units on Docks | $x = y = 236 + \text{nation}$ |
| **Expected Soon in Europe** | Approaching European harbor (1 turn away; displayed in `Expected Soon`) | $x = y = 240 + \text{nation}$; transit turns in `unk05 >> 4` |
| **Bound for Europe** | Sailing eastward across the Atlantic (2+ turns; displayed in `Expected Soon`) | $x = y = 244 + \text{nation}$; transit turns in `unk05 >> 4` |

*Note: In authentic MicroProse save files, European entity locations are encoded via $x = y = 228 + 4 \times \text{state} + \text{nation}$. Bits 4–6 of `unk05` (`(unk05 >> 4) & 0x07`) track remaining transit voyage turns; `unk08[0]` and `unk08[1]` store the ship's High Seas departure/return square (defaulting to `NationData::lastSeaLaneX` / `lastSeaLaneY` for newly purchased ships). Upon transatlantic completion in `TurnSystem::advanceTurn`, `MovementSystem::findHighSeasArrivalTile` returns the ship to that High Seas square or the nearest unblocked Sea Lane tile if an enemy occupies it.*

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

The `cargoItem[0-5]` and `cargoHold[6]` arrays track what's in each slot:
- For goods: `cargoItem[n]` = cargo type, `cargoHold[n]` = quantity (1-100)
- For units: Tracked via `transportChain` linked list, `holdsOccupied` counts slots used

##### Cargo Drag-and-Drop & Transfer Mechanics (`Colony::transferCargoToCarrier`)
- **Drag Source**: Warehouse bottom bar (16 cargo bins, `stock[0..15]`).
- **Drop Target**: Harbor dock area (docked ships, wagon trains, or pier cargo bay slots).
- **Hold Allocation & Capacity Rules**:
  - The carrier's capacity is determined dynamically from game data (or unit defaults: Wagon Train: 2, Caravel: 2, Merchantman: 4, Galleon: 6, Privateer: 2, Frigate: 4, Man-O-War: 6).
  - Embarked units (passengers) occupy holds (1 hold each, Treasure occupies 6).
  - If a carrier already holds a partially filled bay of the same commodity (`cargoHold[s] < 100`), additional stock is topped up into that bay up to the 100-unit cap.
  - If no matching partial bay exists and total holds used (`passengers + commodities`) is below capacity, a new empty bay slot is allocated.
  - Transfer amount is between 1 and 100 units (`std::min(colonyStock, remainingHoldCapacity)`).
  - Colony warehouse stock is debited by the exact transferred amount, and the carrier's `cargoItem`, `cargoHold`, and `holdsOccupied` are updated synchronously in `GameState`.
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
- `profession` field stores treasure value × 100 (e.g., 500 = 50,000 gold)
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
| `unk0[4]` | uint8_t[] | Settlement flags: `unk0[0]` encodes settlement building layout index (`196 (0xC4)` = Layout 0 [Isabella], `216 (0xD8)` = Layout 1 [Recife], `16 (0x10)` = Layout 2 [Trois-Rivières]) |
| `population` | uint8_t | Number of colonists |
| `occupation[32]` | uint8_t[] | Current job of each colonist slot (maps directly to Profession IDs, e.g. 9=Distiller, 10=Tobacconist, 11=Weaver, 12=FurTrader, 13=Carpenter, 14=Blacksmith, 15=Gunsmith, 16=Preacher, 17=Statesman, 18=Student, 19=Grass) |
| `profession[32]` | uint8_t[] | Innate profession of each colonist slot |
| `tiles[8]` | int8_t[] | Colonist index working each surrounding tile (-1 = none). Indexed in compass-axis order: 0:North, 1:East, 2:South, 3:West, 4:NorthWest, 5:NorthEast, 6:SouthEast, 7:SouthWest |
| `buildings` | BuildingFlags | What buildings exist |
| `customHouse` | CustomHouseFlags | Auto-export settings |
| `hammers` | uint16_t | Accumulated production hammers |
| `buildingInProduction` | uint8_t | Building or unit being constructed (0-41 = buildings, 42 = Wagon Train, 43 = Artillery, 44 = Caravel, 45 = Merchantman, 46 = Galleon, 47 = Privateer, 48 = Frigate, 255 = none) |
| `stock[16]` | int16_t[] | Cargo stockpiles (can be negative) |
| `rebelDividend` | uint32_t | Rebel sentiment numerator |
| `rebelDivisor` | uint32_t | Rebel sentiment denominator |
| `unk8[12]` | uint8_t[12] | School faculty slots: 3 slots of 4 bytes (`teacherIdx`, `studentIdx`, `turnsWorked`, `turnsRequired`) |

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

The 8 tiles surrounding a colony are indexed 0-7 (clockwise from north). `tiles[i]` contains the colonist slot index working that tile, or -1 if unworked.

#### Education Slots (`unk8[12]`)

Educational pairings are tracked in 3 slots of 4 bytes:
- `Slot 0`: Bytes 0-3 (`teacherIdx`, `studentIdx`, `turnsWorked`, `turnsRequired`)
- `Slot 1`: Bytes 4-7 (`teacherIdx`, `studentIdx`, `turnsWorked`, `turnsRequired`)
- `Slot 2`: Bytes 8-11 (`teacherIdx`, `studentIdx`, `turnsWorked`, `turnsRequired`)
Available slots depend on institution tier: Schoolhouse (1 slot), College (2 slots), University (3 slots).

#### Settlement Building Layouts

The settlement screen lot displays buildings and natural scenery according to 5 authentic spatial layout variants determined by `unk0[0]` and settlement name:
- **Layout 0 (`unk0[0] == 196`)**: Default layout (e.g. Isabella). Town Hall at `{87, 12}`, Carpenters Shop at `{15, 103}`, Weavers House at `{67, 55}`, Tobacconists House at `{56, 14}`, Stables at `{68, 97}`.
- **Layout 1 (`unk0[0] == 216`)**: Recife layout. Town Hall at `{66, 87}`, Carpenters Shop at `{10, 76}`, Blacksmiths House at `{96, 53}`, dense trees at top-center `{87, 11}`.
- **Layout 2 (`unk0[0] == 16`)**: Trois-Rivières layout. Town Hall at `{66, 87}`, Stables at `{10, 76}`, Carpenters Shop at `{128, 53}`, Blacksmiths House at `{56, 13}`, Tobacconists House at `{173, 18}`, Fur Traders House at `{8, 41}`, Weavers House at `{37, 45}`, Rum Distillers at `{145, 15}`, Fortification at `{123, 106}`, Docks at `{123, 55}`. Natural scenery: Sprite 43 (Rolling hills) at `{6, 14}` and `{15, 102}`, Sprite 42 (Dense trees) at `{87, 11}`, Sprite 44 (Tree clusters) at `{67, 54}` and `{96, 53}`.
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
| `lastCargoBought` | int8_t | Last cargo type bought (-1 = none) |
| `lastCargoSold` | int8_t | Last cargo type sold (-1 = none) |
| `panic` | uint8_t | Panic level |
| `populationLoss` | uint8_t | Deaths this turn |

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
| `artillery` | Artillery has been nearby |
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
| `stock[16]` | int16_t[] | Trading stock per cargo (can be negative) |
| `meeting[4]` | MeetingStatus[] | Met each European nation |
| `aggr[4]` | AggressionLevel[] | Aggression toward each nation |

---

### 8. Map (58 × 72 × 4 layers)

The map consists of 4 layers of tile data.

#### Map Layers

| Layer | Purpose |
|-------|---------|
| 0 | Base terrain + forest + water + physical features |
| 1 | Tile flags & improvements (`0x01` unit present, `0x02` settlement present, `0x04` depleted prime resource, `0x08` road, `0x10` settlement radius/claimed land, `0x40` plowed field/mine, `0x80` Pacific Ocean) |
| 2 | Regional territory & Indian tribal ownership zone ID (`(l2 >> 4) & 0x0F`: 0–3 European, 4–11 Indian, 15 Wilderness) |
| 3 | Fog of War / Exploration bitmask per nation (Upper nibble: European powers via `0x10 << playerNation`: Bit 4: English, Bit 5: French, Bit 6: Spanish, Bit 7: Dutch; Lower nibble: Native American trail/exploration) |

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

#### Tail Data & Dynamic Map Generation (`TailData`)

`TailData` is a 614-byte block situated immediately after `MapData` (16,704 bytes) and preceding optional `TradeRouteData`. In original MS-DOS `VICEROY.EXE`, it is loaded into DGROUP at offset `0x8AC6..0x8D2B`.

| Field | Type | Offset | Size | Description |
| :--- | :--- | :--- | :--- | :--- |
| `mapTileBitmask` | `uint8_t[522]` | `0x000` | 522 B | **Global Map Tile Bitmask (4,176 bits)**: Exactly $58 \times 72 = 4,176$ bits (1 bit per tile). Initialized at world generation (~1,662 bits set) and acts as the naval Atlantic High Seas boundary mask (tiles where ships can execute `ORDERS.TXT @SAILTOEUROPE`) as well as a precomputed pathfinding connectivity mask. |
| `reservedPadding` | `uint8_t[19]` | `0x20A` | 19 B | **Reserved / Alignment Padding**: Unused zero bytes across standard save games. |
| `sessionCounters` | `uint8_t[9]` | `0x21D` | 9 B | **Session & Discovery State Counters**: 16-bit and 8-bit counters tracking global discovery milestones, turns elapsed since key events, and metrics fed into the Final Victory Score calculation. |
| `tribeTrackers` | `uint16_t[12]` | `0x226` | 24 B | **Native Tribe Relations & Alarm Trackers**: 16-bit word array tracking tribal tensions and accumulated barter volume across native nations: indices `0..7` map to Inca (`0`), Aztec (`1`), Maya (`2`), Cherokee (`3`), Iroquois (`4`), Sioux (`5`), Apache (`6`), Tupi (`7`). |
| `commodityTradeAccumulators` | `uint16_t[15]` | `0x23E` | 30 B | **Commodity Market & Price Drift Accumulators**: 16-bit trade volume accumulators for each of the 15 European trade commodities (Cargo 1 Sugar through Cargo 15 Muskets, omitting Cargo 0 Food). Governs price drops and rises when trade volume crosses $V_{\text{threshold}}$. |
| `engineFlags` | `uint8_t[4]` | `0x25C` | 4 B | **Engine State & Rules Configuration**: Engine state flags (`0x25C` state, `0x25D` constant `0xBF`, `0x25E` difficulty modifier, `0x25F` constant `0x72`). |
| `seedBase` | `uint32_t` | `0x260` | 4 B | **PRNG Seed Base**: Master 32-bit unsigned seed for procedural colony building lot permutations (`s = seedBase + (colony.y << 8) + colony.x`). |
| `mapFeatureSeed` | `uint8_t` | `0x264` | 1 B | **Natural Resource & Lost City Rumors Seed**: Master seed for procedural $8 \times 8$ grid feature placement: `prime_offset = mapFeatureSeed & 0x0F`, `lcr_offset = (mapFeatureSeed >> 4) & 0x0F` (with fallback to `mapTileBitmask[0x6C]` if 0). |
| `checksum` | `uint8_t` | `0x265` | 1 B | **Checksum / Trailing State Byte**. |

##### Commodity Trade Accumulators Index Mapping (`0x23E..0x25B`)
| Index | Cargo Type | Initial Value | Description |
| :--- | :--- | :--- | :--- |
| `[0]` | Sugar (`1`) | ~12–37,577 | European net volume accumulator for Sugar |
| `[1]` | Tobacco (`2`) | ~1–72 | European net volume accumulator for Tobacco |
| `[2]` | Cotton (`3`) | ~3–229 | European net volume accumulator for Cotton |
| `[3]` | Furs (`4`) | ~3–41 | European net volume accumulator for Furs |
| `[4]` | Lumber (`5`) | ~2–134 | European net volume accumulator for Lumber |
| `[5]` | Ore (`6`) | ~1–167 | European net volume accumulator for Ore |
| `[6]` | Silver (`7`) | ~1–80 | European net volume accumulator for Silver |
| `[7]` | Horses (`8`) | ~1–12 | European net volume accumulator for Horses |
| `[8]` | Rum (`9`) | ~1–253 | European net volume accumulator for Rum |
| `[9]` | Cigars (`10`) | ~2–56 | European net volume accumulator for Cigars |
| `[10]` | Cloth (`11`) | ~1–17 | European net volume accumulator for Cloth |
| `[11]` | Coats (`12`) | ~1–83 | European net volume accumulator for Coats |
| `[12]` | Trade Goods (`13`) | ~1–39 | European net volume accumulator for Trade Goods |
| `[13]` | Tools (`14`) | ~1–71 | European net volume accumulator for Tools |
| `[14]` | Muskets (`15`) | ~0–80 | European net volume accumulator for Muskets |

*(Note: Cargo 0 / Food is not tradeable in European ports and has no accumulator slot).*

##### Native Tribe Trackers Index Mapping (`0x226..0x23D`)
| Index | Native Tribe | Starting Value | Late Game Value | Role |
| :--- | :--- | :--- | :--- | :--- |
| `[0]` | Inca | 3 | ~3,335 | Global tension, alarm, and barter transaction tracker |
| `[1]` | Aztec | 9 | ~8,452 | Global tension, alarm, and barter transaction tracker |
| `[2]` | Maya | 3 | ~6,400 | Global tension, alarm, and barter transaction tracker |
| `[3]` | Cherokee | 3 | ~0–500 | Global tension, alarm, and barter transaction tracker |
| `[4]` | Iroquois | 2 | ~0–500 | Global tension, alarm, and barter transaction tracker |
| `[5]` | Sioux | 2 | ~0–500 | Global tension, alarm, and barter transaction tracker |
| `[6]` | Apache | 2 | ~0–500 | Global tension, alarm, and barter transaction tracker |
| `[7]` | Tupi | 3 | ~0–500 | Global tension, alarm, and barter transaction tracker |
| `[8..11]` | Auxiliary / Unused | 0–2 | 0 | Reserved nation / auxiliary tracking words |

##### Dynamic Feature Placement Formula
Natural resources and Lost City Rumors are not stored statically in the tile map layers. They are calculated dynamically using `TailData::mapFeatureSeed` (`0x264`):
- `prime_offset = mapFeatureSeed & 0x0F`
- `lcr_offset = (mapFeatureSeed >> 4) & 0x0F`

Placement formula per $8 \times 8$ tile block:
$$\text{blockIndex} = \lfloor x / 8 \rfloor + \lfloor y / 8 \rfloor \times \lceil \text{MAP\_WIDTH} / 8 \rceil$$
- **Lost City Rumor**: Unforested land where $((x \pmod 8) + (y \pmod 8) \times 8) == (17 \times \text{blockIndex} + \text{lcr\_offset}) \pmod{64}$
- **Prime Resource**: $(( (x + (\text{isForest} ? 4 : 0)) \pmod 8) + (y \pmod 8) \times 8) == (17 \times \text{blockIndex} + \text{prime\_offset}) \pmod{64}$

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
| `zoomLevel` | uint8_t | Map zoom: 0=15×12, 1=30×24, 2=60×48, 3=120×96 |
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
| 22 | Jesuit Missionary | Native conversion |
| 23 | Seasoned Scout | Exploration |
| 24 | Veteran Dragoon | Mounted combat |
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
        const std::string& leaderName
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
    const Colonize::MapData& getMapData() const;
    Colonize::MapData& getMapData();
    Colonize::MapTile getTile(int layer, int x, int y) const;
    void setTile(int layer, int x, int y, Colonize::MapTile tile);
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
    uint32_t _maxColonies = 100;
    uint32_t _maxUnits = 300;
    bool _pendingNewWorldDiscovery = false;
};
```

---

## New Game Initialization

When `createNewGame()` is called:

1. **Header**
   - Year: 1492
   - Season: Spring (autumn = false)
   - Turn: 0
   - Difficulty: As specified
   - All founding fathers: -1 (unclaimed)
   - All events: Not shown
   - Expeditionary force: Based on difficulty

2. **Players**
   - Player 0: Human, specified nation and name
   - Players 1-3: AI, other nations, default leader names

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
