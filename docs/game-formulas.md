# Sid Meier's Colonization (1994) — Complete Game Formulas & Engine Rules Reference

This document provides the definitive mathematical formulas, algorithms, threshold curves, and numerical rules required to faithfully re-implement the original *Colonization* (1994) game engine in **Viceroy**.

> [!IMPORTANT]
> **Data-Driven Implementation Policy:**
> While this reference document details the canonical engine formulas, all input coefficients (base terrain yields, building costs, unit movement and combat ratings, commodity pricing, leader traits) **must be queried dynamically at runtime from original game assets (`NAMES.TXT`, `GAME.TXT`, `PEDIA.TXT`) via [`Colonize::GameData`](../src/colonize/include/colonize/GameData.h)**. Never hardcode these values into C++ logic.
> For the actionable work breakdown and user stories, see [Gameplay Mechanics: Epics & User Stories](gameplay-mechanics-epics-stories.md).

---

## Table of Contents

1. [Turn & Calendar Mechanics](#1-turn--calendar-mechanics)
2. [Colony Food, Growth & Starvation](#2-colony-food-growth--starvation)
3. [Tile Resource Yields & Improvements](#3-tile-resource-yields--improvements)
4. [Manufacturing & Production Efficiency](#4-manufacturing--production-efficiency)
5. [Sons of Liberty (SoL) & Tory Sentiment](#5-sons-of-liberty-sol--tory-sentiment)
6. [Crosses, Religious Freedom & Immigration](#6-crosses-religious-freedom--immigration)
7. [Education & Specialty Training](#7-education--specialty-training)
8. [Continental Congress & Founding Fathers](#8-continental-congress--founding-fathers)
9. [European Economy, Pricing & Taxes](#9-european-economy-pricing--taxes)
10. [Unit Movement & Pathfinding Rules](#10-unit-movement--pathfinding-rules)
11. [Combat Resolution & Loss Hierarchy](#11-combat-resolution--loss-hierarchy)
12. [Native American Tribes, Alarm & Missions](#12-native-american-tribes-alarm--missions)
13. [War of Independence & Expeditionary Forces](#13-war-of-independence--expeditionary-forces)
14. [Final Victory Score & Rating](#14-final-victory-score--rating)
15. [Artificial Intelligence (AI) Formulas & Decision Engines](#15-artificial-intelligence-ai-formulas--decision-engines)
    - Faction execution order & AI move visibility (`VICEROY.EXE:0x03f15a..0x03f2aa`, `0x007156`, `0x006ec0`, `0x00bdf0`): Native tribes `0..7` then European AI `0..3` then REF; a move `(from, to)` is observed only when Cheat → Reveal Map is active, either endpoint is within Chebyshev distance $\le 1$ of a human colony or on-map non-REF human unit (classic MS-DOS default), or within the configurable `foreign_move_sight_radius` gameplay option (`1..12` tiles) when at least one endpoint is explored under Fog of War (Layer 3 exploration alone never makes distant AI moves visible; combat bypasses `showIndianMoves`/`showForeignMoves`; non-combat respects them; viewport recenters only outside a 2-tile inner margin).
16. [Music & Audio Track Selection Algorithm](#16-music--audio-track-selection-algorithm)
17. [Water Color Cycling (`CYCLE.DAT`)](#17-water-color-cycling-cycledat)

---

## 1. Turn & Calendar Mechanics

The game starts in **1492** and advances according to a two-phase calendar system:

```
[Phase 1: 1492 – 1600] -> 1 year per turn (108 turns)
[Phase 2: 1600 – 1850] -> 2 turns per year (Spring and Autumn)
```

### Calendar Formula
Given turn number $T \ge 0$:
- If $T \le 108$:
  $$\text{Year} = 1492 + T$$
  $$\text{Season} = \text{Annual}$$
- If $T > 108$:
  $$\Delta = T - 108$$
  $$\text{Year} = 1600 + \left\lfloor \frac{\Delta}{2} \right\rfloor$$
  $$\text{Season} = \begin{cases} \text{Autumn}, & \text{if } \Delta \pmod 2 = 1 \\ \text{Spring}, & \text{if } \Delta \pmod 2 = 0 \end{cases}$$

*(Turn $108$ is `1600 Annual`, Turn $109$ is `1600 Autumn`, Turn $110$ is `1601 Spring`, matching `TurnSystem::advanceCalendar`.)*

### End-Game Limits
- Normal Game Limit: **1800** (Turn 508 Spring, `@RETIRING`)
- Hard Cutoff / Extension Limit: **1850** (Turn 608 Spring, `@RETIRING2`)
- Upon reaching the 1800 / 1850 limit, the 3-screen scoring sequence (`ScoreScreen` → `RankScreen` → `HallOfFameScreen`) runs, followed by `@SCORED` offering `"That's all."` (return to Main Menu) or `"Keep playing anyway."` (continue playing without re-triggering time-limit retirement; tracked via `GameState::isRetirementScored()` / `SaveGameHeader::revolutionFlags` bit 6).

---

## 2. Colony Food, Growth & Starvation

Each colonist in a colony (working on tiles, inside buildings, or stationed as garrison inside the colony stockade) consumes food each turn.

### Food Consumption & Horse Breeding
$$\text{Food Required} = 2 \times \text{Colony Population}$$
$$\text{Food Surplus} = \max(0, \text{Gross Food Produced} - \text{Food Required})$$

### Horse Breeding Formula & Pasture Capacity
Colonies with at least $2$ horses in stock automatically breed additional horses each turn if food surplus is available:
$$\text{Divisor} = \begin{cases} 25 & \text{if Stables constructed (colony.buildings.stables > 0)} \\ 50 & \text{otherwise (pasture base)} \end{cases}$$
$$\text{Horse Capacity} = \left\lceil \frac{\text{Stored Horses}}{\text{Divisor}} \right\rceil \times 2 = \left\lfloor \frac{\text{Stored Horses} + \text{Divisor} - 1}{\text{Divisor}} \right\rfloor \times 2$$
$$\text{Food Surplus} = \max(0, \text{Gross Food Produced} - 2 \times \text{Colony Population})$$
$$\text{Horses Bred} = \min\left(\text{Horse Capacity}, \left\lfloor \frac{\text{Food Surplus} + 1}{2} \right\rfloor, \max(0, \text{Warehouse Capacity} - \text{Stored Horses})\right)$$

Each bred horse consumes food from the turn surplus according to the turn resolution engine:
$$\text{Net Food Surplus} = \text{Gross Food Produced} - \text{Total Consumed Food}$$
$$\text{Total Consumed Food} = \text{Food Required} + \text{Horses Bred}$$

In the colony screen food/bottom-left summary row ($y = 163$, $x = 3..116$, `totalAvailable = 114`), consumed food draws Corn (`Sprite 22`) before Fish (`Sprite 57`) (`consumedCorn = min(totalCorn, consumedFood)`, `consumedFish = consumedFood - consumedCorn`), followed by either missing food (`missingFood` Corn icons with `Sprite 55` Red X) or surplus Corn/Fish, plus Church Crosses (`Sprite 56`) and Town Hall Bells (`Sprite 62`) when present.

### Resource Production Tab (Tab 0: $x = 215..302, y = 130..175$)
The bottom-right production tab displays the per-turn resource flow and deficits across three rows, each starting at $x = 215$ within an available span of $87\text{ px}$ ($302 - 215$):
- **Row 1 ($y = 136$): Raw Crops & Minerals (Sugar, Tobacco, Cotton, Furs, Ore, Silver)**:
  - Compares gross outdoor turn production (`prod`) against indoor workshop raw demand (`rawNeeded`). For normal workshops, `rawNeeded = workshopCap`; for an Iron Works (`blacksmithsHouse >= 4`), `rawNeeded = ceil(workshopCap * 2 / 3)` (`(workshopCap * 2 + 2) / 3`) to reflect the 2-Ore-to-3-Tools ratio.
  - Outdoor production (`prod`) is rendered first, followed contiguously (`noGapAfter`, advancing at a $3\text{px}$ step from the last normal icon) by any raw deficit (`deficit = max(0, rawNeeded - prod)`) with Sprite 55 (authentic Red X overlay) and red number badge text (`PaletteIndex::DeficitRed`, Index 112).
- **Row 2 ($y = 150$): Horses & Manufactured Goods (Horses, Rum, Cigars, Cloth, Coats, Tools, Muskets)**:
  - **Horses**: Compares dynamic breeding pasture capacity (`horseCap`) against actual breeding (`bred`). Unbred capacity slots (`horseDeficit = max(0, horseCap - bred)`) are rendered first with Sprite 55 (Red X) overlay and red badge text, followed contiguously (`noGapAfter`, $3\text{px}$ step) by bred horses (`bred`, with count badge suppressed when `horseDeficit > 0` so no `"1"` badge collides with adjacent manufactured goods).
  - **Manufactured Goods**: Compares `workshopCap` against `maxOutput` from `availableRaw = tileProd[raw] + stock[raw]` (plus `toolsProduced` when resolving Armory/Muskets; Iron Works computes `maxOutput = floor(availableRaw * 3 / 2)`). Actual production (`prod = min(workshopCap, maxOutput)`) is rendered first, followed contiguously (`noGapAfter`) by any deficit (`deficit = max(0, workshopCap - prod)`) with Sprite 55 (Red X) overlay.
- **Row 3 ($y = 164$): Heavy Goods & Construction (Lumber & Hammers)**:
  - **Lumber & Hammers**: Compares carpenter capacity against outdoor lumber harvest. Consumed lumber, deficit lumber with Red X (Sprite 55), surplus lumber, and constructed hammers are displayed sequentially.
  - **Dynamic Horizontal Spacing**: Horizontal layout begins at $x = 215$ within an available span of $87\text{ px}$ ($x = 215..302$). Groups utilize a base gap of $4\text{ px}$. When positive slack exists between lumber and hammers, extra space expands that gap up to $+4\text{ px}$ ($4..8\text{ px}$). When horizontal space is constrained, groups scale down proportionally to fit the available bounds.
- **Number Mode Toggle**: Number mode (`'n'`) superimposes solid black count badges directly over the resource icons without shifting or indenting icons. When an item has a deficit (`overlaySpriteIdx == 55`), the badge number is rendered in bright red (`PaletteIndex::DeficitRed`).

### Net Food Balance
$$\Delta \text{Food} = \text{Gross Food Produced} - \text{Total Consumed Food}$$

### Growth & Starvation Rules
1. **Growth:**
   - Food accumulates in the colony warehouse.
   - When $\text{Warehouse Food} \ge 200$ (evaluated at turn start in `TurnSystem`):
     - Warehouse Food decreases by $200$: $\text{Food} \leftarrow \text{Food} - 200$.
     - A new `Free Colonist` unit (`type = 0`) is spawned on the map at the colony tile `(col.x, col.y)` with full movement allowance (`unit.moves = 0`).
     - A turn notification alert (`@NEWCOLONIST`) is enqueued, presenting the Religious Advisor portrait (`MSS4.SS`) and dialog message: *"Population increase in %STRING0. New colonist now available."*
     - Upon dismissing or activating the alert dialog, the player is automatically transitioned into the `ColonyScreen` for that colony.
     - The newly born colonist is positioned outside at the fort/fence opening (the gate), with `_activeUnitType = ActiveUnitType::MilitaryUnit`, `_focusTarget = FocusTarget::SettlementSentry`, and highlighted by a blinking green selection border, waiting to be dragged and assigned to an indoor building or outdoor resource tile.
2. **Starvation:**
   - If $\Delta \text{Food} < 0$ and $\text{Warehouse Food} < |\Delta \text{Food}|$:
     - A colonist is permanently lost due to famine (`STARVE1`, `STARVE2`).
     - Warehouse food resets to $0$.

### Warehouse Storage Capacities, Spoilage & Carrier Transfers
1. **Storage Capacity Limits (`Colony::getWarehouseCapacity`):**
   - Base capacity (no warehouse): $100$ tons per commodity.
   - Warehouse (`buildings.warehouse == 1`): $200$ tons per commodity.
   - Warehouse Expansion (`buildings.warehouse >= 2`, i.e., cumulative bitmask `3` or `warehouseLevel >= 2`): $300$ tons per commodity.
2. **Turn Spoilage (`TurnSystem`):**
   - Food (`item == 0`) is explicitly exempt from warehouse capacity spoilage (accumulates up to 200 for natural population growth).
   - At turn start, non-food commodities ($1..15$) exceeding storage capacity are clamped to current capacity.
   - Triggers advisor notification: `@SPOIL1` (when warehouse is absent or level 1) or `@SPOIL3` (when warehouse expansion is present).
3. **Carrier Cargo Transfers & Warehouse Capacity Check (`ColonyScreen`):**
   - Unloading a cargo hold into colony warehouse checks: $\text{Current Stock} + \text{Unload Amount} > \text{Capacity}$.
   - Food is exempt from warehouse capacity warning checks.
   - For non-food commodities, triggers `@WAREHOUSEFULL` confirmation dialog with Colony Advisor portrait (`MSS5.SS`):
     - Option 0 (*"Never mind."*): Cancels unloading.
     - Option 1 (*"Unload the %STRING1 anyway."*): Completes unload despite exceeding capacity.
4. **Colony Screen Keyboard Shortcuts & Dialog Actions:**
   - `M`: Toggle view mode (cycles through Tab 0: Resource Output, Tab 1: Units Present, Tab 2: Building Production).
   - `L`: Load up to $100$ tons of the most valuable cargo in the colony onto the selected docked carrier (prioritized by European price via `GameState::getEuroPrice`, excluding military defense goods: Horses [8], Tools [14], Muskets [15]).
   - `U`: Unload all cargo holds from the selected carrier into the colony warehouse.
   - `[=]`: Load up to $100$ tons of the selected warehouse cargo bin into the carrier.
   - `[+]` / `[Shift+=]`: Prompt `@HOWMUCH1` partial load dialog (`How much %STRING0 should be loaded onto %STRING1 (0-%NUMBER0)`).
   - `[-]`: Unload the selected cargo hold into the colony warehouse.
   - `[_]` / `[Shift+-]`: Prompt `@HOWMUCH2` partial unload dialog (`How much %STRING0 should be unloaded from %STRING1 to %STRING2 (0-%NUMBER0)`).

---

## 3. Tile Resource Yields & Improvements

### Base Tile Output Formula (`CODE_22:05d9:18c0`)
For raw materials gathered on an adjacent map tile (Food, Sugar, Tobacco, Cotton, Furs, Lumber, Ore, Silver), `Colony::calculatePotentialWorkedTileYield` follows the exact MS-DOS evaluation order:

1. **Terrain Base & Coastal Water Modifier:** Start from `NAMES.TXT` terrain yield (`0` base terminates early). On ocean/sea lane fishing (`job == 8`), adjust Base ($3$) by the number of water tiles among the $8$ neighbors: $8$ water neighbors ($0$ land) $\to -2$ ($1$ Fish), $6\text{–}7$ water neighbors ($1\text{–}2$ land) $\to -1$ ($2$ Fish), $0\text{–}5$ water neighbors ($3+$ land) $\to +1$ ($4$ Fish).
2. **Positive SoL Bonus & Specialist Multiplier:**
   - If $\text{yield} > 0$ and $\text{solMod} > 0$ ($+1$ for $\text{SoL} \ge 50\%$, $+2$ for $\text{SoL} = 100\%$), add $\text{solMod}$ *before* specialist scaling.
   - If the colonist is the matching Expert Specialist (`citizenProfession == job`) and $\text{yield} > 0$:
     - Food jobs (`job == 0` Farmer, `job == 8` Fisherman): add $+(2 + \max(0, \text{solMod}))$.
     - Non-food outdoor jobs (`1..7`): double yield ($\times 2$).
3. **Prime Resource Bonus & Silver Exhaustion:** Add `primeBonus` ($\times 2$ if negative multiplier resource like Mineral Deposits/Prime Silver, or $+\text{pb}$ doubled for Expert; Fishery resource `resIdx == 7` adds $+3$, becoming $+6$ for Expert Fisherman). Exhausted silver mines clamp non-expert/non-road output.
4. **Lumberjack Forest Doubling:** For Lumberjack (`job == 5`), double yield ($\times 2$).
5. **Improvement & River Bonuses (`mult`):** Using $\text{mult} = 2$ if Lumberjack (`job == 5`) or non-food Expert (`isExpert && !isFoodJob`), else $\text{mult} = 1$ (skipped on exhausted silver):
   - **Road** (`layer1 & 0x0A`) for `job` in `4..7` (Furs, Lumber, Ore, Silver): $+\text{mult}$.
   - **Plow** (`layer1 & 0x40`) for `job <= 3` (Food, Sugar, Tobacco, Cotton): $+\text{mult}$.
   - **River** (`layer0 & 0x40`) on non-water (`job != 8`): $+\text{mult}$ (doubled to $+2 \times \text{mult}$ on Major River `layer0 & 0x80` when no other improvement bonus has already been added).
6. **Docks Gate, Henry Hudson, Difficulty, Convert & Tory Penalty:**
   - Ocean/water tiles (`job == 8`) yield $0$ if Docks are unbuilt (unless Expert Fisherman).
   - **Henry Hudson:** Doubles Furs (`job == 4`, $\times 2$).
   - **Discoverer Harvest Bonus (`difficulty == 0`):** $+1$ when $\text{yield} > 0$ strictly for plowed food farming (`job == 0` and `layer1 & 0x40 != 0`). Cash crops (Sugar, Tobacco, Cotton), Furs, Industrial jobs (Lumber `5`, Ore `6`, Silver `7`), and Ocean Fish (`8`) do not receive this bonus.
   - **Native Convert (`profession == 27`):** $+1$ when $\text{yield} > 0$ for `job <= 4 || job >= 8`.
   - **Tory Inefficiency (`solMod < 0`):** Subtracted at the end for $\text{job} \ne 0$ (Land Farmers exempt), clamped $\ge 0$.

### Colony Center Tile Yield Formulas
When a settlement is founded, the colony center square clears underlying forests/jungles and provides sustenance and native resources:
1. **Primary Resource (Food):**
   $$\text{Food Yield} = \max(3, \text{UnforestedFarmerYield}) + \text{River Bonus} + \text{Prime Bonus} + \text{SoL Bonus} - \text{Tory Penalty}$$
   - On hills or mountains, base sustenance food is $2$.
   - On arable unforested land, base sustenance is at least $3$ (or $4$ on Plains / Savannah / Marsh).
   - River adds $+1$ (minor) or $+2$ (major).
   - If the tile has an agricultural prime resource (Oasis or Wheat), it boosts food yield to the resource bonus value ($\ge 4$).
   - Sons of Liberty modifier: $+1$ if $\text{SoL} \ge 50\%$, $+2$ if $\text{SoL} = 100\%$. Tory penalty subtracts if $\text{SoL} < 50\%$ on colonies with population $> 4$. Minimum yield is $1$.
2. **Secondary Resource (Cash Crop / Mineral):**
   - **Prime Resource Priority:** If the underlying tile has a commodity prime resource (e.g. Minerals $\text{IronOre} = 95$, Prime Cotton, Prime Tobacco, Prime Sugar, Fur/Beaver, Silver Deposit), the prime resource dictates the secondary cargo and base yield ($4$ for Minerals, $6$ for Cotton/Tobacco, $7$ for Sugar).
   - **Forested Fallback:** If no prime commodity is present and the tile was originally forested, the secondary crop is `Furs`, with base yield from the forested terrain table (`NAMES.TXT @FORESTED` column 5 fur trapper, e.g. $3$ for Boreal, $2$ for Conifer).
   - **Unforested Fallback:** If unforested with no prime commodity, secondary cargo is determined by native gathering yield (`NAMES.TXT @UNFORESTED`, e.g. Ore on Swamp/Marsh, Sugar on Savannah).
   - **SoL Modifier:** $+1$ if $\text{SoL} \ge 50\%$, $+2$ if $\text{SoL} = 100\%$. Secondary gathering on the colony square is not penalized by Tory sentiment.

### Authentic Surrounding Tile Index Mapping
In DOS Colonization (`VICEROY.EXE` offset `0x1D8D0` + `0xC8` / `0xDE`), the 8 tiles surrounding a colony (`colony.tiles[0..7]`) are indexed in compass-axis order:
- `Index 0`: North `(0, -1)`
- `Index 1`: East `(1, 0)`
- `Index 2`: South `(0, 1)`
- `Index 3`: West `(-1, 0)`
- `Index 4`: NorthWest `(-1, -1)`
- `Index 5`: NorthEast `(1, -1)`
- `Index 6`: SouthEast `(1, 1)`
- `Index 7`: SouthWest `(-1, 1)`

### Colony Mini-Map Worked Tile & Worker Visual Layout
On the $3 \times 3$ mini-map ($x = 224..295, y = 32..103$):
- **Worked Tiles Yield Badges & Spacing (`drawDosResourceIcons`):**
  - Renders icons using `availableWidth = 24` and `centerWidth = (yieldCount <= 2) ? 24 : 16` (shifting/halving `numIcons = max(1, count >> shift)` only when overflowing `availableSpan = 24 - spriteW`, matching `RenderUtils::computeDosResourceIconLayout`).
  - Worked map tiles automatically display their count badges when `showSurroundingNumbers` is enabled or when compressed/compacted.
- **Worker Sprite Placement:**
  - Colonists assigned to worked tiles (Free Colonists, Specialists, Native Converts) stand on the right half of the tile at $\text{workerX} = (\text{dy} == -1 ? \text{px} + 13 : \text{px} + 14)$ and $\text{workerY} = \text{py} + 6$ with a 2px drop shadow, grounding feet at $\text{py} + 21$ inside the tile boundary and drawn *after* (above) the resource icons.
- **Grass Standing Colonists Compaction (`ColonyMiddleSectionWidget` / `ColonyScreen`):**
  - Colonists standing on the grass strip ($x \approx 5..119$) space dynamically by $\text{citizenStep} = \operatorname{clamp}(\lfloor 108 / (\text{popCount} - 1) \rfloor, 2, 8)$ when $\text{popCount} > 1$ (default `8` when `1`), matching both rendering and reverse-order click/drop hit-testing up to `popCount <= 32`.

### Colonist Profession Selection Menu Formulas & Yields
When clicking on a colonist in the colony view (on grass, on a surrounding mini-map tile, or inside a building), the profession selection dialog opens:
- **Title Format:** `Select a Profession for <ExpertPluralTitle> (<CurrentOccupationName>):` (e.g., `Select a Profession for Free Colonists (Silver Miner):`, dynamically populated from `NAMES.TXT @JOB` and `LABELS.TXT @CTITLE`).
- **Outdoor Gathering Professions (0..8):**
  - Right-aligned text: `X/Y CargoName`
  - $X$: Production that this colonist would extract on their *current* tile ($0$ if colonist is currently stationed indoors or on grass).
  - $Y$: Maximum potential yield of this commodity across all 8 surrounding tiles in the colony radius:
    $$Y = \max_{t \in 0..7} \text{TileYield}(t, \text{job}, \text{profession})$$
  - Water tiles require a Dock (or an Expert Fisherman) to be workable.
  - Fisherman yields display the Fish icon (`SpriteIndex::Production::Fish = 57`), not raw Corn (`Cargo::Food = 22`).
- **Built Indoor Professions (9..18):**
  - Only built buildings are listed (e.g., Distiller, Tobacconist, Weaver, Fur Trader, Carpenter, Blacksmith, Statesman, Preacher, Gunsmith, Teacher).
  - Right-aligned text: `<Capacity> <CargoName>` (e.g., `3 Hammers`, `3 Rum`, `3 Liberty Bells`).
- **Footer Option:** `(More)` on left with `(F1 for Help)` on right in gold text (`PaletteIndex::GoldEmphasis`), cycling to page 2 for additional built buildings or field conversions.
- **Assignment & Switching:**
  - Selecting an outdoor raw resource profession: if the colonist was on a map tile, they stay on that same tile and switch production; if indoors or on grass, they move to the best available unworked tile (highest $Y$).
  - Selecting an indoor profession: colonist unassigns from their outdoor tile and moves into the building.
  - Dialog dismisses without changes if the user presses Escape or clicks outside the dialog boundary.

### Barrier / Stockade Profession & Equipping Dialog
When dragging an internal colonist from the settlement workforce to the barrier/stockade/gate area:
- **Title Format:** `Select a Profession for <ExpertPluralTitle> (<CurrentOccupationName>):` (taken dynamically from `LABELS.TXT @CTITLE` line 8 and `NAMES.TXT @JOB`).
- **Options List:**
  1. `<CurrentOccupationName>`: Selected by default; colonist stays at current assignment in colony.
  2. `Colonist`: Releases the colonist to the map outside the settlement at `(colony.x, colony.y)` as an active unarmed colonist (`moves = 0`, `order = 0`).
  3. `Pioneer`: Displays `(<tools> Tools)` where $\text{tools} = \min(100, \lfloor \text{stockTools} / 20 \rfloor \times 20)$. Enabled if $\text{stockTools} \ge 20$; disabled and grayed out with `PaletteIndex::TextDisabled` showing `(100 Tools)` if $\text{stockTools} < 20$.
  4. `Soldier`: Displays `(50 Muskets)`. Enabled if $\text{stockMuskets} \ge 50$; otherwise disabled and grayed out.
  5. `Scout`: Displays `(50 Horses)`. Enabled if $\text{stockHorses} \ge 50$; otherwise disabled and grayed out.
  6. `Dragoon`: Displays `(50 Muskets) (50 Horses)`. Enabled if $\text{stockMuskets} \ge 50$ and $\text{stockHorses} \ge 50$; otherwise disabled and grayed out.
  7. Footer: `(F1 for Help)` in gold text (`PaletteIndex::GoldEmphasis`), disabled.
- **Resource & Unit Mechanics:**
  - Selecting an equipped profession immediately deducts the required cargo from colony warehouse stock and creates the military unit on the main map outside at `(colony.x, colony.y)`.
  - The citizen's innate profession specialty (`colony.profession[citizenIdx]`) is preserved on the resulting unit (`unit.profession`).
  - School slots are cleaned up if the citizen was a teacher or student.
  - If a stockade exists and colony population $\le 3$, `promptKeepStockadeDialog` is shown, preventing removal.
  - If colony population is $1$, selecting an outside option prompts `promptAbandonColonyDialog`.

---

## 4. Manufacturing & Production Efficiency

Raw materials stored in the warehouse are converted into processed manufactured goods inside colony buildings:

| Raw Material | Factory Building | Manufactured Good | Expert Profession |
| :--- | :--- | :--- | :--- |
| Sugar | Rum Distillery $\to$ Rum Factory | Rum | Master Distiller |
| Tobacco | Tobacconist $\to$ Cigar Factory | Cigars | Master Tobacconist |
| Cotton | Weaver's House $\to$ Textile Mill | Cloth | Master Weaver |
| Furs | Fur Trader $\to$ Fur Factory | Coats | Master Fur Trader |
| Lumber | Carpenter's Shop $\to$ Lumber Mill | Hammers | Master Carpenter |
| Ore | Blacksmith $\to$ Iron Works | Tools | Master Blacksmith |
| Tools | Armory $\to$ Arsenal | Muskets | Master Gunsmith |

### Conversion Formula
Inside a manufacturing building with $N$ assigned workers (`Colony::calculateIndoorWorkerProduction`):

$$\text{Worker Output}_i = \max(0, \text{Base}_i + \text{SoL Mod}) \times M_{\text{expert}, i}$$
$$\text{Raw Units Used} = \min(\text{Warehouse/Flow Raw Goods}, \text{Maximum Work Capacity})$$

Where:
- **Building tiers (`getBuildingTierForOccupation`):** Cumulative save-file bitmasks map Tier 1 (`flags >= 1`) $\to \text{Base} = 3$, Tier 2 (`flags >= 2`) $\to \text{Base} = 6$, and Tier 3 Factory (`flags >= 4`) $\to \text{Base} = 9$ (e.g., $9$ units for a free colonist or $18$ for a matching specialist at $0\%$ SoL; with $\ge 50\%$ SoL, $(9 + 1) \times 2 = 20$). Note: Carpenter (`occupation = 13`) caps at Tier 2 (`Base = 6`).
- **Unfree penalty:** Indentured Servants and Petty Criminals subtract $1$ from `baseW` (when `baseW > 1`).
- **Expert Craftsman:** Matching specialist doubles output ($M_{\text{expert}} = 2$, applied *after* $\text{SoL Mod}$).
- **Conversion Ratios:** Standard workshops convert raw goods to finished goods at a $1:1$ ratio. **Iron Works** (`blacksmithsHouse >= 4`) converts **2 Ore $\to$ 3 Tools** ($1.5\times$ yield: `maxOutput = (availableRaw * 3) / 2`, `rawNeeded = (workshopCap * 2 + 2) / 3`).

### Authentic 15-Slot PRNG Building Lot Layout (`VICEROY.EXE:0x5d9:0x144a`, `0x25c24..0x25d9f`)
Each colony lot arranges its $15$ building chains (`0..14`) into $15$ physical screen slots (`0..6` size `23x27`, `7..10` size `44x22`, `11..12` size `53x37`, slot `13` Fortification `(123, 106)`, slot `14` Docks `(123, 55)`) deterministically from the save file tail `colonyLayoutSeed` (`TailData::colonyLayoutSeed`) and colony map coordinates `(x, y)`:
- **Seed & LCG (`0x5d9:0x144a`, `0x10f6:0x08`):**
  $$s_0 = (\text{colonyLayoutSeed} + (\text{colony}.y \ll 8) + \text{colony}.x) \bmod 2^{32}$$
  $$s_{k+1} = (s_k \times \texttt{0x41C64E6D} + \texttt{0x3039}) \bmod 2^{32}, \quad \text{randRange}(lo, hi) = lo + \left(\left\lfloor \frac{s_{k+1}}{2^{16}} \right\rfloor \bmod (hi - lo + 1)\right)$$
- **Slot Permutation & Inverse Chain Mapping (`0x25caa..0x25d9a`):**
  - Size groups have counts `{7, 4, 2, 1, 1}` starting at offsets `{0, 7, 11, 13, 14}`. Each `i = 0..14` claims a random unoccupied slot `k` in its size group via retry (`while perm[k] >= 0`).
  - Chain `ch` is placed at physical slot `perm[kChainOrd[ch]]` using `kChainOrd[15] = {13, 7, 14, 11, 8, 9, 0, 1, 2, 3, 4, 5, 10, 12, 6}`.
  - Unbuilt slots (`0..12`) render backdrop trees from `BUILDING.SS` (Sprite `44` for slots `0..6`, Sprite `43` for slots `7..10`, Sprite `42` for slots `11..12`). Synthetic test colonies with `colonyLayoutSeed == 0` fall back to static colony layouts.

### Indoor Worker Frontage & Dynamic Positioning Formula
Indoor colonists standing in front of colony buildings are dynamically distributed across the building's frontage:
- **Available Placement Range:**
  $$\text{minX} = \text{bRect}.x + \text{FrontageOffsetX} + \text{LeftMargin}$$
  $$\text{maxX} = \text{bRect}.x + \text{FrontageOffsetX} + \text{FrontageW} - \text{RightMargin} - \text{SpriteWidth}$$
  Where $\text{LeftMargin} = 2$, $\text{RightMargin} = 2$, and $\text{SpriteWidth} \approx 6\text{--}8\text{px}$.
- **Frontage Offsets & Widths:**
  - Standard $23\text{px}$ workshops (Weaver, Tobacconist, Distiller, Fur Trader, Blacksmith): $\text{Offset} = 0, W = 23$.
  - Carpenter's Shop / Lumber Mill ($44\text{px}$): $\text{Offset} = 22, W = 22$ (frontage is the right sawmill shed).
  - Town Hall ($53\text{px}$): $\text{Offset} = 23, W = 30$ (frontage is the right colonnade portico).
  - Church ($53\text{px}$): $\text{Offset} = 20, W = 33$ (frontage is the right courtyard).
  - Schoolhouse / Armory ($44\text{px}$): $\text{Offset} = 16, W = 28$.
  - Docks ($75\text{px}$): $\text{Offset} = 18, W = 36$.
- **Dynamic Worker Positioning Across $K$ Colonists:**
  - If $K = 1$: Colonist is centered within the frontage:
    $$\text{workerX} = \text{minX} + \frac{\text{maxX} - \text{minX}}{2}$$
  - If $K \ge 2$: Colonists are evenly spaced across the frontage:
    $$\text{workerX} = \text{minX} + \text{slot} \times \frac{\text{maxX} - \text{minX}}{K - 1} \quad \text{for } \text{slot} \in \{0, \dots, K-1\}$$
  - Narrower buildings ($W = 23$) pack 3 workers tighter; wider buildings ($W \ge 30$) yield wider spacing between workers.
- **Vertical Alignment:**
  $$\text{workerY} = \text{bRect}.y + \text{bRect}.h - \text{SpriteHeight}$$
  Positioning worker feet touching the base of the building lot.

### Number Mode & Compacted Quantity Badge Rules
Resource icons displayed on the colony screen (settlement lot buildings, 3x3 surrounding terrain tiles, middle section production breakdown, and cargo production summary) follow authentic compaction and badge visibility rules:

1. **Compacted & Compressed Fanning Rules (`RenderUtils::drawResourceIconSequence`):**
   - Resource quantity stacks evaluate whether all `count` icons fit within `availableWidth` at `defaultStep` (`availableSpan = availableWidth - spriteW`):
     - If `(count - 1) * defaultStep <= availableSpan`: `step = defaultStep`.
     - Otherwise: `step = max(effectiveMinStep, availableSpan / (count - 1))` (with `isCompressed = (count > 1) && (step < defaultStep)`).
     - `isCompacted = (count > 1) && (spriteW + (count - 1) * effectiveMinStep > availableWidth)`.
   - All `numIcons` icons are drawn from `iconsStartX = actualStartX` at spacing `step`; when compressed or compacted (or in Number Mode / on deficit), the black count badge is superimposed on top at `(actualStartX, startY)` (`0px` indent):
     $$\text{shouldDrawNumber} = \text{drawNumber} \lor (\neg \text{suppressBadge} \land ((\text{overlaySpriteIdx} == 55) \lor \text{isCompacted} \lor \text{isCompressed}))$$
   - **Per-Building Lot Geometry (`ColonyLotWidget`):**
     - **Town Hall (Liberty Bells):** `(layout.townHall.x + 4, layout.townHall.y + 3)`, `availableWidth = 28`, `defaultStep = 6`, `minStep = 2`.
     - **Church (Crosses):** `(layout.church.x + churchOffsetX, layout.church.y + 3)` (`churchOffsetX = (crosses > 2 || church >= 2) ? 0 : 8`), `availableWidth = 34`, `defaultStep = 11`, `minStep = 2`, `suppressBadge = !drawNumber && (crosses > 2)`.
     - **Workshops (Rum, Cigars, Cloth, Coats, Tools):** `(max(2, pos.x - 2), max(2, pos.y - 1))`, `availableWidth = 20` (Fur Trader: `pos.x - 3`, `availableWidth = 24`), `defaultStep = 6`, `minStep = 1`.
     - **Carpenter's Shop (Hammers):** `(layout.carpentersShop.x + 1, layout.carpentersShop.y + 3)`, `availableWidth = 20`, `defaultStep = 6`, `minStep = 1`.
     - **Armory (Muskets):** `(layout.armory.x + 2, layout.armory.y + 4)`, `availableWidth = 24`, `defaultStep = 6`, `minStep = 2`.
     - **Stables (Horses):** `(layout.stables.x + 3, layout.stables.y + 12)`, `availableWidth = 20`, `defaultStep = 7`, `minStep = 3`.

2. **Number Badge Visibility & Mini-Map Tiles:**
   - **Number Mode Inactive (Default):** Normal uncompressed stacks fan naturally across the available slot without badges. Any stack that is compressed (`step < defaultStep`), compacted, or displaying a deficit (`overlaySpriteIdx == 55`) automatically displays its count badge unless `suppressBadge` is set (Church crosses `> 2`).
   - **Number Mode Active (`'N'` key toggle):** Forces all resource stacks—including low uncompressed counts and church crosses—to display solid black badges with the exact count in white `FontType::Tiny` (`FONTTINY.FF`).
   - **Unindented Superimposed Badges:** Resource icons always start at their baseline (`iconsStartX = actualStartX`); toggling `'N'` adds or removes badges in place with zero horizontal shifting.
   - **Mini-Map Worked Tiles & Center Colony Tile (`ColonySurroundingsWidget`):** Worked tiles use `drawDosResourceIcons` (`availableWidth = 24`, `centerWidth = (yieldCount <= 2) ? 24 : 16`). The center colony tile renders its primary food yield on the top row and secondary yield on the bottom row over the settlement base.

### Warehouse Storage Capacity, Spoilage & Expansion Formula
Each colony has a maximum storage capacity for each of the $16$ cargo commodities, determined by effective warehouse level ($\text{level} = \max(\text{colony.warehouseLevel}, (\text{buildings.warehouse} \ge 2) ? 2 : (\text{buildings.warehouse} \ge 1 ? 1 : 0))$):

$$\text{Warehouse Capacity} = (\text{level} + 1) \times 100 = \begin{cases} 100 & \text{if } \text{level} = 0 \\ 200 & \text{if Warehouse constructed (level = 1)} \\ 300 & \text{if Warehouse Expansion constructed (level } \ge 2\text{)} \end{cases}$$

- **Visual Rendering**:
  - **Shared Chain 5 Slot (Warehouse + Stables):** Warehouse and Stables occupy the same Chain 5 lot slot and render with `BUILDING.SS` Sprite `47` (combined fenced stables + warehouse) when both are present, Sprite `46` when only Stables are built, or Sprite `15` when only Warehouse is built.
  - **Draw Order & Level Indicator:** If Stables are constructed (`colony.buildings.stables > 0`), the `horseCap` icon strip is drawn first at `(layout.stables.x, layout.stables.y + 10)`. Effective warehouse level (`std::max(colony.warehouseLevel, (buildings.warehouse >= 2) ? 2 : buildings.warehouse)`) is evaluated after; when $> 1$ (Warehouse Expansion), white numeral `"2"` (`PaletteIndex::White`) is rendered **on top** at `(layout.warehouse.x + 21, layout.warehouse.y + 8)` (`TextAlign::Left`, `FontType::Tiny`).
- **Warehouse Bar Rendering**:
  - If a commodity's stored quantity $\text{stock}[s] > \text{Capacity}$, the entire quantity string is displayed in `PaletteIndex::DarkRed` to warn the player of upcoming spoilage.
  - Otherwise, if a Custom House is built and commodity $s$ is checked in `colony.customHouse`, the quantity is displayed in `PaletteIndex::SelectionGreen`.
  - Otherwise, if $100 \le \text{stock}[s] \le \text{Capacity}$, the hundreds digit is rendered in `PaletteIndex::StockYellow` and the remainder in `PaletteIndex::StockBlue`; if $\text{stock}[s] < 100$, in `PaletteIndex::StockBlue`.
- **Turn Spoilage & Logistics Alerts (`TurnSystem::advanceTurn`)**:
  - **Custom House Auto-Export** executes **first** (before spoilage) so exported goods clear out before overflow checks.
  - **Unconditional Spoilage (Food 0 exempt):** All remaining commodities $s \in [1, 15]$ (including unchecked goods in Custom House colonies) exceeding warehouse capacity spoil down to `Warehouse Capacity`:
    $$\text{Spoiled Units} = \max(0, \text{stock}[s] - \text{Warehouse Capacity})$$
    $$\text{stock}[s] \leftarrow \min(\text{stock}[s], \text{Warehouse Capacity})$$
  - Emits `@SPOIL1` (or `@SPOIL3` with Warehouse Expansion) when $1$ commodity spoils, and `@SPOIL2` (or `@SPOIL4` with Warehouse Expansion) when $2+$ commodities spoil.
  - **Cargo Ready (`@CARGOREADY0..2`):** When `reportNewCargosAvailable` is enabled, notifies when a commodity crosses $100$ tons (`@CARGOREADY0`) or hits warehouse capacity (`@CARGOREADY1` / `@CARGOREADY2`).
  - **Wagon Train Colony Cap (`@NOMOREWAGONS`):** If a colony finishes constructing a `WagonTrain` when friendly `wagonCount >= colonyCount`, spawning is blocked and production remains queued while emitting `@NOMOREWAGONS`.

### Horse Breeding Formula
Surplus food is automatically converted into horses (`Colony::calculateHorseBreeding`) when the colony holds at least $2$ horses and food surplus ($\text{Gross Food} - 2 \times \text{Population}$) is positive:
$$\text{Horses Bred} = \min\left(\left\lceil \frac{\text{Stored Horses}}{\text{Stables} ? 25 : 50} \right\rceil \times 2,\; \left\lfloor \frac{\text{Food Surplus} + 1}{2} \right\rfloor,\; \max(0, \text{Warehouse Capacity} - \text{Stored Horses})\right)$$
Horses bred are added to the colony's horse stock, bounded by pasture breeding capacity and remaining warehouse capacity.

### Construction Rush Buying Formula
When rush-buying a construction project (`@BUYME0` / `@BUYME1`):
$$\text{Missing Hammers} = \max(0, \text{Project Cost} - \text{Accumulated Hammers})$$
$$\text{Missing Tools} = \max(0, \text{Tools Required} - \text{Warehouse Tools})$$
$$\text{Rush Buy Gold Cost} = (2 \times \text{Missing Hammers}) + (\text{European Tool Price} \times \text{Missing Tools})$$
Upon purchasing:
- Treasury gold is deducted by the total rush buy cost.
- Missing tools are bought at the nation's current European trading price (`getEuroPrice(nation, CargoType::Tools)`) and added to the colony's warehouse tool stock.
- Accumulated hammers are filled up to the project's required hammer cost.
- The project is **not completed immediately**; instead, it finishes on the **next turn** during the standard colony turn processing (`TurnSystem::advanceTurn`), triggering the standard `@BUILT` notification and lumberyard completion flow.

### Construction Hammer Display & Dynamic Stacking Formula
In the construction view (View Mode 2), accumulated hammers are rendered using sprite 54 in `ICONS.SS` whenever `colony.hammers > 0` (including when `buildingInProduction == 255`, so excess/continued lumberyard hammers remain visible and apply directly toward the next selected project):
- **Rows**: Up to 3 rows ($y = 149, 155, 161$), starting at $x = 212$.
- **Hammers per Row**: When a project is active, $N = \lceil \text{Project Cost} / 3.0 \rceil$ (displaying $\min(\text{hammers}, \text{Project Cost})$); when `buildingInProduction == 255`, $N = \max(10, \lceil \text{hammers} / 3.0 \rceil)$.
- **Dynamic Horizontal Spacing**:
  $$\text{spacing} = \operatorname{clamp}\left(\frac{88.0 - \text{spriteW}}{N - 1}, 1.0, \text{spriteW}\right)$$
  where $\text{spriteW} = 8$. Hammers stack from left to right down to a single visible pixel per hammer when $N$ is large.
- **BUY Button Visibility & Flashing CHANGE Button**:
  - When `buildingInProduction == 255`, the `BUY` button is hidden.
  - When `ColonyData::statusFlags & 0x80` (`Colony::kColonyFlagFlashChange`) is set (upon building/unit completion, `ALREADYHAVE`, or `NOMOREWAGONS`), the `CHANGE` button alternates every $\frac{1}{3}$ second (`kChangeButtonFlashInterval = 1.0f / 3.0f`, matching MS-DOS 20-tick cadence) between an inverted state (`PaletteIndex::White` fill and top/left bevel, `PaletteIndex::LightBlue` text and bottom/right bevel) and its normal state (`PaletteIndex::White` text). Selecting a construction option clears bit `0x80`.
- **Tools Requirement Display**:
  When a project is selected and $\text{Tools Required} > 0$, displays `(Requires <Tools Required> Tools)` centered at $x = 256, y = 170$ in `FontType::Tiny`.
  Color is `PaletteIndex::LightGray` (7) if $\text{Warehouse Tools} \ge \text{Tools Required}$, or `PaletteIndex::White` (15) if missing tools.

### Turn-Start Construction Alerts
- **`@BUILT`**: Triggered when $\text{Hammers} \ge \text{Project Cost}$ and all requirements are met (with Colony Advisor portrait `MSS5.SS`). Resets project (`buildingInProduction = 255`), clears `hammers` to `0`, and sets `ColonyData::statusFlags |= 0x80` so `CHANGE` flashes until a new project is picked (hammers continue piling up on subsequent turns while idle).
- **`@NEEDTOOLS` / `@NEEDTOOLS0`**: Triggered when $\text{Hammers} \ge \text{Project Cost}$ and $\text{Warehouse Tools} < \text{Tools Required}$ (portrait `MSS5.SS`).
  - `@NEEDTOOLS0`: $\text{Warehouse Tools} == 0$.
  - `@NEEDTOOLS`: $\text{Warehouse Tools} > 0$.
  - Placeholders: `%STRING0` = Colony Name, `%STRING1` = Building Name, `%NUMBER0` = Missing Tools ($\text{Tools Required} - \text{Warehouse Tools}$), `%NUMBER1` = Available Warehouse Tools.
- **`@ALREADYHAVE`**: Triggered when $\text{Hammers} \ge \text{Project Cost}$ and the colony already contains that building tier (`Colony::hasBuilding`; portrait `MSS5.SS`, sets `statusFlags |= 0x80`).
- **Interaction**: Dismissing any optionless turn-start construction alert (click or any non-modifier key) opens `ColonyScreen` focused on the colony with View Mode 2 (Construction tab) active.

---

## 5. Sons of Liberty (SoL) & Tory Sentiment

Liberty Bells generate revolutionary sentiment across the colony.

### Bell Production Formula
`Colony::calculateBellProduction` computes bells per turn cumulatively in order:
1. **Base & Town Hall Workers:**
   $$\text{Bells}_0 = (\text{Town Hall built} ? 1 : 0) + \sum_{i \in \text{Town Hall}} \max(0, \text{Base}_i + \text{SoL Mod}) \times M_{\text{expert}, i}$$
   where $\text{Base}_i = 2$ for Indentured Servants / Petty Criminals or $3$ otherwise, and $M_{\text{expert}, i} = 2$ for Elder Statesmen ($1$ otherwise).
2. **Thomas Jefferson (Founding Father):** Adds $+50\%$ to current total ($\text{Bells} \leftarrow \text{Bells} + \lfloor \text{Bells} / 2 \rfloor$).
3. **Thomas Paine (Founding Father):** Adds $+\text{Tax Rate}\%$ to current total ($\text{Bells} \leftarrow \text{Bells} + \lfloor \text{Bells} \times \text{TaxRate} / 100 \rfloor$).
4. **Printing Press / Newspaper:**
   - Printing Press (`printingPress == 1`): Adds $+50\%$ to current total ($\text{Bells} \leftarrow \text{Bells} + \lfloor \text{Bells} / 2 \rfloor$).
   - Newspaper (`printingPress >= 2`): Doubles current total ($\text{Bells} \leftarrow \text{Bells} \times 2$).

### Sons of Liberty Percentage (Authentic DOS EMA, `VICEROY.EXE:0x2D8C6..0x2D9CB`)
- **Initialization on Founding (`VICEROY.EXE:0x2EB16..0x2EB2B`):**
  - $\text{rebelDividend} = 0$, $\text{rebelDivisor} = 100$ (so $\text{SoL \%} = 0\%$).
- **Immediate Population Change Updates (`0x092FD` / `0x08EDC`):**
  - Adding a colonist to a colony adds $+100$ to $\text{rebelDivisor}$ (immediately diluting colony $\text{SoL \%}$ while keeping $\text{rebelDividend}$ intact).
  - Removing a colonist subtracts $100$ from $\text{rebelDivisor}$ (clamped $\ge 1$).
- **Per-Turn Exponential Moving Average Update (`Colony::applyTurnProduction`):**
  1. Effective bells decay if insufficient statesmen work the Town Hall: if $\text{Population} > \text{Bells}$, adjust $\text{EffectiveBells} = \text{Bells} + \lfloor \text{preSoL\%} / -20 \rfloor$ (truncating toward zero; REF-occupied colonies instead apply $-(\text{Bells} \gg 1)$).
  2. $\text{rebelDivisor} \leftarrow \max(1, \text{rebelDivisor} - \lfloor \text{rebelDivisor} / 64 \rfloor) + 2 \times \text{Population}$.
  3. $\text{rebelDividend} \leftarrow \text{clamp}(\text{rebelDividend} + \text{EffectiveBells} - \lfloor \text{rebelDividend} / 64 \rfloor,\ 0,\ \text{rebelDivisor})$.
  4. $$\text{SoL \%} = \min\left(100,\ \left\lfloor \frac{\text{rebelDividend} \times 100}{\text{rebelDivisor}} \right\rfloor + (20 \text{ if Simon Bolivar})\right)$$

### Effects of Rebel Sentiment
- **Rebel Majority / Unanimous Flag Bits & Hysteresis (`VICEROY.EXE 0x2DA80..0x2DC55`):**
  - **Rebel Majority (`statusFlags & 0x04`):** Set when $\text{SoL} \ge 50\%$ (`REBELMAJORITY`, $+1$ production); cleared when $\text{SoL} < 50\%$ (`TORYMAJORITY`).
  - **Rebel Unanimous (`statusFlags & 0x02`):** Set when $\text{SoL} \ge 100\%$ (`REBELUNANIMOUS`, additional $+1$ production for $+2$ total); cleared with hysteresis only once $\text{SoL} < 95\%$ (`TORYMINORITY`).
  - **10% Milestone Alerts (`@SONSUP` / `@SONSDOWN`):** When no majority bit changed, emits `@SONSUP` when $\lfloor \text{SoL}_{\text{post}} / 10 \rfloor > \lfloor \text{SoL}_{\text{pre}} / 10 \rfloor$, and emits `@SONSDOWN` with a 4% downward hysteresis when $\lfloor (\text{SoL}_{\text{post}} + 4) / 10 \rfloor < \lfloor \text{SoL}_{\text{pre}} / 10 \rfloor$.
- **Tory Inefficiency Penalty (`statusFlags & 0x08`):**
  Per `GAME.TXT @INEFFICIENT` (`VICEROY.EXE 0x2DBAC`), when rebel sentiment is low in larger colonies, Tory colonists produce a production penalty:
  $$\text{Tories} = \left\lfloor \frac{\text{Population} \times (100 - \text{SoL})}{100} \right\rfloor$$
  $$\text{Threshold} = 10 - \text{Difficulty} \quad (\text{Discoverer: 10 down to Viceroy: 6})$$
  `statusFlags & 0x08` (`Colony::kColonyFlagToryInefficient`) tracks transitions across $\text{Tories} \ge \text{Threshold}$, emitting `@INEFFICIENT` (`%NUMBER0` = `Threshold`) on entry and `@EFFICIENT` on recovery. Applies $-1$ production penalty per threshold exceeded across worked resource tiles and indoor workshops.
  > [!NOTE]
  > **Authentic Food Exemption**: In authentic DOS Colonization (`CODE_22:FUN_15d9_18c0` and Instruction Manual p. 57), raw land food farming (`job == 0` / Farmer) is strictly exempt from the Tory Inefficiency penalty ("Each colonist produces one less unit of everything except food"). Farmers always harvest their full yield regardless of Tory unrest. Other outdoor resource gathering (including Ocean fishing `job == 8`, lumberjacking `job == 5`, and mining `job == 6`) and indoor workshops suffer the Tory penalty when Tory sentiment is high. Furthermore, raw forested center tiles produce their exact base terrain yield (e.g. Boreal Forest base = 3 Furs, Wetland base = 2 Furs) without artificial adjustments.

---

## 6. Crosses, Religious Freedom & Immigration

### Cross Accumulation & Docks Queue
Colonies produce crosses each turn (`Colony::calculateCrossProduction`):
- Base cross production: $1 + (\text{church} \ge 1 ? 1 : 0) + (\text{church} \ge 2 ? 1 : 0)$ Crosses/turn ($1$ with no church, $2$ with Church, $3$ with Cathedral).

#### Preacher Production Formula
Colonists assigned to preach in the church (occupation 16: Firebrand Preacher) contribute additional crosses (`Colony::calculateIndoorWorkerProduction`):
- Base rate before modifiers: $\max(0, (M_{\text{expert}} ? 6 : \text{baseW}) + \text{SoL Mod})$, where $\text{baseW} = 2$ for Indentured Servants / Petty Criminals or $3$ for Free Colonists.
- When a Cathedral (`church >= 2`) is constructed, each preacher's cross output is doubled ($\times 2$).
- William Penn (Founding Father 21) grants a $+50\%$ bonus ($\text{output} \leftarrow \text{output} + \lfloor \text{output} / 2 \rfloor$) specifically to preacher cross output across all player colonies.

### Next Immigrant Cost Formula (`VICEROY.EXE:0x35BD0..0x35CB4`, `0x3620F..0x36361`)
Each European nation receives a base cross contribution each turn in `TurnSystem::calculateCrossesNeeded` alongside colony cross production:
- **Base crosses/turn:** $+2$ per turn from Europe (`base = 2`), replaced by a dock-crowding penalty of $-2 \times \text{dockCount}$ if `recruitCount > 0` and unboarded colonists are waiting on the European docks.
- **Cross threshold (`NationData::crossesNeeded`):**
  $$\text{Crosses Required} = \max\left(1, \left\lfloor \min\left(4000, 8 + 2 \times \left(\sum \text{ColonyPop} + \text{ActiveUnits}\right)\right) \times M_{\text{AI}} \times M_{\text{English}} \right\rfloor\right)$$
  - $M_{\text{AI}} = \frac{8 - D}{8}$ for AI nations (where $D \in [0, 4]$ is difficulty level); $1$ for human players.
  - $M_{\text{English}} = \frac{2}{3}$ for the English player ($\times 2 / 3$ religious unrest bonus); $1$ for other nations.
- When `crosses >= crossesNeeded`, `crosses` resets to `0`, `recruitCount` increments, one recruit slot ($0..2$) spawns as a Sentry colonist on the docks (replaced via `ExplorationSystem::rollRecruitProfession`), and the human player receives `@UNREST` (`MSS4.SS`) — or `@RECRUITCHOOSE` with **William Brewster**.
- **William Penn:** $+50\%$ preacher cross output across all colonies.
- **William Brewster:** Removes Petty Criminals and Indentured Servants from the dock recruitment queue, allowing player selection.

---

## 7. Education & Specialty Training

Colonies with educational institutions can train colonists into specialists by placing a student colonist and an expert instructor in the school.

### Schoolhouse Slot Layout & Memory Structure
In the Colonization binary save layout, educational pairings are stored in `ColonyData::schoolSlots[3]` organized into 3 faculty slots of 4 bytes each:
- `Byte 0`: `teacherIdx` (Colonist index in population, or `255` if unoccupied)
- `Byte 1`: `studentIdx` (Colonist index in population, or `255` if unoccupied)
- `Byte 2`: `turnsWorked` (Accumulated turns of training)
- `Byte 3`: `turnsRequired` (Total turns needed for completion)

### Institutional Capacity
- **Schoolhouse (`buildings.schoolhouse == 1`):** 1 training slot. Teaches Basic skills.
- **College (`buildings.schoolhouse == 3`):** 2 training slots. Teaches Basic and Intermediate skills.
- **University (`buildings.schoolhouse == 7`):** 3 training slots. Teaches Basic, Intermediate, and Advanced skills.

### Graduation Turn Requirements

| Institution Tier | Building Name | Professions Trainable | Turns to Graduate |
| :--- | :--- | :--- | :--- |
| **Tier 1** | Schoolhouse | Basic (Farmer, Lumberjack, Miner, Fisherman) | **4 Turns** |
| **Tier 2** | College | Intermediate (Blacksmith, Carpenter, Gunsmith, Weaver, Distiller, Tobacconist, Soldier) | **6 Turns** |
| **Tier 3** | University | Advanced (Elder Statesman, Jesuit Missionary, Firebrand Preacher, Veteran Soldier) | **8 Turns** |

### Student Type Discounts
- **Indentured Servant:** Graduating trains them to **Free Colonist** in $\frac{1}{2}$ standard time (2 turns in Schoolhouse), or directly to the target profession in standard turns.
- **Petty Criminal:** First trains into **Indentured Servant** (2 turns), then into target profession.

### Citizen Innate Profession to Sprite Mapping Specification
In MS-DOS Colonization, colonist innate profession bytes stored in `ColonyData.profession[32]` and `UnitData.profession` map to `ICONS.SS` sprites as follows:
- **Indian Convert (`profession == 27`):** Sprite `66` (Native convert icon).
- **Petty Criminal (`profession == 26`):** Sprite `107` (Convict in wooden pillory/stock).
- **Indentured Servant (`profession == 25`):** Sprite `106` (Servant in coarse clothes).
- **Seasoned Scout on foot (`EntityRenderer::getCitizenSpriteIndex` `profession == 22`):** Sprite `60` (Scout without horses; mounted `UnitType::Scout` checks `Profession::SeasonedScout` `profession == 22` -> Sprite `103` vs regular colonist Scout `profession == 19` -> Sprite `75`).
- **Veteran Dragoon on foot (`EntityRenderer::getCitizenSpriteIndex` `profession == 23`):** Sprite `102` (Veteran Soldier).
- **Specialists (`profession <= 24`):** Sprite `81 + profession` (Farmer=81 .. Teacher=99, matching `NAMES.TXT @JOB`).
- **Free Colonist (`profession == 19` or `profession == 28`):** Sprite `100` (Free Colonist in blue shirt, brown hat). In original save games (such as `COLONY04.SAV` Recife), standard unspecialized Free Colonists frequently carry innate profession ID `28`.

### Colonist Profession Selection Dialog Specification
- **Small Font Metrics:** Rendered using small font (`FONTTINY.FF` / `FONTSMAL.FF`, 6px height) matching classic DOS layout.
- **Yield Presentation:**
  - Outdoor jobs (0..8): Right-aligned yield text formatted as `X/Y CargoName`, where $X$ is current worked tile yield (0 if worker is indoors), and $Y = \max_{t \in \{0..7\}} \text{Yield}(t)$ is the highest potential yield across all 8 surrounding colony tiles.
  - Indoor jobs (9..18): Evaluates capacity and indoor production as `<capacity> <CargoName>` (e.g. `3 Cigars`, `3 Liberty Bells`).
- **Screen Fitting & Pagination ($\le 16$ vs $> 16$):**
  - Total vertical native resolution is 200 pixels. The Colony Screen view area between the top bar (y=14) and warehouse bar (y=179) is 165 pixels.
  - With small font ($6\text{px}$ line height, $4\text{px}$ option spacing), a list of up to 16 jobs requires $\le 179\text{px}$, fitting on screen without exceeding screen bounds.
  - **No Pagination ($\le 16$ jobs):** When the total number of built/available jobs is $\le 16$, no footer option `(More)` or `(Previous)` is displayed; all jobs appear on a single page.
  - **Pagination ($> 16$ jobs):** When the number of available jobs exceeds 16 (e.g. 19 jobs with Church, Armory, Schoolhouse built), pagination is enabled:
    - **Page 0:** Displays the first 16 jobs plus a footer option `(More)` on the left and `(F1 for Help)` in gold text on the right.
    - **Page 1:** Clicking `(More)` replaces the messagebox content with the remaining jobs plus a footer option `(Previous)` on the left and `(F1 for Help)` on the right.
    - Clicking `(Previous)` returns to Page 0.
- **Colonist Reassignment:**
  - Raw resource producing job (0..8): If colonist is already on a map tile, they remain on the tile and switch production. If colonist was indoors, they move to the best unworked tile with the highest potential yield ($Y$).
  - Indoor building job (9..18): Colonist unassigns from their tile and moves into the corresponding building.

### Build Queue Selection Dialog Specification
- **Title:** `Select An Item To Build` (from `LABELS.TXT @CTITLE` index 4).
- **Small Font Metrics:** Rendered using small font (`FONTTINY.FF` / `FONTSMAL.FF`, 6px height) matching classic DOS layout with dialog width 194.
- **Option Formatting:**
  - Option 0: `(No Production)` (from `LABELS.TXT @CTITLE` index 5), project index 255.
  - Available construction projects: Project name rendered in UPPERCASE (`ARMORY`, `DOCKS`, `WAREHOUSE`, `PRINTING PRESS`, `WAGON TRAIN`, etc.).
  - Right-aligned cost: `(<cost> Hammers)` or `(<cost> Hammers) (<tools> Tools)`.
- **Screen Fitting & Pagination ($\le 16$ vs $> 16$):**
  - **No Pagination ($\le 16$ items):** When total projects (including `(No Production)`) $\le 16$, all items appear on a single page, with an inactive footer option showing gold `(F1 for Help)` on the right.
  - **Pagination ($> 16$ items):** When available projects exceed 16:
    - **Page 0:** Displays the first 16 items plus a footer option with `(More)` on the left and `(F1 for Help)` in gold text on the right.
    - **Page 1:** Clicking `(More)` replaces the messagebox content with the remaining items list plus a footer option with `(Previous)` on the left and `(F1 for Help)` on the right.
    - Clicking `(Previous)` returns to Page 0.
- **Selection & Default Option:** The option corresponding to current `buildingInProduction` is highlighted by default (or option 0 if `buildingInProduction == 255`). Activating an option sets `buildingInProduction` and dismisses the dialog.

### Stationed Outside Colonists & Gate Sentry Layout Specification
- **Stationed Outside Units:** All units situated on the colony tile (`unit.x == colony.x && unit.y == colony.y && unit.owner == colony.nation`, excluding docked transports and carrier cargo) who are not members of the internal colony workforce (`colony.population`) are rendered in front of the fortification opening (barrier, stockade, fort, fortress).
- **Dynamic Gate Positioning (`getGateUnitPosition`):**
  - Fortification opening width is 73 pixels, with gate center at `layout.fortification.x + 34`.
  - For $N \le 1$ units: placed at center `(layout.fortification.x + 34, layout.fortification.y + 5)`.
  - For $N > 1$ units: horizontal step $S = \min(10, \max(5, \lfloor \frac{52}{N - 1} \rfloor))$, with `startX = layout.fortification.x + 34 - (N - 1) * S / 2`.
  - Each unit $i$ is positioned at `(startX + i * S, layout.fortification.y + 5)` with a 2px drop-shadow.
  - No artificial cap on unit count: all stationed outside units are rendered and interactable.
- **Grass Area Demarcation:** The bottom-left grass area strictly represents internal settlement population (`colony.population`) and rebel/loyalist sentiment. Outside units never appear on the grass.
- **Reassignment & Equipment Handling:**
  - Dragging an outside unit from the gate onto an indoor building or mini-map outdoor tile adds the unit to `colony.population` and assigns them to the job.
  - Armed units (Soldier, Dragoon, Pioneer, Scout) automatically disarm upon joining the colony, refunding weapons/tools (50 muskets, 50 horses, or remaining Pioneer tools from `UnitData::cargoHold[5]`, defaulting to 100 when unset) back into colony warehouse stock (matching founding-unit equipment deposits in `executeFoundColony`).
  - Dragging an outside unit onto a docked transport boards the ship via `MovementSystem::boardUnitOntoShip`.

---

## 8. Continental Congress & Founding Fathers

There are 25 Founding Fathers across 5 categories (Exploration, Trade, Military, Political, Religious).

### Founding Father Bell Requirement Curve (Reverse-Engineered `VICEROY.EXE:0x3c0b6`)
The total national Liberty Bells required to elect the next Founding Father is determined by difficulty $D \in [0, 4]$, current count of elected fathers $C$, and century era milestones:

1. **Base Scale ($S$):**
   - **Human Players:** $S = (D + 3) \times 16$
   - **AI Powers:** $S = (14 - D) \times 8$

2. **Era Milestone Multipliers (50-Year Milestones):**
   For each milestone passed ($\text{Year} \ge 1600, 1650, 1700, 1750$):
   $$S \leftarrow \lfloor S \times 1.5 \rfloor = S + \lfloor S / 2 \rfloor$$

3. **Pre-Independence Requirement:**
   $$\text{Bells Required} = (C + 1) \times S + 1$$
   *Exception:* For the very first Founding Father ($C = 0$), the requirement is halved:
   $$\text{First Father Required} = \left\lfloor \frac{S + 1}{2} \right\rfloor$$

4. **Post-Declaration of Independence:**
   Once independence is declared, election requirements shift to:
   $$\text{Bells Required} = D \times 1500 + 2000$$

Standard Discoverer ($D=0$) Pre-1600 Progression:
- $S = 48$
- 1st Father ($C=0$): $\lfloor 49 / 2 \rfloor = 24$
- 2nd Father ($C=1$): $2 \times 48 + 1 = 97$
- 3rd Father ($C=2$): $3 \times 48 + 1 = 145$
- 4th Father ($C=3$): $4 \times 48 + 1 = 193$

### Key Numerical Effects of Selected Fathers
- **Peter Minuit:** Native land purchases cost $0$ gold.
- **Hernando de Soto:** Lost City Rumor exploration always yields positive outcomes; unit sight radius $+1$.
- **Ferdinand Magellan:** Naval movement points $+1$ (+3 sub-movement points); transatlantic transit time reduced.
- **Francisco de Coronado:** All existing colonies revealed on map along with a $3 \times 3$ tile perimeter.
- **Henry Hudson:** Expert Fur Trapper output $+100\%$ ($4\times$ base yield).
- **Jakob Fugger:** Erases memory of boycotts; back-taxes forgiven and boycott bitmap reset.
- **Peter Stuyvesant:** Enables construction of Custom Houses.
- **Adam Smith:** Enables construction of factory-level buildings.
- **Jan de Witt:** Enables trade with foreign European colonies.
- **Sieur de La Salle:** All new or growing colonies automatically receive a stockade upon reaching population 3.
- **Hernan Cortes:** Conquered native settlements always yield treasure, and more of it.
- **Francis Drake:** Increases combat strength of all privateers by $+50\%$.
- **John Paul Jones:** Grants an immediate free Frigate.
- **Paul Revere:** When an unarmed colonist inside a fortified colony is attacked, if muskets exist in the warehouse, they automatically equip muskets to defend as a Soldier.
- **George Washington:** Promotes non-veteran soldiers to Veteran Soldiers after winning combat without needing an academy.
- **Simon Bolivar:** Increases Sons of Liberty sentiment across all colonies by $+20\%$.
- **Benjamin Franklin:** Foreign European powers always accept peace proposals; native wars dampened.
- **Thomas Jefferson:** Increases statesman Liberty Bell production by $+50\%$.
- **Thomas Paine:** Increases Liberty Bell production by $+\text{Tax Rate}\%$ in all colonies.
- **Pocahontas:** All Indian tensions reduced to content; alarm generated half as fast.
- **Father Jean de Brebeuf:** All missionaries function as experts.
- **William Brewster:** Player chooses dock immigrants; removes criminals/servants from dock queue.
- **Bartolome de Las Casas:** All currently existing Indian converts in colonies instantly assimilate into free colonists.
- **William Penn:** Preacher cross output increased by $+50\%$ across all colonies.
- **Juan de Sepulveda:** Increases chance that subjugated Indians convert.

### Continental Congress Sprite Layout & Layering Order (`VICEROY.EXE:0x1eafa`)
The Continental Congress screen composites all 25 fathers onto `CCBKGD.PIK` in the following exact Z-index back-to-front rendering order:
1. Francisco de Coronado (`CC-06.SS` at $x=5, y=33$)
2. William Brewster (`CC-20.SS` at $x=73, y=39$)
3. Jakob Fugger (`CC-01.SS` at $x=110, y=41$)
4. Juan de Sepulveda (`CC-23.SS` at $x=168, y=44$)
5. Bartolome de Las Casas (`CC-24.SS` at $x=197, y=39$)
6. Jean de Brebeuf (`CC-22.SS` at $x=228, y=42$)
7. Hernando de Soto (`CC-07.SS` at $x=282, y=32$)
8. Peter Stuyvesant (`CC-03.SS` at $x=39, y=40$)
9. Henry Hudson (`CC-08.SS` at $x=97, y=46$)
10. Simon Bolivar (`CC-18.SS` at $x=184, y=37$)
11. Jan de Witt (`CC-04.SS` at $x=242, y=34$)
12. William Penn (`CC-21.SS` at $x=15, y=47$)
13. Hernan Cortes (`CC-10.SS` at $x=131, y=39$)
14. Francis Drake (`CC-13.SS` at $x=190, y=53$)
15. Adam Smith (`CC-00.SS` at $x=253, y=46$)
16. Thomas Paine (`CC-17.SS` at $x=0, y=53$)
17. Ferdinand Magellan (`CC-05.SS` at $x=50, y=54$)
18. Paul Revere (`CC-12.SS` at $x=0, y=64$)
19. Thomas Jefferson (`CC-15.SS` at $x=96, y=56$)
20. George Washington (`CC-11.SS` at $x=154, y=60$)
21. Peter Minuit (`CC-02.SS` at $x=268, y=61$)
22. Sieur de La Salle (`CC-09.SS` at $x=39, y=65$)
23. John Paul Jones (`CC-14.SS` at $x=225, y=64$)
24. Benjamin Franklin (`CC-19.SS` at $x=118, y=86$)
25. Pocahontas (`CC-16.SS` at $x=243, y=67$)

---

## 9. European Economy, Pricing & Taxes

### Market Volume & Price Fluctuation
European commodity prices adjust dynamically based on net transaction volume tracked persistently in `SaveGameHeader::europeMarketVolume[16]` (indexed by cargo ID `1..15`, Sugar through Muskets; clamped to signed `int16_t` `[-32768, 32767]`):

$$\text{Price Adjustment Trigger}: \text{europeMarketVolume}[\text{cargo}] \ge V_{\text{threshold}}$$

- **Volume Threshold:** $V_{\text{threshold}} \approx 100 \times \text{Base Price} \times \text{Difficulty Scale}$.
- If net exported tons exceeds threshold $\to$ Price drops by $1$ gold (down to commodity price floor), and accumulator resets.
- If net imported tons exceeds threshold $\to$ Price rises by $1$ gold (up to commodity price ceiling), and accumulator resets.
- **Save Game Persistence:** Persisting `europeMarketVolume` in `SaveGameHeader` guarantees that market volume drift is preserved across game sessions rather than resetting to zero on reload.

### Price Caps & Floors

| Commodity | Starting Price (London) | Floor Price | Ceiling Price |
| :--- | :--- | :--- | :--- |
| Food / Grain | 1 | 1 | 4 |
| Sugar / Tobacco / Cotton / Furs | 3 – 5 | 1 | 12 |
| Rum / Cigars / Cloth / Coats | 8 – 12 | 2 | 22 |
| Silver | 18 – 20 | 1 | 24 |
| Ore | 3 – 4 | 1 | 10 |
| Tools | 2 – 3 | 1 | 12 |
| Muskets | 3 – 5 | 2 | 15 |
| Horses | 2 – 4 | 1 | 10 |
| Trade Goods | 2 – 3 | 1 | 6 |

### King's Tax Hike, Crown Petition & Royal Grant Algorithms (`VICEROY.EXE 0x35F73..0x361D6`, `0x348CA..0x34A0B`)
1. **Royal Tax Check Cadence (`TurnSystem::calculateRoyalTaxInterval`, `0x35F73`):**
   Runs for active colonial players when $\text{turn} \ge 30$, $\text{taxRate} \le 85\%$, and $\text{turn} \bmod \text{Interval} == 0$:
   - Base interval starts at $18$ ($\le 1600$), drops to $15$ ($> 1600$), $-3$ after $1700$, $-3$ after $1750$; adjusted for human players by $-2 \times (\text{Difficulty} - 2)$ (minimum $1$).
2. **Royal Tax Pressure & Tax Hike Type (`TurnSystem::calculateRoyalTaxPressure`, `0x36002`):**
   $$\text{Pressure} = \text{rand}(1..1000) + \left\lfloor \frac{\text{Gold}}{100} \right\rfloor + 5 \times (2 \times \text{Rebel\%} - \text{TaxRate}) + \text{ColonyCount} + \left\lfloor \frac{\text{Turn}}{30} \right\rfloor$$
   - $< 100$: `@KINGVICTORY` lowers tax by $2\text{--}5\%$ (`RoyalEvent`).
   - $100\text{--}649$ (if `kingWifeOrIndepCentury < 30`): `@KINGWIFE` $+1\%$.
   - $650\text{--}949$: `@KINGWAR` $+2\%$.
   - $950\text{--}1099$: `@KINGNAVACT` $+3\text{--}4\%$.
   - $\ge 1100$: `@KINGSTAMPACT` $+5\text{--}8\%$.
   - **Accept:** $\text{TaxRate} \leftarrow \min(85, \text{TaxRate} + \Delta \text{Tax})$.
   - **Refuse (Boston Tea Party):** Boycott declared on a target commodity until back-taxes are paid or *Jakob Fugger* is in Congress.
   - **Active War Opponent (`@KINGVICTORY`):** Uses the Crown's active European war target (`kingWarOrIndepYearMod100 - 1` into `COUNTRIES`) from the prior `@KINGWAR` declaration.
3. **Royal Grant (`TurnSystem::calculateRoyalGrant`, `0x348CA`), Tax Petition (`TurnSystem::evaluateRoyalTaxPetition`, `0x3496E`) & Royal Frigate (`0x2F176`):**
   - `@KINGFUND` (`Gold < 500`): $\text{Grant} = \max(1, 6 - \lfloor (\text{grantCount} + 1)/2 \rfloor - \text{diffPenalty}) \times 100$ gold; accepting raises tax by $\text{grantCount} + \lfloor \text{Difficulty}/2 \rfloor + 5$ and increments `taxIncreaseCount`.
   - Crown Petition: With $\text{baseStep} = 4 + 2(\text{Difficulty} \mathbin{\&} \sim 1)$ and $\text{threshold} = \text{baseStep} \times (\lfloor \text{turn}/400 \rfloor + 1)$, $\text{taxRate} \le 1$ or $\le \text{threshold} + 5$ triggers `@KINGRAISE` ($+2 \times \text{rand}(1..\max(1, \text{Difficulty}))\%$); higher tax rolls $1/(\text{Difficulty}+1)$ chance of `@KINGLOWER` ($-\text{rand}(1..\max(1, 5 - \text{Difficulty}))\%$), otherwise `@KINGNOTHING`.
   - `@KINGFRIGATE`: Every $8$ pre-revolution turns when the player has colonies, $0$ warships (`Frigate`, `Privateer`, `Galleon`), and enemy powers have at least one `Privateer` or $> 3$ warships on the map.

### Silver Mine Depletion (`VICEROY.EXE 0x2E952..0x2E98D`, `0x2D1FA..0x2D2B5`)
Per turn, for each unit of silver produced by a colony, if $\text{rand}() \bmod (\text{Difficulty} + 2) \ne 0$, increment `ColonyData::colonyTickAccum`. Once `colonyTickAccum >= 50`, subtract $50$ and scan worked colony tiles (`occupation == 6` or `7`) with prime resource `6` or `12`, marking the first matching tile depleted (`layer1 |= 0x04`) and queuing `@DEPLETION`.

### European Dock Colonist Orders & Equipping Engine (`@EUROPEARM` / `@ARMOPTIONS`)
When clicking an actively selected colonist or double-clicking on a dock colonist in Europe, the `@EUROPEARM` modal dialog opens displaying the unit composite icon (16×16 with national emblem badge) in the top-left of the dialog box alongside the prompt `"European dock options:"`.

All units arriving at the European dock—including recruited immigrants (`openRecruitDialog`), purchased artillery (`openPurchaseDialog`), trained specialists from the Royal University (`openTrainDialog`), and natural religious cross immigrant milestones (`TurnSystem::advanceTurn`)—are initialized with the **Sentry** order (`order = 1` / `UnitActionSystem::kOrderSentry`) by default, enabling automatic boarding onto the next departing ship.

#### Format Token Substitutions
- `%NUMBER0$`: If unit is Soldier or Dragoon, set to $50 \times \text{bidPrice}(\text{Muskets})$ (selling amount). Otherwise, set to $50 \times \text{askPrice}(\text{Muskets})$ (equipping cost).
- `%NUMBER1$`: If unit is Pioneer, set to $\text{pioneerTools} \times \text{bidPrice}(\text{Tools})$ (selling amount for remaining tools in `cargoHold[5]`, defaulting to 100 when unset). Otherwise, set to $100 \times \text{askPrice}(\text{Tools})$ (equipping cost).
- `%NUMBER2$`: If unit is Scout or Dragoon, set to $50 \times \text{bidPrice}(\text{Horses})$ (selling amount). Otherwise, set to $50 \times \text{askPrice}(\text{Horses})$ (equipping cost).

#### Option Availability & Mutation Rules
1. **Don't get on next ship (`actionId = 0`):** Available when `order == 1` (default dock state: Sentry / Board next ship). Sets `order = 0` (cancels sentry duty so unit remains on dock).
2. **Board next ship (`actionId = 1`):** Available when `order != 1`. Sets `order = 1` (restores sentry duty to board next departing ship).
3. **Move to front of dock (`actionId = 2`):** Available when dock position index $> 0$. Swaps unit to front of dock.
4. **Arm with Muskets (`actionId = 3`):** Available when `type \in {Colonist, Scout}`, `profession != IndianConvert`, and Muskets not boycotted. Costs $50 \times \text{askPrice}(\text{Muskets})$ (disabled if treasury insufficient). Colonist $\to$ Soldier; Scout $\to$ Dragoon.
5. **Sell Muskets (`actionId = 4`):** Available when `type \in {Soldier, Dragoon}` and Muskets not boycotted. Gains $50 \times \text{bidPrice}(\text{Muskets})$. Soldier $\to$ Colonist; Dragoon $\to$ Scout.
6. **Equip with Tools (`actionId = 5`):** Available when `type == Colonist`, `profession != IndianConvert`, and Tools not boycotted. Costs $100 \times \text{askPrice}(\text{Tools})$ (disabled if treasury insufficient). Colonist $\to$ Pioneer (tools = 100).
7. **Sell Tools (`actionId = 6`):** Available when `type == Pioneer` and Tools not boycotted. Gains $\text{pioneerTools} \times \text{bidPrice}(\text{Tools})$ and adds $\text{pioneerTools}$ to European trade volume (`cargoHold[5]` reset to `0`). Pioneer $\to$ Colonist.
8. **Equip with Horses (`actionId = 7`):** Available when `type \in {Colonist, Soldier}`, `profession != IndianConvert`, and Horses not boycotted. Costs $50 \times \text{askPrice}(\text{Horses})$ (disabled if treasury insufficient). Colonist $\to$ Scout; Soldier $\to$ Dragoon.
9. **Sell Horses (`actionId = 8`):** Available when `type \in {Scout, Dragoon}` and Horses not boycotted. Gains $50 \times \text{bidPrice}(\text{Horses})$. Scout $\to$ Colonist; Dragoon $\to$ Soldier.
10. **Bless as Missionaries (`actionId = 9`):** Available when `type == Colonist` and `profession != IndianConvert`. Colonist $\to$ Missionary.
11. **Cancel Missionary Status (`actionId = 10`):** Available when `type == Missionary` and `profession != JesuitMissionary (24)`. Missionary $\to$ Colonist.
12. **No changes (`actionId = 11`):** Always available. Exits dialog.

---

## 10. Unit Movement & Pathfinding Rules

### 10.1 Sub-Points Movement Engine & Fractional Thirds
Colonization evaluates movement using an internal integer sub-points system where $1\text{ MP} = 3\text{ sub-points}$:

$$S_{\text{max}} = \text{Movement Allowance} \times 3$$

In memory and in saved games (`COLONY*.SAV`), each unit's `moves` record (byte 5 of the 28-byte unit structure) stores **accumulated sub-points spent** during the current turn:
$$S_{\text{spent}} \in [0, S_{\text{max}}]$$

At the beginning of each turn, each unit's spent sub-points are reset to zero:
$$S_{\text{spent}} \leftarrow 0$$

Remaining sub-points and remaining Movement Points are computed dynamically:
$$S_{\text{rem}} = \max(0, S_{\text{max}} - S_{\text{spent}})$$
$$\text{MP}_{\text{rem}} = \frac{S_{\text{rem}}}{3}$$

When rendered in the side panel (`SidePanelWidget`):
- If $S_{\text{rem}} \pmod 3 = 0$: formatted as an integer $\frac{S_{\text{rem}}}{3}$ (e.g. `Moves: 3`).
- If $S_{\text{rem}} > 3$ and $S_{\text{rem}} \pmod 3 \neq 0$: formatted as mixed fractional thirds $\lfloor \frac{S_{\text{rem}}}{3} \rfloor \text{ } (S_{\text{rem}} \pmod 3)/3$ (e.g. `Moves: 1 2/3`).
- If $0 < S_{\text{rem}} < 3$: formatted as fractional thirds $(S_{\text{rem}} \pmod 3)/3$ (e.g. `Moves: 2/3`).
- If $S_{\text{rem}} = 0$: formatted as `Moves: 0`.

#### Side Panel Location & Context Formatting
- **Tile Inspection Context (`SidePanelWidget::renderTileContext`)**:
  - **Line 1 (`Locat:`)**: `Locat: (x, y) <continent>` where `<continent>` is the landmass/sea zone ID extracted from `Layer 2 & 0x0F` (e.g. `Locat: (39, 39) 5`), matching MS-DOS Colonization ground truth.
  - **Line 2 (Allegiance)**: Formatted with the colony territory / New World discovery name (`state.getNewWorldName(owner)`, e.g. `New England`, `New France`, `New Spain`, `New Netherlands`) for European-claimed tiles, or the tribe singular name for Indian territory.
  - **Line 3 (Base Terrain)**: `(<Terrain>)` where Hills (`Layer 0` bit `0x20` without `0x80`) and Mountains (`Layer 0` bit `0x20` with `0x80`) are recognized as base terrain types rather than secondary overlays over underlying swamp/land.
  - **Line 4+ (Secondary Features & Improvements)**: Features (`(Minor River)`, `(Major River)`, `(Road)` including colony tiles, `(Plowed)`), excluding duplicate elevation designations already rendered on line 3.
- **Active Unit Context (`SidePanelWidget::renderActiveUnitContext`)**:
  - Below the orders line, displays the base terrain type, terrain features (`(Minor River)`/`(Major River)`, `(Road)` including colony tiles, `(Plowed)`), and prime resources/rumors.
  - Carrier units possessing commodity cargo or embarked units then display `With:` (with vertical padding), followed by passenger unit icons and commodity sprites (`ICONS.SS:22..37` for full 100t loads, `38..53` for partial), followed by the settlement block (if on a colony/village) and other units on the same tile (`renderTileUnitList`).

#### Dynamic Terrain Costs
Movement costs in sub-points are dynamically queried from `GameData` (`NAMES.TXT @UNFORESTED`, `@FORESTED`, `@OTHER`):

$$C(u, t_{\text{from}}, t_{\text{to}}) = \begin{cases}
1, & \text{if both } t_{\text{from}} \text{ and } t_{\text{to}} \text{ have Roads, or unit travels along river} \\
C_{\text{terrain}}(t_{\text{to}}) \times 3, & \text{otherwise}
\end{cases}$$

Where base terrain MP costs queried from assets:
- Plains, Prairie, Grassland, Savannah, Tundra, Desert: $1$ MP ($3$ sub-points)
- Forest (all variants): $2$ MP ($6$ sub-points)
- Hills: $2$ MP ($6$ sub-points)
- Mountains: $3$ MP ($9$ sub-points)
- Swamp, Marsh: $2$ MP ($6$ sub-points)
- Road: $\frac{1}{3}$ MP ($1$ sub-point)
- Minor/Major River: $\frac{1}{3}$ MP ($1$ sub-point) along river course

#### Guaranteed 1-Step Rule
If a unit possesses $S > 0$ sub-points at the start of a move into an adjacent passable tile, the move is always permitted, even if the destination terrain cost exceeds remaining sub-points ($C > S$). In this case, all remaining sub-points are expended:

$$S \leftarrow \max(0, S - C)$$

#### Passability Constraints & High Seas Boundary
- **Naval Units:** Passable only on Ocean, Sea Lane, Lake, or friendly coastal colony harbors.
- **High Seas & Transatlantic Boundary:** Ships navigating onto `SeaLane` tiles in `Map` Layer 0 along the ocean edges receive the order/prompt to sail to Europe (`GAME.TXT @SAILHOME`), while coarse global naval and overland connectivity are persisted in `TailData::seaCoarseConnectivity[15][18]` and `TailData::landCoarseConnectivity[15][18]`.
- **Optimal High Seas Departure (`Go To Port -> Europe` & Trade Routes):** `MovementSystem::findBestSeaLaneForEurope` runs a naval Dijkstra search from the ship's current position across reachable water tiles and evaluates total turns to Europe for every reachable `SeaLane` tile:
  $$\text{Total Turns}(s) = \text{MapTurns}(g(s), S_{\text{rem}}, S_{\text{max}}) + \text{TransitTurns}(s)$$
  where $\text{TransitTurns}(s) = 2$ for Atlantic (eastern) sea lanes and $4$ for Pacific (western, Layer 1 `0x20` or $x < \text{mapWidth} / 2$) sea lanes — reduced to $2$ once **Ferdinand Magellan** joins the Continental Congress (alongside his $+1$ ship MP bonus). Ties break by shorter naval path cost $g(s)$, then Manhattan distance.
- **Land Units:** Passable on land tiles (including mountains, hills, plains, forests). Cannot enter open water unless boarding a friendly naval transport occupying the target tile.
- **Wagon Trains:** Impassable on Mountains unless the mountain tile has a completed Road improvement.

---

### 10.2 A* Pathfinding Engine
The pathfinding engine implements an 8-directional A* search on the $58 \times 72$ map grid.

- **Movement Cost ($g(n)$):** Evaluates terrain sub-point costs dynamically via `MovementSystem::calculateMovementCost`.
- **Heuristic ($h(n)$):** Uses the Octile Distance heuristic:
  $$h(n) = \max(\Delta x, \Delta y) + (\sqrt{2} - 1)\min(\Delta x, \Delta y)$$
- **Multi-Turn Traversal:** Estimated turns for a path $\mathcal{P} = \langle v_0, v_1, \dots, v_k \rangle$:
  $$\text{Turns} = \left\lceil \frac{\sum_{i=1}^k C(v_{i-1}, v_i)}{S_{\text{max}}} \right\rceil$$

---

### 10.3 Fog of War & Sight Radius
Fog of war is maintained on Layer 3 of the map grid as a bitmask in the upper nibble where bit $p = (0\text{x}10 \ll \text{nation})$ indicates visibility for European nation $p \in [0, 3]$ (English: bit 4 `0x10`, French: bit 5 `0x20`, Spanish: bit 6 `0x40`, Dutch: bit 7 `0x80`).

#### Sight Radius Determination
$$R_{\text{sight}}(u) = \begin{cases}
2 \text{ tiles } (5 \times 5 \text{ bounding box}), & \text{if } u \text{ is Scout / Seasoned Scout or owner has } \textit{Hernando de Soto} \\
1 \text{ tile } (3 \times 3 \text{ bounding box}), & \text{for standard units and ships}
\end{cases}$$

Upon unit positioning or step completion, all tiles within $R_{\text{sight}}$ are tagged into the Layer 3 bitmask. The first sighting of a New World land tile by a European player triggers the `discoveryOfTheNewWorld` state event and fanfare.

#### Procedural New World Map Generation (`VICEROY.EXE:0x63d5c..0x657bc`, `0x753d6..0x7542a`)
When starting a `NewWorld` or `CustomWorld` game, `NewGameScreen` resolves the active `IMapGenerator` strategy from `MapGeneratorRegistry::createDefault()` (defaulting to `ClassicDosMapGenerator`, "classic_dos") and delegates shared engine invariants to `MapPostProcessor::finalize`:
- **Customization vs. Randomized Defaults:**
  - `CustomWorld`: user selects `LandMass` (`0..2`: Small/Medium/Large), `LandForm` (`0..2`: Archipelago/Normal/Continents), `Temperature` (`0..2`: Cold/Temperate/Warm), and `Climate` (`0..2`: Arid/Normal/Wet`), with the hidden 5th terrain erosion/smoothing parameter `age` stored in `MapGenParams::extraParams` (default `1`).
  - `NewWorld` (uncustomized): `ClassicDosMapGenerator::createRandomParams` rolls `randRange(0, 3)` independently for all 5 parameters (`landMass`, `landForm`, `temperature`, `climate`, `age`), matching `VICEROY.EXE` (`0x753de`).
- **Configurable World Dimensions & Scaling:** `MapGenParams` accepts `(width, height)` clamped to `[MIN_MAP_*, MAX_MAP_*]` (currently passed as classic `58 × 72`). Land target weight `(landForm + landMass + 1) * 320 * areaScale`, erosion iterations `(age + 1) * 800 * areaScale`, river targets `(climate + landMass + 2) * 4 * areaScale`, polar Arctic scatter `40 * width / 58`, and latitude bands scale proportionally with map area and height (`yNorm = y * 72 / height`).
- **11-Stage Pipeline + Shared `MapPostProcessor`:** `ClassicDosMapGenerator` runs Stages 0–8 (seed/Ocean init, landmass random walks + island fill, $2\times2$ anti-pinch smoothing, latitude/temperature biomes & elevation, W→E / E→W moisture & mountain rain-shadow passes with decay ceiling `max(1, 7 - 2 * climate)`, random-walk erosion & interior mountain softening `tile &= 0x5F`, forest placement, river/`0xC0` Major River carving, polar passage & Arctic caps) and calls `MapPostProcessor::finalize` for Stages 9–10 (eastern/western Sea Lanes `0x1A` + 3-tile coastal Ocean buffer, polar `0x18` borders, Hills/Mountain forest stripping & `LightForest` normalization, Layer 2 contiguous region IDs `0xF0 | regionId`, Layer 1 Pacific Ocean `0x20` & open-ocean fishery suppression `0x04`, `TailData` seeds, and `recomputeTailConnectivity()`).

#### Native Tribes, Villages, Braves & Land Ownership (`VICEROY.EXE:0x658ec..0x66132`, `0x46bb8..0x46c5e`, `0x5d889`)
After map generation or loading `AMER2.MP`, `TribePlacementSystem::populateTribes` initializes all 8 Indian nations (`IndianRelationsData[0..7]`):
- **America (`isAmericaMap == true`):** Places villages from `TRIBE.TXT` (`GameData::getTribeDispersal`) with MS-DOS jitter/spacing checks; falls back cleanly to procedural placement if dispersal tables are absent.
- **Random Worlds (`isAmericaMap == false`):** Places up to 8 tribal capitals over a $5\times5$ coarse grid (western preference for Inca/Aztec in early attempts, scaling distances with $\sqrt{\text{areaScale}}$) and expands subordinate villages outward around capitals (scaling cap with map area up to `Colonize::MAX_TRIBES`), rejecting Desert (`1`), Swamp (`7`), Hills/Mountains (`0x20`/`0xA0`), and Arctic/Water.
- **Populations, Braves & Treasuries:** Village `population = 3 + 2 * techLevel` (Inca $9$, Aztec $7$, Woodland/Arawak $5$, Nomadic $3$), `mission = -1`, Layer 1 settlement flag `0x02`. Each village spawns $1$ starting `UnitType::Brave` nearby on the same continent (Layer 1 unit flag `0x01`) and adds `techLevel` gold per Hills/Mountain tile within its $5\times5$ vicinity to `IndianRelationsData::tribalGoldTreasury`.
- **Tribal Land Ownership (Layer 2 Upper Nibble `4..11`):** Every village claims its own tile and nearby same-continent unowned (`0xF0`) land (Chebyshev radius $1$ for subordinate villages; `dx, dy in [-2, 2]` with Manhattan distance $\le 3$ around capitals), preserving distant wilderness (`0xF0`) for Lost City Rumors. Starting Braves claim their spawn tile, and `MovementSystem::executeMove` claims unowned non-Arctic land tiles as Braves patrol (`claimUnownedLandForTribe`) without overwriting European colonies or rival tribes.
- **Arctic Polar Passability (`0x18`):** `MovementSystem::isWaterTile` treats `0x18` (`Sea` mask with `TerrainType == 0`) as solid Arctic ice rather than navigable ocean, blocking ships while allowing land movement at `NAMES.TXT @OTHER` `Arctic` cost ($2\text{ MP}$).

#### New Game Starting Expedition, Sea-Lane Placement & Initial Reveal (`VICEROY.EXE:0x657ea..0x658ca`, `0x74f68..0x750ba`, `0x41a60..0x41c8b`)
At the start of a new game (`1492`), `NewGameSetupSystem::initializeStartingExpeditions` initializes each active European power (`0..3`):
- **Starting Units & Nation Traits:**
  - **Ship:** `UnitType::Merchantman` ($4$ holds) for the Netherlands (`Nation::Dutch`); `UnitType::Caravel` ($2$ holds) for England, France, and Spain (`order = kOrderNone`, `moves = 0`).
  - **Pioneer (boarded, `kOrderSentry`):** `UnitType::Pioneer` with $100$ tools (`cargoHold[5] = 100`); innate profession `HardyPioneer` for **France** (`Nation::French`), `FreeColonist` otherwise.
  - **Soldier (boarded, `kOrderSentry`):** `UnitType::Soldier`; innate profession `VeteranSoldier` if **(human player on `Discoverer` or `Explorer`) OR (`Nation::Spanish` at any difficulty, human or AI)**, `FreeColonist` otherwise.
- **4-Band Westernmost Sea-Lane Placement:**
  - Each nation is assigned a distinct latitude band $b \in \{0, 1, 2, 3\}$ at $y = \operatorname{clamp}(\lfloor \text{mapHeight} / 5 \rfloor \cdot (b + 1), 1, \text{mapHeight} - 2)$ (rows `14, 28, 42, 56` on $58 \times 72$ maps). On Random Worlds (`isAmericaMap == false`), the human player is restricted to middle bands $\{1, 2\}$.
  - Starting at $x = \text{mapWidth} - 2$ (`56`), if the tile is a Sea Lane, the scan walks west until leaving the Sea Lane and steps back east $+1$ onto the westernmost Sea Lane square (falling back to `MovementSystem::findHighSeasArrivalTile` clamped inside `[1, mapWidth - 2]` when no Sea Lanes exist). The coordinates are stored in `NationData::lastSeaLaneX/Y`.
- **Turn-0 Arrival & Initial Map Reveal:**
  - All 4 expeditions start in `EuropeTransitState::ExpectedSoonInAmerica` (`gotoX/Y = lastSeaLaneX/Y`); the human ship arrives immediately on Turn 0 (`findHighSeasArrivalTile`), becomes the active unit with the viewport centered on it, and reveals its ordinary $R_{\text{sight}} = 1$ ($3 \times 3$) line of sight via `FogOfWarSystem::revealTilesAround`. AI expeditions arrive on Turn 1 via `TurnSystem::advanceTurn`.

#### Turn-0 Gold, Market Prices, Market Volumes & Dock Recruits (`VICEROY.EXE:0x363aa..0x36643`, `0x74d76..0x74d99`)
- **Starting Gold (`GameState::initializeNations`):** Assigned only to the human player (`1000` on Discoverer, `300` on Explorer, `0` on Conquistador/Governor/Viceroy); AI powers always start with `0` gold.
- **European Market Prices & Volumes (`NewGameSetupSystem::initializeEconomyAndRecruits`):**
  - Shared `SaveGameHeader::europeMarketVolume[0..15]` is seeded randomly in $[600, 999]$ per commodity.
  - Starting prices `NationData::trade.euroPrice[0..15]` are rolled uniformly within $[\text{startPriceLow}, \text{startPriceHigh}]$ from `NAMES.TXT @CARGO` and initialized identically across all 4 European powers.
  - King's initial European war country (`kingWarOrIndepYearMod100`) is rolled in $[1, 8]$ (`kingWifeOrIndepCentury = 0`).
- **Initial Dock Recruits & Father PRNG (`NationData::recruit[0..2]`, `fatherOfferState/Offset`):**
  - `fatherOfferState` is rolled in $[1, 32]$ and `fatherOfferOffset` in $[0, 31]$.
  - Base slots per nation (`d = difficulty 0..4`): `recruit[0]` = `Criminal` (`d == 4`) else `Ind. Servant`; `recruit[1]` = initial recruit roll (`allowSpecialists = (d < 3)`); `recruit[2]` = initial recruit roll (`allowSpecialists = true`). Initial rolls with specialists enabled use $20\%$ Criminal / $25\%$ Servant / $30\%$ Colonist / $25\%$ specialist (`europeCost > 0` in `NAMES.TXT @JOB`); without specialists, $25\%$ Criminal / $35\%$ Servant / $40\%$ Colonist.
  - Difficulty & nation overrides: Discoverer human overrides slots `[0..2]` to `[Carpenter, Farmer, Scout]`; Explorer human overrides `[1..2]` to `[Farmer, Scout]`; Spain (`Nation::Spanish`, human or AI) always receives `Missionary` in slot `0`.

#### Fog of War Shroud & Edge Blending Pipeline
Unexplored tiles for the human player (`(vis & (0x10 << humanNation)) == 0`) are rendered on the map viewport using the authentic DOS visual pipeline (Pass 8):
1. **Base FoW Tile Rendering:** Each shrouded tile is drawn using sprite 148 (1-indexed 149) of `PHYS0.SS` (`PhysMisc::FogOfWar`), which provides the authentic deep ocean shroud pattern over a solid black backing.
2. **One-Way Biome Edge Blending:** For each orthogonal neighbor ($\text{dir} \in \{\text{North, East, South, West}\}$):
   - If the neighbor tile is revealed/explored (`(neighborVis & playerMask) != 0`), the neighbor's base terrain biome (`TileRenderer::getTerrainTileIndex`) is blended onto the edge of the Fog of War tile using the directional dither masks from `PHYS0.SS` (`PhysSpecial::BlendNorth`..`BlendWest`, indices 104–107).
   - **One-Way Blending Rule:** No fog of war is ever blended onto the opposing visible tile; visible tiles retain crisp, unobstructed boundaries while the surrounding shroud smoothly incorporates adjacent terrain.

---

### 10.4 Pioneer Terrain Improvements
Pioneers (colonists equipped with 100 Tools) perform overland engineering improvements according to strict work turn quotas:

| Improvement | Order Key | Work Turns Required ($T_{\text{req}}$) | Tools Deducted | Outcome |
| :--- | :---: | :---: | :---: | :--- |
| **Build Road** | `R` | $3$ turns | $20$ tools | Sets Layer 1 road bitmask (`0x08`); connects colony road network |
| **Plow Field** | `P` | $5$ turns | $20$ tools | Sets Layer 1 plow bitmask (`0x40` / `0x20`); $+1$ Food / Cash crop tile yield |
| **Clear Forest** | `P` | $8$ turns | $20$ tools | Converts forest tile to unforested base; delivers $20$ Lumber to nearest colony; **land cannot be re-forested** |

- **Hardy Pioneer Bonus:** Units with innate `Profession::HardyPioneer` complete improvements at double speed ($T_{\text{req}} \leftarrow \lceil T_{\text{req}} / 2 \rceil$).
- **Tool Depletion:** Upon completing work, $20$ tools are deducted from the unit's tool pool stored in `UnitData::cargoHold[5]` (`getPioneerTools()` / `setPioneerTools()`). When tools drop below $20$ (reaching $0$), the unit reverts to `UnitType::Colonist` while preserving innate `profession` (such as `HardyPioneer`).

---

### 10.5 Transport Chains & Field Operations
- **Cargo / Passenger Holds:**
  - Caravel / Privateer: $2$ holds
  - Merchantman / Frigate: $4$ holds
  - Galleon / Man-O-War: $6$ holds
  - Wagon Train: $2$ holds
- **Transport Chain Traversal:**
  Transports and co-located units maintain an intrusive doubly-linked list (`nextUnitIdx`, `prevUnitIdx`). Traversal uses bidirectional breadth-first search starting from the carrier, never traversing across another naval unit. In colonies, the chain links all units present on the colony tile; units in the settlement without `kOrderSentry` (`order != 1`, such as free colonists or military units with `order == 0`) are ground colony units stationed in the settlement and are not passengers aboard docked ships, even if linked on the tile chain. In MS-DOS binary semantics, `holdsOccupied` strictly counts active compacted commodity slots (`0..holdsOccupied-1`), whereas passenger occupancy is derived from `transportChain` (`MovementSystem::getTotalUsedHolds`).
- **Boarding:**
  - **Field Move:** Moving a land unit onto an adjacent ocean tile containing a friendly naval transport with open holds loads the passenger (`unit->order = kOrderSentry`, linked into `transportChain`; `holdsOccupied` remains dedicated to commodity cargo bays).
  - **Colony / Port:** In `ColonyScreen`, selecting a military unit and clicking a docked ship loads the unit into the ship's hold.
- **Synchronous Passenger Movement:**
  When a naval transport moves via `MovementSystem::executeMove` or multi-turn GoTo drag movement, all contained units (`getContainedUnits`) are moved synchronously to the destination `(toX, toY)` with their movement points preserved ($S_{\text{passenger}} \leftarrow S_{\text{passenger}}$).
- **Map Viewport Rendering & Selection Suppression:**
  Units aboard a carrier (`MovementSystem::getCarrierUnitIndex(state, unitIndex) >= 0`) are suppressed from standalone map piece rendering in `MapViewportWidget::renderUnits` and are excluded from map mouse-click selection/cycling (`handleMouseClick`).
- **Multi-Ship Co-Location:**
  When multiple friendly ships occupy the same tile, each ship strictly moves only the units associated with its own transport chain. Sentry units belonging to one ship will not be moved by or transferred to another ship.
- **Disembarkation:**
  Disembarking onto an adjacent land tile or into a colony unlinks the unit from the transport chain, sets `order = kOrderNone`, and exhausts remaining movement points ($S \leftarrow 0$), without altering commodity-only `holdsOccupied`.
- **Coastal Landfall Prompt & Passenger Activation:**
  When a naval transport with embarked units attempts to move into an eligible coastal land tile (via directional input or GoTo move order), the ship sails to the adjacent water tile and triggers the landfall prompt featuring the Exploration Advisor portrait (`MSS3.SS`):
  $$\text{Dialog} = \begin{cases} \text{@LANDFALL2}, & \text{if tile has river and } \neg\text{allowRiverNavigation} \\ \text{@LANDFALL}, & \text{otherwise} \end{cases}$$
  - **Landfall Eligibility & Exceptions:** Landfalls can only be made on coastal land tiles (`hasShore`). Landfalls **cannot** be made onto foreign colonies (`col.nation != ownerNation`) or Indian settlements (`TribeData` at `(x, y)`).
  - **Option 0 ("Stay With Ships"):** No state change occurs; the transport remains on the adjacent water tile.
  - **Option 1 ("Make Landfall"):** Embarked units aboard have their orders cleared from sentry ($\text{order} \leftarrow \text{kOrderNone}$), and the first passenger unit is activated and automatically moves/disembarks onto the target land tile ($\text{activeUnit} \leftarrow \text{passenger}_0$, disembarking and consuming all movement points). Subsequent turn completions or wait/skips sequentially cycle through the remaining passenger units until all have acted.
- **River Navigation Flag:**
  A configurable gameplay flag (`isRiverNavigationAllowed()`, default `false`) governs whether ships can traverse river tiles or must make landfall using `@LANDFALL2`. (TODO: configurable gameplay option for future expansions).

---

### 10.6 Lost City Rumors & Historical Discoveries
Lost City Rumors appear on land tiles where the pseudo-random seed equation evaluates to one of the canonical rumor patterns:

$$r(x, y) = \left( x + 64 \cdot \text{lcr} + 68 \cdot \text{prime} + \left\lfloor \frac{y}{4} \right\rfloor \cdot 12 \right) \pmod{128}$$

Matching against pattern $[2, 19, 96, 113]$ corresponding to $y \pmod 4$.

#### Exploration Resolution Table
Upon entering an unvisited rumor tile (Layer 2 nibble $= 0x0F$), the exploration advisor presents the outcome using authentic `GAME.TXT` dialog boxes, the authentic exploration advisor portrait (`MSS3.SS`, a $149\times95$ fur trapper figure holding a musket horizontally), and sound effects:

| Outcome Code | Dialog Name | Description & Gameplay Effects | Sound Track | Placeholders / Artifacts |
| :---: | :--- | :--- | :---: | :--- |
| **1** | `@LOSTCITY1` | **Fountain of Youth**: European docks swell with religious pilgrims and immigrants. Triggers `WoodcutScreen(WoodcutEvent::FountainOfYouth)` (first discovery) and an interactive recruitment wave of **8 free colonists** via `@LOSTCITY0` selection dialogs from the European recruitment pool (`recruit[0..2]`). Refilled slot rolls authentic probabilities (20% Petty Criminal, 25% Indentured Servant, 30% Free Colonist, 25% Specialists; Brewster excludes Criminals and Servants, rolling 55% Free Colonist, 45% Specialists). 0 gold charged, no recruit penalty incremented, and each chosen colonist is placed directly on the European dock (`EuropeTransitState::Docks`) with the default Sentry order (`order = 1`). | `55` (`0x37`) | Fountain of Youth fanfare |
| **2** | `@LOSTCITY2` | **Seven Cities of Cibola**: Massive treasure cache ($1,000$–$5,000$ gold). Spawns a loaded Treasure Train unit on the tile. | `60` (`0x3c`) | `%NUMBER1$` (Gold amount) |
| **3** | `@LOSTCITY3` | **Ruins of Lost Civilization**: Modest ancient treasure ($100$–$500$ gold) deposited directly into national treasury. | — | `%NUMBER0$` (Gold amount) |
| **4** | `@LOSTCITY4` | **Indian Burial Mounds (Choice)**: Prompts 2 options: Option 0 "Let us search for treasure!" (escalates Indian alarm massively, then resolves burial outcome), Option 1 "Stay clear of those!" (nothing happens). | `51` (`0x33`) | Follow-up `@BURIAL1..3` on Option 0 |
| **5** | `@LOSTCITY5` | **Unit Vanished**: Exploring unit disappears without a trace (unit removed from game state). | — | Unit eliminated |
| **6** | `@LOSTCITY6` | **Nothing But Rumors**: False lead; unit survives unharmed with zero treasure found. | — | None |
| **7** | `@LOSTCITY7` | **Friendly Chief Gift**: Friendly native chief presents a gift of trinkets and beads ($50$–$200$ gold into treasury). | — | `%NUMBER0$` (Gold amount) |
| **8** | `@LOSTCITY8` | **Holy Shrines Trespass**: Unit loots sacred shrines ($100$–$300$ gold into treasury), slightly increasing local tribal alarm. | — | `%NUMBER0$` (Gold amount) |
| **9** | `@LOSTCITY9` | **Colony Survivors**: Discovers desperate survivors from a failed former colony; spawns a new free Colonist unit. | — | New Colonist unit |
| **10** | `@SCREWED` | **Sacred Burial Ambush (No Choice)**: Unit trespasses on sacred tribal burial grounds (`%STRING0` = tribe name). Immediately escalates Indian alarm and destroys the exploring unit. | `51` (`0x33`) | Unit eliminated (`@SCREWED`) |

#### Burial Ground Follow-Up Outcomes
When searching burial mounds (`@LOSTCITY4` Option 0), a secondary outcome dialog is triggered:

| Dialog Name | Title & Outcome | Gameplay Effects | Placeholders |
| :--- | :--- | :--- | :--- |
| `@BURIAL1` | **Cold and Empty** | No treasure found within the burial mounds. | None |
| `@BURIAL2` | **Small Trinkets** | Minor funerary trinkets found ($100$–$500$ gold into treasury). | `%NUMBER0$` (Gold amount) |
| `@BURIAL3` | **Incredible Treasure** | Massive treasure discovered ($1,000$–$3,000$ gold); spawns a Treasure Train unit on the tile. | `%NUMBER1$` (Gold amount) |

#### Hernando de Soto Immunity
When *Hernando de Soto* is elected to the Continental Congress:
- All negative outcomes (`@LOSTCITY4`, `@LOSTCITY5`, `@LOSTCITY8`, `@SCREWED`) are completely eliminated from the random selection pool.
- Explorations always resolve to positive discoveries (Fountain of Youth, Cibola treasure, ruins gold, friendly gifts, or colony survivors).
#### Advisor & Portrait Dialog Layout Positioning Math
In `VICEROY.EXE` (`0x6D1AE`–`0x6D320`), advisor associations are resolved from an internal lookup table mapping dialog entry names to advisor IDs (`0`..`5`) and assets (`MSS0.SS`..`MSS5.SS`):
- **`AdvisorType::Naval` (`MSS0.SS`, ID 0):** High seas navigation, naval combat, disbanding, routing, cargo overboard (`SAILHOME`, `SAILAWAY`, `SHIPCOMBAT`, `DISBANDSHIP`, `ROUTELOOP`, `OVERBOARD`, etc.).
- **`AdvisorType::Military` (`MSS1.SS`, ID 1):** Taxation, trade boycotts, continental congress, warfare, revolts, rebel majority (`TEAPARTY`, `INDEPENDENCE`, `KINGBUY`, `KINGMOBILIZE`, `REBELMAJORITY`, `REBELUNANIMOUS`, etc.).
- **`AdvisorType::Economic` (`MSS2.SS`, ID 2):** Court, European dock recruitment/training, treasury purchases, treaties, wars (`RECRUIT`, `PURCHASE`, `SUCCESSION`, `DECLAREWAR`, `SIGNTREATY`, `TRAINPROFESSION`, `NOTENOUGH`, etc.).
- **`AdvisorType::Exploration` (`MSS3.SS`, ID 3):** Landfalls, discovery, terrain improvements, rumors (`LANDHO`, `LANDFALL`, `LANDFALL2`, `NOPLOW`, `NOROAD`, `LOSTCITY0..9`, `BURIAL1..3`, etc.).
- **`AdvisorType::Religious` (`MSS4.SS`, ID 4):** Colony unrest, dead converts, missionary work, heresy, new colonist (`UNREST`, `DEADCONVERTS`, `MISSION0..3`, `HERESY0..1`, `NEWCOLONIST`, etc.).
- **`AdvisorType::Colony` (`MSS5.SS`, ID 5):** Colony construction & domestic alerts, warehouse overflows, spoilage, starvation, education, clear-cutting, raids (`BUILT`, `ALREADYHAVE`, `NEEDTOOLS`, `WAREHOUSEFULL`, `SPOIL1..4`, `CARGOREADY0..2`, `NOMOREWAGONS`, `CLEARCUT`, `KEEPSTOCKADE`, `RAIDSTORES..GOLD`, etc.).

Dialog layouts are determined by metadata stored in the sprite asset header (`animHeader` / MadsPack Item 0, words 7–9: `overlapY`, `alignment`, `overlapX`). Dialog frames are rendered first, and portraits are rendered on top, overlapping the upper boundary of the message box.

##### Vertical Positioning & Overlap Formula
Dialog frames maintain standard vertical centering on the $320 \times 200$ screen:
$$y_{\text{dialog}} = \left\lfloor \frac{200 - \text{height}_{\text{dialog}}}{2} \right\rfloor$$
Portraits are anchored directly above the dialog frame overlapping its upper edge:
$$y_{\text{portrait}} = y_{\text{dialog}} - \left(\text{height}_{\text{sprite}} - \text{overlapY}\right)$$
If $y_{\text{portrait}} < 2$ (portrait would clip the top screen border), both components are shifted down by $\Delta y = 2 - y_{\text{portrait}}$:
$$y_{\text{portrait}} \gets 2, \quad y_{\text{dialog}} \gets y_{\text{dialog}} + \Delta y$$

##### Horizontal Alignment & Overlap Formulas
Standard dialog frames center horizontally: $x_{\text{dialog}} = \lfloor \frac{320 - \text{width}_{\text{dialog}}}{2} \rfloor$.
- **Left-Aligned (`alignment = 0`, e.g., Naval Advisor `MSS0.SS`):**
  $$x_{\text{portrait}} = x_{\text{dialog}} - \text{overlapX}$$
  If $x_{\text{portrait}} < 2$, shift both right by $\Delta x = 2 - x_{\text{portrait}}$.

- **Centered (`alignment = 1`, e.g., Foreign `MSS2.SS`, Exploration `MSS3.SS`, Religious `MSS4.SS`, Colony `MSS5.SS`):**
  $$x_{\text{portrait}} = \left\lfloor \frac{320 - \text{width}_{\text{sprite}}}{2} \right\rfloor$$

- **Right-Aligned (`alignment = 2`, e.g., Military Advisor `MSS1.SS`, English Mayor `MYR0.SS`):**
  $$x_{\text{portrait}} = x_{\text{dialog}} + \text{width}_{\text{dialog}} - \text{width}_{\text{sprite}} + \text{overlapX}$$
  If $x_{\text{portrait}} + \text{width}_{\text{sprite}} > 318$, shift both left by $\Delta x = (x_{\text{portrait}} + \text{width}_{\text{sprite}}) - 318$.

##### Advisor Layout Parameters Reference Table
| Asset | Figure Description | Sprite Size | Alignment | $\text{overlapX}$ | $\text{overlapY}$ | Horizontal Visual Placement |
| :--- | :--- | :---: | :---: | :---: | :---: | :--- |
| `MSS0.SS` | Naval Advisor (Admiralty Uniform) | $75 \times 91$ | `0` (Left) | $71\text{ px}$ | $20\text{ px}$ | Overlaps left side of dialog box |
| `MSS1.SS` | Military Advisor (Soldier with Musket) | $72 \times 139$ | `2` (Right) | $55\text{ px}$ | $62\text{ px}$ | Overlaps right side of dialog box |
| `MSS2.SS` | Immigration / Court Advisor (Purple Beret & Feather) | $122 \times 84$ | `1` (Center) | $0\text{ px}$ | $6\text{ px}$ | Centered horizontally above dialog box |
| `MSS3.SS` | Exploration Advisor (Fur Trapper with Musket) | $149 \times 95$ | `1` (Center) | $0\text{ px}$ | $8\text{ px}$ | Centered horizontally above dialog box |
| `MSS4.SS` | Religious Advisor (Priest with Crucifix) | $93 \times 59$ | `1` (Center) | $0\text{ px}$ | $7\text{ px}$ | Centered horizontally above dialog box |
| `MSS5.SS` | Immigration / Labor / Colony Advisor (Puritan Woman) | $60 \times 68$ | `1` (Center) | $0\text{ px}$ | $6\text{ px}$ | Centered horizontally above dialog box |
| `MYR0.SS` | English Mayor | $96 \times 93$ | `2` (Right) | $87\text{ px}$ | $36\text{ px}$ | Overlaps right side of dialog box |
| `MYR1.SS` | French Mayor | $67 \times 85$ | `1` (Center) | $0\text{ px}$ | $7\text{ px}$ | Centered horizontally above dialog box |
| `MYR2.SS` | Spanish Mayor | $74 \times 73$ | `1` (Center) | $0\text{ px}$ | $13\text{ px}$ | Centered horizontally above dialog box |
| `MYR3.SS` | Dutch Mayor | $74 \times 68$ | `1` (Center) | $0\text{ px}$ | $12\text{ px}$ | Centered horizontally above dialog box |

---

### 10.7 Unit Movement Animation Pacing & Interpolation

Movement of active units between adjacent map tiles $(x_0, y_0) \to (x_1, y_1)$ follows a two-phase state machine: **Translation** followed by **Inter-Step Pause**.

#### Authentic MS-DOS Timer Architecture
In `VICEROY.EXE` (`FUN_1a0d_01d7` / `FUN_1bf4_000e`), the engine reprograms 8253/8254 PIT Channel 0 with divisor 1960 (`0x07A8`):
$$f_{\text{PIT}} = \frac{1,193,182\text{ Hz}}{1,960} \approx 608.766\text{ Hz} \quad (\tau_{\text{tick}} \approx 1.64267\text{ ms})$$

Animation step pacing is driven by timer tick increments:
- **Standard Frame Increment:** $+20\text{ ticks}$ (`0x0014`) $\implies \Delta t_{\text{step}} = 20 \times 1.64267\text{ ms} = 32.85\text{ ms}$. Units slide pixel by pixel across the 16 pixels of the $16\times16$ tile:
  $$T_{\text{trans, standard}} = 16 \times 32.85\text{ ms} \approx 525.6\text{ ms} \approx 0.500\text{ s}$$
- **Fast Piece Slide Increment (`GameOptions::fastPieceSlide`, bit `12`):** Enabled via `@GAMEOPTIONS` option 2 (`GameOptions` bit 12), piece translation steps in 2-pixel strides (8 steps) or with halved delay:
  $$T_{\text{trans, fast}} = 8 \times 32.85\text{ ms} \approx 262.8\text{ ms} \approx 0.250\text{ s}$$

#### Translation Duration
$$T_{\text{trans}} = \begin{cases} 
0.250\text{ s } (250\text{ ms}), & \text{if "Fast piece slide" option is enabled} \\
0.500\text{ s } (500\text{ ms}), & \text{standard default}
\end{cases}$$

During the translation phase ($0 \le t \le T_{\text{trans}}$), the unit's floating-point tile coordinates $(x(t), y(t))$ are linearly interpolated:
$$\alpha(t) = \min\left(1.0, \frac{t}{T_{\text{trans}}}\right)$$
$$x(t) = x_0 + (x_1 - x_0) \cdot \alpha(t)$$
$$y(t) = y_0 + (y_1 - y_0) \cdot \alpha(t)$$

#### Inter-Step Pause
Upon reaching $\alpha(t) = 1.0$, the move is executed in `GameState` (movement points consumed, fog of war revealed, Lost City rumors triggered). The unit then enters the pause phase, derived from 120 timer ticks (`0x0078`):
$$T_{\text{pause}} = 120 \times 1.64267\text{ ms} = 197.12\text{ ms} \approx 0.200\text{ s } (200\text{ ms})$$

- If remaining movement points exist and further path steps remain (e.g. multi-step GoTo order), the next tile translation initiates after $T_{\text{pause}}$ expires.
- If no moves remain or the destination is reached, the animation completes and normal unit cycling resumes.
- All pacing constants are defined centrally in [`MovementAnimationConstants.h`](../src/viceroy/include/game/MovementAnimationConstants.h).

---

## 11. Combat Resolution & Loss Hierarchy

### Combat Strength Calculation
$$\text{Effective Attack} = \text{Base Attack} \times \prod (1 + \text{Bonus}_{\text{att}})$$
$$\text{Effective Defense} = \text{Base Defense} \times \prod (1 + \text{Bonus}_{\text{def}})$$

### Modifiers

| Modifier | Condition | Value |
| :--- | :--- | :--- |
| **Attack Bonus** | Land unit attacking in wilderness (surprise attack advantage, manual p. 37) | $+50\%$ |
| **Mounted Charge** | Mounted cavalry (Dragoon, Continental/Tory Cavalry, Mounted Brave/Warrior) attacking in open terrain | $+50\%$ |
| **Veteran Status** | Veteran Soldier / Veteran Dragoon (`profession == 21` or `23`) | $+50\%$ ($1.5\times$) |
| **Artillery vs Colony / Open** | Artillery attacking settlement or open ground | $+100\%$ |
| **Spain Bonus** | Spanish units attacking Indian settlement or units | $+50\%$ |
| **Terrain Defense** | Forest / Hills / Mountains / Swamp | $+50\% / +100\% / +150\% / +50\%$ |
| **Fortified Unit** | Order 6 (`kOrderFortified`, after 1 turn of preparation) | $+50\%$ (Order 5 gives $+0\%$, Order 6 gives $+50\%$ and dark tone nation 'F' badge) |
| **Fortifications** | Stockade / Fort / Fortress | $+100\% / +150\% / +200\%$ |
| **Artillery in Defense** | Artillery defending inside settlement/fort | $+100\%$ (negated if fortress breached) |
| **Artillery vs Indian Raids** | Artillery defending inside fortified colony against native raid | $+75\%$ (manual p. 132) |
| **Ambush Bonus** | Indian brave attacking in rough terrain (forest/hills/mountains) against European non-scout | $+$Terrain Defense Bonus (Scouts are immune, manual pp. 37, 126) |
| **Francis Drake Trait** | Francis Drake in Congress: Privateer combat bonus | $+50\%$ on attack and defense |
| **Fatigue Penalty** | Attacking unit with $< 1$ full MP remaining | Proportional penalty up to $-100\%$ on attack strength (triggers `@HALF` confirmation when Combat Analysis is disabled) |

### Outcome Probability
The probability that the Attacker defeats the Defender:

$$P(\text{Attacker Wins}) = \frac{\text{Effective Attack}}{\text{Effective Attack} + \text{Effective Defense}}$$

### Unit Loss & Demotion Cascade

```
[Veteran Dragoon] -> (Loss) -> [Veteran Soldier] (Horses lost)
[Veteran Soldier] -> (Loss) -> [Free Colonist / Specialist] (Muskets lost)
[Armed Colonist]  -> (Loss) -> [Unarmed Colonist]
[Unarmed Colonist]-> (Loss) -> [Captured as Prisoner / Slain]
[Wagon Train]     -> (Loss) -> [Captured by European victor (@WAGONCAPTURE) or looted/destroyed by Indians (@LOOTWAGONS)]
[Treasure Train]  -> (Loss) -> [Captured / Plundered by victor (@LOOTCAPTURE)]

[Artillery]       -> (Loss) -> [Damaged Artillery]
[Damaged Art.]    -> (Loss) -> [Destroyed]

[Naval Ship]      -> (Loss) -> [Damaged; sent to nearest colonial drydock or home European port for repairs]
[Privateer]       -> (Loss) -> [Sunk permanently]
```

### Battlefield Promotions (George Washington Trait)
- Without George Washington: regular non-veteran soldiers/dragoons that win battles have a standard probabilistic chance to promote to Veteran status.
- With **George Washington** in Continental Congress: Any non-veteran Soldier or Dragoon winning a battle is **guaranteed ($100\%$ probability)** to receive promotion to Veteran Soldier or Veteran Dragoon immediately.

### Native American Weapon & Horse Seizure (Manual p. 85; `GAME.TXT` `@INDIANWIN1`, `@INDIANWIN2`)
- When a native Indian brave defeats an armed European military unit, the braves capture the fallen soldiers' weapons or mounts and promote immediately:
  - **Defeating Infantry (Soldier / Tory Regular / Continental Army):**
    - Muskets are seized! Triggers `@INDIANWIN1` (`{%STRING0} ambush {%STRING1 %STRING2} near %STRING3! {Muskets} seized by %STRING4 braves!`).
    - An unarmed **Brave** promotes to **Armed Brave** (`UnitType::ArmedBrave`).
    - A **Mounted Brave** promotes to **Mounted Warrior** (`UnitType::MountedWarrior`).
  - **Defeating Cavalry (Dragoon / Tory Cavalry / Continental Cavalry):**
    - Horses are seized! Triggers `@INDIANWIN2` (`{%STRING0} ambush {%STRING1 %STRING2} near %STRING3! {Horses} seized by %STRING4 braves!`).
    - An unarmed **Brave** promotes to **Mounted Brave** (`UnitType::MountedBrave`).
    - An **Armed Brave** promotes to **Mounted Warrior** (`UnitType::MountedWarrior`).
  - **Colony Warehouse Raids:**
    - When native war parties raid a settlement with population $> 1$, they inspect the warehouse stock:
      - If the warehouse has $\ge 25$ muskets, 25 muskets are plundered and equipped (Brave $\to$ Armed Brave / Mounted Warrior).
      - If the warehouse has $\ge 25$ horses, 25 horses are plundered and equipped (Brave $\to$ Mounted Brave / Mounted Warrior).

### Colony Sieges & Paul Revere Minuteman Response
- When a colony is attacked, the engine evaluates all friendly garrison units on the tile to select the strongest defender based on base defense, fortification bonuses, and terrain.
- If the settlement possesses no military defenders (Soldier, Dragoon, Artillery, Continental Army/Cavalry, Tory Regular/Cavalry) and **Paul Revere** is in Congress:
  - If warehouse muskets $\ge 50$ (`colony.stock[15] >= 50`, `CargoType::Muskets`):
    - An unarmed colonist automatically equips 50 muskets from the warehouse stock and defends as an armed Soldier minuteman. Warehouse muskets decrement by 50.

### Coastal Fort & Fortress Bombardment
- When a hostile naval vessel enters or traverses any tile adjacent (Chebyshev distance $\le 1$, $\Delta x, \Delta y \in \{-1, 0, 1\}$) to a coastal colony equipped with a Fort (`stockade == 2`) or Fortress (`stockade == 3`), coastal artillery batteries automatically open fire (Official Manual p. 87):
  - **Zone of Patrol:** Hostile vessel progress is slowed or halted; entering the battery's zone of patrol immediately expends all remaining movement points (`ship->moves = maxMoves`).
  - **Intrinsic Battery Strength:**
    - Fort Battery: Base Attack 8.
    - Fortress Battery: Base Attack 12.
  - **Stationed Artillery Bonus:** All forts have intrinsic artillery, but stationed artillery units greatly boost strength. Each non-damaged friendly garrisoned Artillery unit adds:
    - $+4$ attack strength to a Fort.
    - $+6$ attack strength to a Fortress.
  - **Defending Ship:** Base Defense from `NAMES.TXT @UNIT` (Frigate 16, Man-O-War 24, Merchantman 6, Privateer 8, Caravel 2, Galleon 10).
  - **Dialog & Audio Feedback:**
    - If vessel damaged: triggers `@SHIPDAMAGE` dialog (`{%STRING0 %STRING1} damaged! Ship returns to {%STRING2} for repairs.`), plays `ShipDamaged` sound, and relocates damaged ship to European home port docks for repairs.
    - If Privateer sunk: triggers `@SHIPSUNK` dialog (`{%STRING0 %STRING1 sunk} by %STRING2 %STRING3!`), plays `ShipSinking` sound, and unit is destroyed.
    - If vessel survives without damage: triggers `@FORTFIRE` dialog (`{%STRING0} at {%STRING1} opens fire on {%STRING2 %STRING3}!`) and plays `NavalCannonBlast` sound.

### Privateer Commerce Raiding & High Seas Cargo Seizure
- Privateers fly pirate flags and are immune to peace treaty obligations (`CombatSystem::canAttackWithoutWar == true`).
- A Privateer can attack foreign merchant ships without declaring war.
- **Privateer Anonymity Policy (Manual pp. 86–87):**
  - Privateers operate under Letters of Marque and fly pirate (Jolly Roger) flags, never revealing their sponsoring nation in combat encounters, map inspection, or dialogs.
  - When a Privateer attacks, damages, or sinks another vessel (or is itself sunk, damaged, or fired upon by coastal batteries), its nation token is kept blank (`""`), ensuring the sponsoring country is never disclosed.
  - Resulting dialogs authentically render without country prefixes: `"English cargo of 100 Silver captured by Privateer!"`, `"English Merchantman sunk by Privateer!"`, `"Privateer sunk by English Frigate!"`, and `"Fortress at Portsmouth opens fire on Privateer!"`.
  - On the map and in the side panel, foreign Privateers display a black pirate badge with an `'X'` glyph and the title `"Privateer"` without a nationality prefix.
- **Cargo Seizure & Selection Hierarchy (Manual p. 86; `GAME.TXT` `@PICKACARGO` & `@CARGOCAPTURE`):**
  - All armed warships (Privateer, Frigate, Man-O-War) that defeat an enemy vessel carrying cargo can plunder commodities into their available empty cargo holds (`CombatSystem::getAvailableCargoHolds`).
  - **Player Cargo Selection (`@PICKACARGO`):** If the defeated ship is carrying more cargo holds than the victorious human player's vessel has empty holds, a modal selection dialog appears:
    - Title: `"Which cargo shall we capture?"` (from `GAME.TXT @PICKACARGO`).
    - Options: Enumerates each cargo type and amount present on the target vessel (e.g. `"100 Silver"`, `"100 Furs"`, `"50 Rum"`).
    - The chosen cargo is moved into the victor's first empty hold slot and removed from the target vessel.
    - If the victor still has available space and the target still has surplus cargo, `@PICKACARGO` prompts again until all holds are filled.
  - **Automatic Seizure:** If available cargo count $\le$ victor's empty holds, or if the victor is an AI nation, cargo is automatically transferred into the victor's holds without prompting (AI prioritizes commodities with highest bid values).
  - **Capture Notification (`@CARGOCAPTURE`):** Triggers `NavalCombat` audio and the authentic notification:
    `{%STRING0} cargo of {%NUMBER0 %STRING1} captured by {%STRING2 %STRING3}!`
    Tokens: `%STRING0`: Defeated nation, `%NUMBER0`: Plundered amount, `%STRING1`: Commodity name, `%STRING2`: Victor nation, `%STRING3`: Victor unit type name.

### Colony Capture, Inhabitants, Warehouses & Treasury Plunder
- **Colony Conquest & Settlement Allegiance (Manual p. 38):**
  - When an attacking army defeats all stationed military defenders and militia defending a colony, the attacking forces enter and capture the settlement intact:
    - **Victor Advance:** The victorious unit advances onto the captured colony tile.
    - **Warehouse Goods Preserved:** All stored commodities and goods in the settlement's warehouse (`col.stock[16]`) remain completely intact and become the property of the conquering nation.
    - **Inhabitants & Specialists Preserved:** All colonists, specialists, outdoor workers, indoor craftsmen, and farmers (`col.population`, `col.occupation[32]`, `col.profession[32]`, `col.tiles[8]`) remain in their jobs, switch their allegiance to the conqueror, and continue working diligently.
    - **Stationed Non-Combat Units:** Any friendly non-combat land units stationed on the colony tile (such as Wagon Trains and their loaded cargoes) transfer ownership to the conqueror (`u->owner = conquerorNation`).
    - **Territory Control:** All surrounding land tiles belonging to the victim colony (`layer 2`) are updated to the conqueror's national allegiance.
- **Ground-Truth Treasury Plunder Formula (Reverse-Engineered from `VICEROY.EXE` offsets `0x5da20`–`0x5dab0`):**
  $$\text{Plundered Gold} = \left\lfloor \frac{\text{Victim Nation Treasury} \times \text{Captured Colony Population}}{\text{Victim Total Empire Population}} \right\rfloor$$
  - `Captured Colony Population`: `col.population` of the captured settlement.
  - `Victim Total Empire Population`: The sum of `c.population` across **all** colonies owned by the victim nation immediately prior to the conquest.
  - **Single Colony Case:** If the victim nation possesses only 1 colony ($100\%$ population share), the conqueror plunders $100\%$ of the victim's national treasury!
  - **Multiple Colonies Case:** The conqueror plunders a strictly proportional population share of the victim's national treasury.
  - Deducts plundered gold from the victim's treasury and credits it to the conqueror's treasury.
- **Dialog & Token Sequence (`GAME.TXT` `@CAPTURED`):**
  - Triggers `@CAPTURED` dialog:
    `{%STRING0} march into {%STRING2}!  {%NUMBER0$} plundered!`
  - Tokens:
    - `%STRING0`: Nationality of conqueror (e.g. `"English"`).
    - `%STRING2`: Name of the captured colony (e.g. `"New Amsterdam"`).
    - `%NUMBER0$`: Plundered gold amount.
- **Native Raids & Colony Burning Policy (Manual pp. 38, 86; `GAME.TXT` `@INDIANBURNCOLONY` & `@INDIANSURPRISE`):**
  - Native American tribes never take ownership of European colonies.
  - When native war parties defeat all defenders stationed at a European settlement:
    - **Single-Colonist Settlement ($\text{Population} \le 1$):** Colony is burned to the ground (`@INDIANBURNCOLONY`: `{%STRING0} massacre {%STRING1} colonists at {%STRING3}! Colony burned to the ground! King demands explanation!`).
      - Plays `ColonyBurning` sound effect.
      - Settlement is permanently removed from the game map (`state.getColonies().erase(...)`).
      - All surrounding territory control (`layer 2`) claimed by the colony is cleared.
    - **Multi-Colonist Settlement ($\text{Population} > 1$):** Colony is raided (`@INDIANSURPRISE`: `{%STRING0} make surprise raid near {%STRING1}! Colonists frightened. %STRING2 chief denies involvement.`).
      - Plays `ColonyBurning` sound effect.
      - Settlement population is reduced by 1 colonist (`col.population--`, clearing worker slot).
      - Settlement remains under European ownership.

### Mercenary Combined Arms Packages
- When a player's treasury reaches $\ge 5000$ gold, foreign powers offer combined-arms mercenary forces (`CombatSystem::isEligibleForMercenaries`):
  - Package consists of veteran soldiers, veteran dragoons, and artillery batteries for a lump sum (e.g. 2,500–4,000 gold).
  - Delivered directly to the European docks ready for deployment.
  - **In-Game Turn Alert Lifecycle (`TurnAlertKind::MercenaryOffer`):**
    - Periodically evaluated during turn advance (`TurnSystem::advanceTurn`) when human treasury $\ge 5,000$ gold.
    - Triggers interactive `@MERCENARIES` dialog (`"The King of %STRING0 has offered to send us a force of trained {mercenaries} (%STRING1) in exchange for {%NUMBER0$}."`).
    - Player options: `"No thank you."` (declines offer) or `"Pay {%NUMBER0$}."` (purchases entire package).
    - Upon purchase, troops appear in the home port basin / docks and `@MERCS` confirms arrival (`"%STRING1 mercenaries arrive in %STRING0."`).

---

## 12. Native American Tribes, Alarm & Missions

### Tribal Alarm & Tension Formula
$$\text{Tension} = \text{Base Aggression} + \frac{\text{Colony Population}}{\text{Distance to Village}} + \text{Armed Units Encroaching} - \text{Missionary Bonus}$$

- **Tribal Tension & Aggression Trackers (`IndianRelationsData`, `SaveGame.h`):** Accumulated tribal tension and aggression toward each European power (`0..3`) are stored per native tribe (`Inca [0]`, `Aztec [1]`, `Arawak [2]`, `Iroquois [3]`, `Cherokee [4]`, `Apache [5]`, `Sioux [6]`, `Tupi [7]` from `NAMES.TXT @TRIBES`) in `IndianRelationsData::tensionAccumulator[4]` (offset `54`, signed `int8_t`, where $\pm 8$ steps shift `aggr`), `IndianRelationsData::aggr[4]` (offset `70`, `0..255`), and `IndianRelationsData::landEncroachmentCount`.
- **Land Encroachment:** Founding a colony or plowing within 1 tile of an Indian village increases alarm by $+20$/turn.
- **Pocahontas:** Caps native alarm and reduces tension accumulation rate by $50\%$.
- **Jesuit Missionary:** Stationing an Expert Jesuit Missionary in a village converts natives into **Native Converts** with rate:
  $$P(\text{Convert per turn}) = \frac{\text{Bells Produced in Mother Colony}}{100} \times 1.5$$

### Native Land Purchase & Colonist Movement Formula (`@INDIANLAND`)
When assigning a colonist or outside unit onto an Indian-claimed tile in `ColonyScreen`:

1. **Claim Detection & Totem Pole Rendering**:
   - In MS-DOS `VICEROY.EXE` (`0x0a846..0x0a97b`, `0x05cb:0x0064`, `0x45df8..0x45e99`, `0x087ba`), tile ownership checks the nearest living native village (`tribe.population > 0`) on the **same continent** (`Layer 2 & 0x0F` match with colony) using octagonal distance:
     $$\text{dist} = \max(|\Delta x|, |\Delta y|) + \left\lfloor \frac{\min(|\Delta x|, |\Delta y|)}{2} \right\rfloor$$
   - A tile is claimed only when $\text{dist} \le R(\text{level})$, where $\text{level}$ is the tribe's civilization level (`IndianRelationsData::level`):
     - Semi-Nomadic (`0`) / Agrarian (`1`): $R = 1$
     - Advanced (`2`, e.g., Aztec): $R = 2$
     - Civilized (`3`, e.g., Inca): $R = 3$
   - **Totem Pole Icon (`ICONS.SS:108` at `(px + 8, py + 4)`):** Drawn in the colony $3\times3$ surroundings view (`ColonySurroundingsWidget.cpp`, `VICEROY.EXE:0x26479..0x264af`) when a surrounding tile is claimed. Both `@INDIANLAND` and totem pole rendering are suppressed if:
     - `Layer 1 & 0x10` is set (tile claimed/purchased by Europe, `VICEROY.EXE:0x087ba`),
     - the tribe has not yet met the colony's European nation (`(meeting[nation].met & 0x20) == 0`, `VICEROY.EXE:0x0a922..0x0a945`),
     - the colony nation possesses *Peter Minuit* (Father 2, `VICEROY.EXE:0x0a946..0x0a95e`),
     - the tile is water, currently worked by the colony, unexplored (`Layer 3 & (0x10 << nation) == 0`), occupied by a native village, or occupied/worked by another European colony (`VICEROY.EXE:0x0a556..0x0a7ef`).
   - *(Note on prime resource tiles in `ColonySurroundingsWidget`: `TileRenderer::renderTile` passes explicit `virtualTileSize = 24` so `16x16` prime resource sprites stay `16/24` (`2/3`) centered inside each `24x24` mini-map cell matching DOS, while `16x16` world/dialog callers keep `virtualTileSize = 16`.)*

2. **Exemption**:
   - If *Peter Minuit* (Father 2) or *Paul Revere* (Father 12) is in the Continental Congress, no payment or dialog is required; assignment proceeds immediately.

3. **Compensation Formula**:
   $$\text{Compensation} = \max\left(50, 100 + \text{aggr}_{\text{tribe, nation}}\right)$$
   Where $\text{aggr} \in [0, 100]$ is the tribe's aggression toward the colony's nation (`IndianRelationsData::aggr[nation].aggr`).

4. **Alarm Level & Chieftain Portrait Asset**:
   $$\text{Alarm Level} = \text{clamp}\left(\left\lfloor \frac{\text{aggr}}{25} \right\rfloor, 0, 3\right)$$
   $$\text{Portrait Asset} = \text{"IND"} + \text{tribeIndex} + \text{"A"} + \text{alarmLevel} + \text{".SS"}$$

5. **Outcomes**:
   - **Option 0 ("Very well, we shall respect your wishes.")**: Move is canceled; colonist returns to previous position/occupation.
   - **Option 1 ("We offer you {%NUMBER1$} for this land.")**:
     - If $\text{Treasury Gold} \ge \text{Compensation}$: Gold is deducted, `Layer 1 |= 0x10` is set and layer 2 tile owner is updated to `colony.nation`, colonist is assigned to the tile, and follow-up `@INDIANBRIBE` is displayed with the chieftain portrait.
     - If $\text{Treasury Gold} < \text{Compensation}$: Move is canceled, colonist returns to origin, and `@NOTENOUGH` is displayed with Economic/Treasury Advisor portrait `MSS2.SS` and current gold in `%NUMBER0`.
   - **Option 2 ("You are mistaken; this is OUR land now!")**:
     - `Layer 1 |= 0x10` is set and layer 2 tile owner is updated to `colony.nation`, colonist is assigned to the tile, and tribal aggression increases:
       $$\text{aggr}_{\text{new}} = \min(100, \text{aggr}_{\text{current}} + 20)$$

6. **Colony $3 \times 3$ Mini-Map Resource Icon Layout (`VICEROY.EXE` `FUN_1097_0004` / `0x2652e..0x265f5`)**:
   - Center tile renders Food at `(px, py)` and Secondary output at `(px, py + 13)` with `availableWidth = 24`, `centerWidth = 16`.
   - Worked surrounding tiles render output at `(px, py)` with `availableWidth = 24` and `centerWidth = (count \le 2) ? 24 : 16`.
   - Spacing step: $\text{step} = \text{clamp}(\lfloor (\text{availableWidth} - \text{spriteW}) / (\text{count} - 1) \rfloor, 1, \text{spriteW} + 1)$ (or $1$ if $\text{count} \le 1$). When $\text{step} = 1$ still exceeds `availableWidth`, $\text{count}$ and span are right-shifted by bits until fitting.
   - Centering: $\text{boxWidth} = (\text{totalSpan} < \text{centerWidth} - 1) \ ? \ \text{centerWidth} : \text{availableWidth}$, shifting `startX` by $\text{boxWidth} - \text{totalSpan}$ arithmetically halved; sprites draw at `startY + 1`.
   - Forced number badge: Drawn at `(iconsStartX + 2, startY + 2)` only when `alwaysShowNumbers` is enabled OR `step == 1 && count > 1`.

---

### Scout Indian Village Audiences & Fog Shroud Revelation

When a Scout enters a native village and chooses **"Ask to Speak with Chief"** (`NAMES.TXT @ACTIONS` action 3):

1. **Hostile Execution Check**:
   If the tribe's attitude is `Angry` or `War` and the village's alarm level (`alarm[nation]`) exceeds $70$, the scout may be executed for breaking taboos (`@CHIEFKILL`). The scout unit is removed.

2. **First-Time vs. Subsequent Visits (`village.state.scouted`)**:
   - **Already Scouted (`village.state.scouted == true`)**:
     The Chief greets with `@CHIEFBORED` ("The {%STRING0} are always pleased to welcome {%STRING1} travelers.") and repeats the village's primary skill and demanded goods. No further rewards or map revelations are granted.
   - **First Audience (`village.state.scouted == false`)**:
     The village is marked as scouted (`village.state.scouted = true`). A roll $r \in \{1, 2, 3\}$ determines the primary boon:

3. **Outcome 1: Guides (`@CHIEFGUIDES` & `@WELLSEASONED`)**:
   - If the scout is not yet a Seasoned Scout (`profession != 22`, e.g. Free Colonist `19`/`28`), the scout is promoted to **Seasoned Scout** (`profession = 22`).
   - The chief presents `@CHIEFGUIDES`, followed by the congratulatory banner `@WELLSEASONED` ("Our Scouts have improved to Seasoned status, Your Excellency.").
   - If the unit is already a Seasoned Scout, the roll is rerolled to 2 or 3.

4. **Outcome 2: Tales of Nearby Lands (`@CHIEFAREA` Shroud Revelation)**:
   - The viewport centers on the village coordinates $(v_x, v_y)$.
   - The chief presents `@CHIEFAREA` with the native chieftain portrait (`IND<tribe>A<attitude>.SS`).
   - A $13 \times 13$ tile bounding box ($dx \in [-6, +6], dy \in [-6, +6]$) centered on $(v_x, v_y)$ is processed:
     - **Inner Core ($|dx| \le 1$ and $|dy| \le 1$)**: All 9 surrounding tiles are unconditionally revealed (both land and water).
     - **Outer Area ($|dx| > 1$ or $|dy| > 1$)**: A tile $(x, y)$ is revealed **if and only if**:
       1. The tile is **Land** (`MapTile::water == 0` and base terrain is not ocean/sea lane).
       2. The tile belongs to the **Same Continent / Landmass Region** as the village (`Layer2 & 0x0F == villageContinent`).
     - *Ocean tiles and tiles belonging to other islands/continents are NOT revealed.*
     - Revealed tiles set the nation's visibility bit in **Map Layer 3**:
       $$\text{Layer 3 Byte} \leftarrow \text{Layer 3 Byte} \mid \left( 0x10 \ll \text{playerNation} \right)$$

5. **Outcome 3: Peace Gift (`@CHIEFGIFT`)**:
   - The chief presents valuable beads and gold into the player's treasury (`@CHIEFGIFT`):
     $$si = \max(1, 10 - \text{difficulty})$$
     $$di = \text{rand}(1, si) + \text{rand}(1, si) + \text{rand}(1, si)$$
     $$\text{Gold Gift} = di \times \text{rand}(1, 6) \times 4 \times (\text{tribeLevel} + 1)$$
     Where $\text{tribeLevel} = 4$ for Advanced Civilizations (Inca/Aztec), and $1$ for Semi-Sedentary/Nomadic tribes. Minimum gift is $50$ gold.

---

### Demand Tribute (`@EXTORT`)
When an armed unit (Artillery, Dragoon, Soldier, or Scout) enters a village and demands tribute:
1. **Alarm Provocation**: Regardless of outcome, demanding tribute always frightens and agitates the village toward the unit's nation, increasing `alarm[nation]` by $+20$:
   $$\text{alarm}[\text{nation}] \leftarrow \min(100, \text{alarm}[\text{nation}] + 20)$$
2. **Evaluation Hierarchy**:
   - **Weak Military vs. Armed Braves**: If unit strength is low ($< 2$, e.g. Scout) and the village has armed braves ($\ge 2$), the natives mock the demand with laughter (`@EXTORTLAUGH`).
   - **High Tribal Pride / Low Alarm**: If village `alarm[nation]` is still $< 45$, braves refuse to yield tribute (`@EXTORTNO`).
   - **Nomadic Poverty**: If the tribe is semi-sedentary or nomadic, a $40\%$ roll determines that the camp has no gold to offer (`@EXTORTPOOR`).
   - **Tribute Paid**: Otherwise, the village yields gold tribute (`@EXTORTSTUFF`):
     $$\text{Tribute Gold} = \begin{cases} 400 + \text{rand}(0, 99) & \text{for advanced civilizations (Aztec/Inca)} \\ 150 + \text{rand}(0, 99) & \text{for semi-sedentary / nomadic tribes} \end{cases}$$
     The extorted gold is deposited directly into the player's treasury.

---

### Inciting Indians to Go on the Warpath (`@INDIANWARPATH`)
A Jesuit Missionary who has established a mission in a village can negotiate with the tribal elders to attack a rival European nation:
1. **Rival European Selection**: `@INDIANWARPATH` lists all active rival European powers in the New World.
2. **Bribe Calculation**:
   $$\text{Base Bribe} = \begin{cases} 150 & \text{if tribal attitude toward target is War or Angry} \\ 250 & \text{if Uneasy or Restless} \\ 350 & \text{if Content} \end{cases}$$
   $$\text{Bribe Price} = \text{Base Bribe} \times (\text{tribeLevel} \ge 4 \text{ ? } 2 : 1)$$
   (Aztecs and Incas require double the bribe of forest or plains tribes).
3. **Execution**:
   - If player accepts `@INDIANWARPATH2` and has sufficient gold, the bribe is deducted.
   - Tribal attitude toward the rival European power is immediately shifted to `TribalAttitude::War`.
   - Bilateral aggression level is maximized: $\text{aggr} \leftarrow 100$.
   - The public announcement banner `@INDIANWARFARE` is declared across the New World.

---

### Village Alarm Exclamation Indicators ("Exclams")
Individual village threat and exclamation markers follow the original `VICEROY.EXE` (`0x45e9a..0x46262`, `0x0407d..0x04237`) algorithm implemented in [`NativeSystem::calculateVillageThreat`](../src/viceroy/src/game/NativeSystem.cpp) and [`EntityRenderer::renderIndianVillage`](../src/viceroy/src/rendering/EntityRenderer.cpp):

1. **Village Threat Value (`threatVal`, `0x45e9a..0x46262`)**:
   - **Nearby Military Units (`5x5` spiral)**: Non-naval European units with combat $> 1$ contribute `combat` points to `unitThreat[owner]`. Threat is halved ($\gg 1$) if stationed on a colony tile (`layer 1 & 0x02`) and halved again in the outer ring ($|\Delta x| > 1$ or $|\Delta y| > 1$).
   - **Nearby Colonies ($\text{dist} = \max(|\Delta x|, |\Delta y|) + \lfloor \min(|\Delta x|, |\Delta y|) / 2 \rfloor \le 6$)**:
     - Building score counts set building flags scaled by human difficulty ratio ($1/2, 3/4, 1/1, 3/2, 2/1$ for difficulties $0\dots4$), yielding $\text{diffMod} = \text{diffVal} + ((\text{buildingScore} - 8) \gg 2)$.
     - $\text{score} = ((2 \cdot \text{excessPop}) + \min(\lfloor \text{pop}/2 \rfloor, \text{techLevel}) + \min(\text{pop}, 6) + \text{diffMod}) \times 2$, and $\text{colThreat} = \lfloor (\text{score} - \text{dist} - 1) / (\text{dist} + 4) \rfloor$.
     - Halved across different continents, summed with `unitThreat[colNation]`, halved for France (`Nation::French`), and halved if *Pocahontas* is in Congress.
   - **Mission Modifier (`village.mission`)**: Low 4 bits (`mission & 0x0F`) store the nation; bit `0x10` marks an expert Jesuit missionary (`profession == 24`). If the mission belongs to `bestColonyNation`, threat drops ($\gg 1$ for Jesuit, $-25\%$ otherwise); if it belongs to a rival nation, threat increases ($\ll 1$ for Jesuit, $+50\%$ otherwise).

2. **Exclamation Count, Bright/Dark Tones & Glyph Layout**:
   - Tier $\text{tier} = \max(\text{alarm}[\text{nation}] \gg 5, \text{attitude}) \in [0, 3]$ selects bright base palette index: `SelectionGreen` (`10`), `ExclamCyanBright` (`11`), `ExclamYellowBright` (`14`), or `NationEngland` (`12`).
   - If `hatedNation != humanNation`, `1` exclamation mark is rendered on the rival nation's background color. Otherwise `exclamCount = (threatVal / 4) + 1` (up to 3 marks).
   - Iterating `rem = threatVal` while `rem >= 0` (subtracting $4$ each mark, stepping `curX` from $8$ by $+2$):
     - Any mark with `rem <= 2` shifts from bright index to dark tone (`fgIdx - 8`: `SelectionGreenDark` `2`, `ExclamCyanDark` `3`, `ExclamYellowDark` `6`, or `4`).
     - Each mark is drawn as a $3 \times 7$ outlined block (`dstX + curX`, `dstY + 4`), with a $1 \times 5$ foreground stroke (`curX + 1, dstY + 5`) split by a $1 \times 1$ background gap at `(curX + 1, dstY + 8)`.

3. **Inline Mission Cross**:
   - After advancing `curX` past any exclamation marks (leaving a $1\text{px}$ gap), an active mission draws a $5 \times 6$ black box at `(dstX + curX, dstY + 5)` with a $1 \times 4$ stem and $3 \times 1$ crossbar in bright nation color (`mission & 0x10` set) or dark (`colorIdx - 8`) when non-Jesuit.

4. **Side Panel Village Alarm Status (`Alarmed by {Nation}`)**:
   - When inspecting an Indian village, the side panel displays an alarmed banner (`@MISC` line 39: `Alarmed by {Nation}`).
   - The alarmed nation is determined directly by `NativeSystem::calculateVillageThreat` (`threatNation >= 0` with `threatVal > 0`), reflecting local military unit proximity and colony pressure against that specific village (e.g. English pressure on the Iroquois village at `(41, 37)`).
   - If no localized colony/unit threat exists but the village has `hasAnyAlarm()`, it falls back to the nation with the highest per-nation `alarm[nation]` (or global `aggr` tension in `IndianRelations`).

---

### Tribal Trading Price Formulas (`NativeSystem`)
1. **Village Supply & Demand (`NativeSystem::computeVillageMarket`):**
   - Scans the $5\times5$ neighborhood around the village using dynamic terrain yields from `NAMES.TXT`, combining local yields with village population (`pop = village.population + 1`) and tribe `civLevel` ($0..3$).
   - **Muskets (15)** demand scales with `(7 - armedBraves - civLevel) * 4`; **Horses (8)** demand scales with `(9 - horseHerds - civLevel) * 4`; base demands clamp to $[0, 50]$.
   - **Capital bonus (`village.state.capital != 0`):** doubles raw-good demand ($0..7$), adds $+50\%$ to Trade Goods/Tools/Muskets demand ($13..15$), and doubles supply for commodities $7..15$.
   - **Tribal trade saturation (`IndianRelationsData::stock[c]`):** cumulative tonnage sold to a tribe reduces future demand by $\lfloor(-50 - \text{stock}[c]) / 100\rfloor \times 2$; tonnage bought depletes supply by $\lfloor(\text{stock}[c] + 50) / 100\rfloor \times 2$. Supply and demand then offset each other by half (`supply -= demand / 2`, `demand -= supply / 2`).
2. **Selling to Natives (`@TRADE0` / `@TRADE1`) — Independent of European Prices:**
   - `randBonus` $\in [1, 5]$; `baseMod = (cargo > 8) ? 7 : 6`, adjusted by `-rand(0..7)` for Trade Goods (13), `+1` for Tools (14), `+(12 - armedBraves)` for Muskets (15), and `+(10 - horseHerds)` for Horses (8).
   - `alarmPenalty = attitudeTier * 2` (`0` for Muskets and Horses; halved when `demand[c] >= 20`).
   - $$\text{mult} = (\text{baseMod} - \text{difficulty} - \text{alarmPenalty} + \text{randBonus} + 4) \times 2$$
   - $$\text{initialOffer} = \max\left(1,\; \left\lfloor\frac{(\max(0, \text{mult} \times \text{demand}[c]) + 5 \times \text{randBonus}) \times \text{amount}}{200}\right\rfloor\right)$$
   - $$\text{counterOffer} = \text{initialOffer} + (\text{demand}[c] + 1) \times 4$$
3. **Buying from Natives (`@BUY0` / `@BUY1`):**
   - **Base per 100 tons:** raw crops, furs, lumber, and ore (`cargo < 7`) start at `200` (independent of European prices); Silver (`7`) and above add $\text{euroPrice} \times (2 \times \text{difficulty} + 15)$ (and `cargo >= 8` starts from `(8 - civLevel) * 50`).
   - Adds $1\times\text{–}2\times$ variance, subtracts `supply[c] * 4` (abundance discount), adds `alarmLevel * 4` (alarm surcharge), scales by `amount / 100`, adds `(difficulty + rand(0..2)) * 10`, and clamps to $\ge 50$.
   - Haggle reduces the asking price by `max(1, price / 4)`, floored at `max(10, price / 2)`.

---

### Treasure Caravans & Royal Galleon Transport
When a unit of type `Treasure` moves into a coastal European colony:
1. **Hernan Cortes Elected**:
   - The King presents `@KINGGALLEON3` ("We do not wish you to be distracted by the task of transporting this marvelous treasure home... home in our own royal galleons for no extra charge once our assessors have taken a percentage equal to the current tax rate").
   - If accepted, the player receives $100\% - \text{taxRate}$ of the treasure gold directly into their treasury, and the unit is retired.
2. **Without Cortes**:
   - The King presents `@KINGGALLEON2` offering royal galleon transport for the Crown's commission fee ($50\%$) plus tax rate:
     $$\text{Net Gold} = \text{Treasure Value} \times \max(0, 50 - \text{taxRate}) / 100$$
   - If accepted, net gold is deposited to treasury, and the unit is retired.
   - If rejected ("No, I would sooner kiss your royal pinky ring"), the treasure unit remains in the colony, allowing the player to transport it later in their own 6-hold Galleon for full value ($100\% - \text{taxRate}$).

---

## 13. War of Independence & Expeditionary Forces

### Declaration of Independence Requirements
- Overall National Sons of Liberty sentiment $\ge 50\%$ across all colonies:
  $$\text{Nation SoL \%} = \frac{\sum_{\text{colonies}} (\text{SoL}_{\text{col}} \times \text{Pop}_{\text{col}})}{\sum_{\text{colonies}} \text{Pop}_{\text{col}}}$$
  *(With Simon Bolivar in Continental Congress, all colonies receive a $+20\%$ SoL boost).*
- **Prerequisite Enforcement:**
  - If $\text{Nation SoL \%} < 50\%$, independence declaration is rejected with `@TOOTORY`.
  - If $\text{Nation SoL \%} \ge 50\%$, player is prompted with `@DECLARE` confirmation dialog.
  - If independence is already declared, attempts to declare again display `@ALREADYREVOLUTION`.
- **Ceremony & Signature Screen:**
  - Triggers [`DeclarationSignatureScreen`](../src/viceroy/include/screens/DeclarationSignatureScreen.h) rendering `DECOIND.PIK` (320x200), drawing the player's name in Title Case using animated calligraphic cursive strokes (`DEC-UPP*.SS` and `DEC-LOW*.SS` with palette index 255 transparent mask, starting at pen position $X=126, Y=148$, ascending with each stroke), followed by the signature flourish squiggle underline (`DEC-SQIG.SS`).
- **Post-Declaration Repercussions:**
  - Sons of Liberty sentiment surges across all colonies.
  - European home ports are closed; transatlantic voyages are permanently blocked.
  - Any colonial ships on high seas or units on European docks are seized by the Crown (`@SEIZURESEA`, `@SEIZURELAND`).
  - Tactical wilderness combat advice is presented (`@AMBUSHHINT`).
  - **Continental Army Muster:** Veteran soldiers and dragoons in colonies muster into Continental Army (`ContinentalArmy` unit type 9) and Continental Cavalry (`ContinentalCavalry` unit type 7) based on local colony SoL % (colonies $< 50\%$ produce 0 muster troops; colonies $90\%-100\%$ muster all eligible veterans).

---

### King's Royal Expeditionary Force (REF) Baseline & Scaling

#### 1. Baseline Initialization by Difficulty
Initialized in `GameState::initializeNewGameHeader` (`SaveGameHeader::expeditionaryForce[4]`, indexed `[0]=Regulars, [1]=Cavalry, [2]=Man-O'-War, [3]=Artillery`, matching `VICEROY.EXE:0x74dd1..0x74e06` for difficulty $d \in \{0..4\}$: $15 + 8d$, $5(d + 1)$, $2 + 3d$, $2 + 6d$):

| Difficulty | `[0]` Regulars (Infantry) | `[1]` Cavalry | `[2]` Men-O'-War | `[3]` Artillery | Total Units |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **Discoverer** (0) | 15 | 5 | 2 | 2 | 24 |
| **Explorer** (1) | 23 | 10 | 5 | 8 | 46 |
| **Conquistador** (2) | 31 | 15 | 8 | 14 | 68 |
| **Governor** (3) | 39 | 20 | 11 | 20 | 90 |
| **Viceroy** (4) | 47 | 25 | 14 | 26 | 112 |

#### 2. Pre-Revolution Dynamic Force Scaling
Throughout the game prior to declaring independence, every 100 national liberty bells produced triggers a royal purchase of $+1$ REF unit:

$$\Delta \text{REF Unit} = \left\lfloor \frac{\text{National Bells}}{100} \right\rfloor$$

The King cycles through Regulars, Cavalry, Artillery, and Men-O'-War, queuing the `@KINGBUY` warning alert during turn advance. Composition is stored and queried in `GameState::getExpeditionaryForce()`.

#### 3. REF Amphibious Invasion Landing Waves (`@INVASION`)
During the Revolutionary War, the Royal Expeditionary Force is transported by the Royal Navy across the Atlantic and disembarked onto the New World in amphibious landing waves (`TurnSystem::advanceTurn`):
- **Cadence & Trigger:** Waves launch on the first turn of the revolution and every 3 turns thereafter while units remain in `expeditionaryForce[4]`.
- **Targeting:** Selects the largest coastal rebel colony, searching adjacent perimeter tiles for a deep-water tile $(wx, wy)$ for naval escorts and an adjacent land tile $(lx, ly)$ for ground troops.
- **Wave Size:** Disembarks up to 1 Men-O'-War, up to 4 Regulars, up to 2 Cavalry, and up to 1 Artillery (landing all remaining units if total pool $\le 6$).
- **Alert:** Displays authentic `@INVASION` dialog (`Royal Expeditionary Force lands near {%STRING0}!`) with the targeted colony formatted into `%STRING0`.

#### 4. Tory Uprisings (`@TORYUPRISING`)
In colonies where Sons of Liberty sentiment is weak ($\le 70\%$, meaning loyalist Tory presence $\ge 30\%$):
- **Uprising Strength:**
  $$\text{ToryUnits} = \min\left(3, \max\left(1, \left\lfloor \frac{\text{Population} \times (100 - \text{SoL})}{100} \right\rfloor \right)\right)$$
- **Execution:** Spawns Tory Militia (`ToryRegular` and `ToryCavalry` with royal marker `royalFlags = 0xF`) on an adjacent land tile outside the settlement and displays the authentic `@TORYUPRISING` alert (`Tory uprising near %STRING0!  Parliament arms Tory Militia!`).

---

### Revolutionary Combat Mechanics & Modifiers

1. **Royal vs. Rebel Unit Recognition (`isToryUnit`):**
   - Identifies King's units across ground and naval forces:
     - `UnitType::ToryRegular` (UnitType 6)
     - `UnitType::ToryCavalry` (UnitType 8)
     - Royal Artillery and Royal Men-O'-War marked with royal bitmask `royalFlags != 0`.
   - Distinguishes royal forces from continental/rebel forces even when sharing the same European nation index.

2. **Popular Support & Tory Support Modifiers:**
   - When combat occurs in or adjacent to a colony:
     - **Rebel Forces:** Receive a combat bonus equal to the local colony Sons of Liberty percentage ($+\text{SoL}\%$).
     - **Royal Forces:** Receive a combat bonus equal to the local colony Tory loyalist percentage ($+(100 - \text{SoL})\%$).
3. **Bombardment Bonuses:**
   - **REF Bombardment Bonus:** $+50\%$ combat strength for King's troops assaulting fortified or unfortified colonies.
   - **Allied French Bombardment Bonus:** $+50\%$ combat strength for French intervention forces bombarding Tory-occupied colonies.
4. **Continental Army Promotions & Hardening:**
   - Victorious Veteran Soldiers harden into `ContinentalArmy` (UnitType 9, Strength 4, $+50\%$ terrain ambush bonus in forest, hills, and mountains) with authentic `@CONTINENTAL` dialog.
   - Victorious Veteran Dragoons harden into `ContinentalCavalry` (UnitType 7, Strength 5, $+50\%$ terrain ambush bonus in rough terrain) with authentic `@CONTINENTAL` dialog.
   - Non-veteran soldiers and dragoons promote to Veteran status upon victory if George Washington is in Congress, or through combat experience, with `@VETERAN`.
5. **Royal Loss Hierarchy:**
   - Defeated `ToryCavalry` demotes to `ToryRegular`.
   - Defeated `ToryRegular`, Royal Artillery, and Royal Men-O'-War are **permanently eliminated/annihilated** upon defeat in battle, reducing the total REF invasion count.
6. **Occupied Colonies:**
   - In colonies occupied by royal forces, liberty bells produced by colonists increase Tory sentiment instead of Rebel sentiment.

---

### Custom House Export & Trade During Rebellion
- Custom Houses evaluate checked commodities $s \in [1, 15]$ in `col.customHouse` (initialized on colony founding to `CUSTOM_HOUSE_DEFAULT_MASK = 0x1ED6`) **before** warehouse spoilage:
  - **Trigger & Retention:** Exports whenever $\text{stock}[s] \ge 100$, selling $\text{Export Amount} = \text{stock}[s] - 50$ and retaining $50$ tons in the warehouse.
  - **Pricing & Boycott Bypass:** Uses the European bid price $\max(0, \text{euroPrice}[s] - 1)$ and **bypasses parliamentary boycotts**. (By contrast, automated Trade Routes still skip boycotted cargo in Europe unless *Jakob Fugger* is in Congress.)
  - **Taxation:** Pre-Revolution sales pay standard national `taxRate`; during the War of Independence, Custom Houses pay **$0\%$ King tax** ($\text{Net Revenue} = \text{Gross Revenue}$).
  - **Market Accounting:** Updates national treasury, `trade.gold`, European market drift ($200$ tons / $400$ tons Dutch), and queues top-bar status messages (`LABELS.TXT @MISC` / `@CMESSAGE`).
- Direct trade with foreign European colonies remains possible if Jan de Witt is in Congress.

---

### French Foreign Intervention Alliance

#### 1. Bell Requirement
Once independence is declared, accumulating post-declaration liberty bells summons the French Expeditionary Force:

$$\text{Post-Declaration Bells Required} = 100 \times (\text{difficulty} + 1)$$

- Discoverer: 100 bells
- Explorer: 200 bells
- Conquistador: 300 bells
- Governor: 400 bells
- Viceroy: 500 bells

#### 2. Sequence of Events
1. At $75\%$ progress toward the required threshold, the King's ministers become concerned, queuing the `@CONSIDER` alert.
2. Upon reaching the threshold:
   - Queues `@INTERVENTION` followed by `@INTERVENE` dialog.
   - Spawns the donated French naval fleet at the player's primary coastal port:
     - 2 Men-O'-War (Naval Strength 24)
     - 2 Continental Army (Strength 4)
     - 2 Continental Cavalry (Strength 5)
3. **Post-Intervention Scoring:** Post-intervention liberty bells score **$+1$ point per $100$ bells**, capped at $100$ points ($\min(100,\ \lfloor \text{bells} / 100 \rfloor)$).

---

## 14. Final Victory Score & Rating

### Victory & Defeat Conditions

#### 1. Victory Condition
The player achieves total independence when **both** conditions are met in `TurnSystem::advanceTurn`:
1. All colonies are under player control ($0$ occupied colonies); AND
2. All REF ground units (Regulars, Cavalry, Artillery) in the New World are eliminated.

Upon victory:
- Displays victory alert `@WINNING`.
- Pushes [`ClosingCelebrationScreen`](../src/viceroy/include/screens/ClosingCelebrationScreen.h) playing track `0x3D` and `CLOSING.TXT` cinematic sequence.
- Calculates final score and displays `@EXPLOITS` (rating percentage and historical epitaph title).
- Displays `@SCORED` offering options to retire to Main Menu ("That's all.") or continue playing ("Keep playing anyway.").

#### 2. Defeat Conditions
The revolution fails if any of the following occur:
1. Royal forces control all coastal ports (`@LOSING1`).
2. Royal forces control all colonies (`@LOSING2`).
3. Royal forces control colonies containing $\ge 90\%$ of total population (`@LOSING3`).

Preceded by progressive royal warning alerts: `@WARN1` (ports threatened), `@WARN2` (colonies threatened), `@WARN3` (population loss threatened).

---

### Official Scoring Algorithm (`GameState::calculateFinalScore`, `VICEROY.EXE 0x3A240..0x3A722`)

$$\text{Base Score} = \text{Score}_{\text{pop}} + \text{Score}_{\text{fathers}} + \text{Score}_{\text{treasury}} + \text{Score}_{\text{rebel}} - \text{Penalty}_{\text{native}}$$

$$\text{Subtotal} = \max(0,\ \text{Base Score} + \text{PostInterventionBells} + \text{EarlyBonus})$$

$$\text{Final Score} = \begin{cases} \left\lfloor \dfrac{\text{Subtotal} \times \left(8 + (8 \gg \text{IndependenceOrder})\right)}{8} \right\rfloor & \text{if War of Independence won} \\ \text{Subtotal} & \text{otherwise} \end{cases}$$

*(Difficulty does **not** multiply Total Score; it is applied afterward in `GameState::calculateColonizationRating`.)*

#### Component Breakdown:
1. **Population Points ($\text{Score}_{\text{pop}}$):**
   - $+1$ point per Petty Criminal or Indentured Servant.
   - $+2$ points per Free Colonist.
   - $+4$ points per Specialist, Expert, or Master colonist.
2. **Founding Fathers ($\text{Score}_{\text{fathers}}$):**
   - $+5$ points per Founding Father in Continental Congress ($25 \times 5 = 125$ max).
3. **Treasury ($\text{Score}_{\text{treasury}}$):**
   - $+1$ point per $1,000$ gold in national treasury.
4. **Rebel Sentiment ($\text{Score}_{\text{rebel}}$):**
   - $+1$ point per $1\%$ nationwide population-weighted Sons of Liberty sentiment ($100$ max).
5. **Indian Destruction Penalty ($\text{Penalty}_{\text{native}}$):**
   - $-(\text{difficulty} + 1)$ points for each Native American village burned or destroyed.
6. **Revolution Independence Bonus (`0x3A6F4`):**
   - Scales by how many other European powers already won independence (`IndependenceOrder` $\in [0..3]$): $+100\%$ ($\times 2.0$) if 1st, $+50\%$ ($\times 1.5$) if 2nd, $+25\%$ ($\times 1.25$) if 3rd, $+12.5\%$ ($\times 1.125$) if 4th.
7. **Post-Intervention Bells (`0x3A544`):**
   - $+1$ point per $100$ liberty bells accumulated after declaring independence, capped at $100$ ($\min(100,\ \lfloor \text{bells} / 100 \rfloor)$).
8. **Early Victory Bonus ($\text{EarlyBonus}$):**
   - $+2$ points per year won before 1780:
     $$\text{EarlyBonus} = \max(0,\ (1780 - \text{yearWon}) \times 2)$$

---

### Colonization Rating % & Historical Epitaph Rank (`VICEROY.EXE 0x3A84A..0x3A8C6`)

In `GameState::calculateColonizationRating` and `GameState::calculateEpitaphRank`, raw `finalScore` and difficulty level `d` (`0..4`) map via integer division to the Rating percentage and `@SCORE` rank index (`-1..23`):

1. **Difficulty Multiplier Coefficient (`mult`):**
   $$M = [4,\ 5,\ 6,\ 8,\ 10] \quad (\text{Discoverer } 0 \to 4,\ \text{Explorer } 1 \to 5,\ \text{Conquistador } 2 \to 6,\ \text{Governor } 3 \to 8,\ \text{Viceroy } 4 \to 10)$$
2. **Doubled Rating Value (`doubled`) & Rating Percentage (`ratingPercent`):**
   $$\text{doubled} = \left\lfloor \frac{M \times \max(0, \text{score})}{100} \right\rfloor, \qquad \text{ratingPercent} = \left\lfloor \frac{\text{doubled}}{2} \right\rfloor$$
3. **Epitaph Rank Index (`rankIndex`, `-1..23`):**
   Largest $i - 1$ for $i \in \{1..24\}$ such that $\left\lfloor \frac{i^2}{3} \right\rfloor < \text{doubled}$ (or `-1` if $\text{doubled} \le 0$).
   - Maps to line `rankIndex` of `GAME.TXT @SCORE` (split on `,` into the bottom-right rank ladder label and the `%STRING0` dedication caption under `SCORE%02d.SS`), where index `0` is `An Infectious Disease` (`SCORE01.SS`) through index `23` (`A CONTINENT!`, `SCORE24.SS`).
   - Verified against DOS `HALLFAME.DAT` & screenshots: Discoverer (`M=4`), score `210` $\implies$ `doubled=8`, `rating=4%`, $i=4$ ($\lfloor 16/3 \rfloor = 5 < 8$) $\implies$ `rankIndex=3` (`A Venomous Snake`, `SCORE04.SS`); score `88` $\implies$ `1%`, `rankIndex=1`; score `5` $\implies$ `0%`, `rankIndex=-1`.

#### Pre-Revolution Total Elimination (`@LOSENOCOLONIES`, `VICEROY.EXE 0x2F2CF`)
When `year >= 1600`, `!isRevolution()`, and human colony count equals `0`, triggers `@LOSENOCOLONIES` campaign defeat (regardless of remaining units).

---

## 15. Artificial Intelligence (AI) Formulas & Decision Engines

> [!NOTE]
> The exhaustive per-overlay disassembly inventory, message-box specifications, scenario flowcharts, REF invasion mechanics, and modular C++ architecture live in **[AI Engines & Diplomacy Specification](ai-engines-specification.md)**. Below is a compact mathematical summary of the DOS `VICEROY.EXE` formulas implemented by `Viceroy::AI`.

### 15.1 Leader Profiles & Diplomacy Vectors (`NAMES.TXT @LEADERNAME` / `OVL15`)

Each European nation's baseline AI temperament is loaded dynamically from `NAMES.TXT @LEADERNAME` (accessible via `GameData::getLeaders()`):

| Index | Nation | Historical Leader | Aggression | Expansionist | Militaristic |
| :---: | :--- | :--- | :---: | :---: | :---: |
| `0` | England | Walter Raleigh | `+1` | `-1` | `0` |
| `1` | France | Jacques Cartier | `0` | `+1` | `0` |
| `2` | Spain | Christopher Columbus | `+1` | `0` | `-1` |
| `3` | Netherlands | Michiel De Ruyter | `-1` | `0` | `+1` |

When an AI nation enters an audience with the human player (`OVL15:153e`), diplomatic disposition tracks:
- **Reputation / Hostility score**, **Peace Cooldown** (`peaceLockTurns`), **Ceasefire / War / Trade Agreement** bits, and **Rebel Independence Flag** (`NationData::nationFlags & Colonize::kNationFlagIndependent`).
- **Attitude shift inputs:** military ratio near borders, unresolved war state, gift/tribute gold offers, peace treaty duration, and **Spanish Succession (`OVL06:0d3c`)** when human SoL passes `50%` and colony count is `>= 3` (weakest AI European nation surrenders its colonies/units to the strongest remaining European AI).

---

### 15.2 Colony Site Valuation (`OVL13:03ce`, `OVL13:0653`, `AI5`)

Candidate tiles `(x, y)` (excluding water, Arctic/Tundra extremes, already owned/adjacent settlements within `<= 2` tiles, and occupied tiles) are scored across the 8 surrounding resource tiles:
```
SiteScore = FoodYieldScore
          + CashCropAndOrePotential   // Sugar, Tobacco, Cotton, Furs, Ore, Silver bonuses
          + RiverAndPrimeResourceBonus // +Prime bonus; River connectivity bonus
          + CoastalAccessBonus        // Required / weighted for oceanic export if inland colonies >= 2
          - IndianClaimPenalty        // Penalized unless Native relationship allows purchase (@INDIANBUY)
```
AI settlers assigned order `AI5` (`0x14`) move toward `GoalType::FoundColony` and claim/buy land or invoke `UnitActionSystem::executeFoundColony`.

---

### 15.3 Colony Governor & 22-Step Building Queue (`OVL14:0000..035e`)

1. **Population Reassignment (`OVL14:0000`):** Every citizen is pulled off tiles/buildings and reassigned greedily:
   - Ensure net Food surplus `>= +2` when possible (preventing starvation and feeding new colonist growth at `>= 200` food).
   - Prioritize Liberty Bells if Rebel sentiment `< 50%` or Founding Father race demands output.
   - Maximize Bells/Crosses/Hammers/Raw Materials according to building slots (`Carpenter's Shop`, `Town Hall`, `Church`, `Blacksmith`, refineries).
2. **22-Step Recursive Construction Queue (`OVL14:035e`):** Evaluated top-to-bottom selecting the first missing affordable/applicable project:
   - Defensive perimeter (`Stockade` -> `Fort` -> `Fortress` when population/aggression thresholds hold)
   - Hammer production (`Carpenter's Shop` -> `Lumber Mill`)
   - Storage (`Warehouse` -> `Warehouse Expansion` if commodity surplus threatens spoilage)
   - Maritime access (`Docks` -> `Drydock` -> `Shipyard` on coastal sites)
   - Military & tools (`Armory` -> `Magazine` -> `Arsenal`, `Blacksmith's House` -> `Shop` -> `Iron Works`, `Stable`)
   - Education, religion, and liberty (`Town Hall`, `Printing Press` -> `Newspaper`, `Church` -> `Cathedral`, `Schoolhouse` -> `College` -> `University`)
   - Industry & export (`Custom House`, `Weaver`, `Tobacconist`, `Rum Distiller`, `Fur Trader`, `Capitol`).
3. **Rush Buy & Local Equipping:** If treasury reserves exceed `2 * rushCost` (or emergency defense applies), the governor rushes construction (`Colony::rushBuyConstruction`). Colonists at colonies with surplus Muskets (`>= 50`), Horses (`>= 50`), or Tools (`>= 100`) equip as Soldiers, Dragoons, or Pioneers.

---

### 15.4 Europe Logistics, Subsidies & Fleet Procurement (`OVL13:5c8c`)

1. **Annual Royal AI Subsidy (`OVL13:5c8c`):** Starting at $\text{turn} \ge 20$, classic AI European powers receive crown liquidity scaled dynamically by colonies, era, and `difficulty` ($0..4$):
   - $s = \text{ownColonies} + \max(0, \lfloor(\text{year} - 1500)/50\rfloor)$, doubled for $\text{year} \ge 1700$.
   - Multiply $s$ by $\text{diff}$, apply $\times 1.5$ on Governor (`3`) or $\times 2.0$ on Viceroy (`4`), and multiply final amount by $4$ (`ClassicEuropeLogistics::applyCrownSubsidy`).
2. **Naval Fleet Composition & Artillery Budget:** Checks owned transport vs. combat ships (`Caravel` / `Merchantman` / `Galleon` / `Privateer` / `Frigate`). Artillery purchases in Europe require $\text{turn} > 40$ and $\text{artCost} \le (10 - \text{difficulty}) \times 100$.
3. **Arsenal & Stable Reserves & Dock Dispatch:** Recruits dock colonists via `Immigration` passage cost and dispatches ships across the High Seas (`EuropeTransitState::BoundForAmerica`).

---

### 15.5 Continental Unit Tactics (`OVL13:09de`), Diplomacy & REF Invasion

- **Per-Continent Posture & 2-Pass Unit Loop (`AI1..AI19`):** Computes allied vs. hostile land strength per continent and iterates units twice with a `20`-step runaway movement guard.
- **European Diplomacy & Early-Game Grace (`OVL15:153e`):**
  - Hostile tribute/war demands respect an early-game grace period $\text{turn} < (10 - \text{difficulty}) \times 10$ unless `hasGrudge == true`, and are suppressed by **Benjamin Franklin**.
  - Treaty peace lock cooldown equals $6 - \text{difficulty}$ (with Franklin) or $2 \times (6 - \text{difficulty})$ (without).
- **King's Foreign Wars (`OVL04:5896`):** Requires $(\text{difficulty} + 2) \times \text{turn} \ge 800$ (suppressed by Franklin); royal grants cap at $(5 - \text{difficulty}) \times 500$ gold and $6 - \text{difficulty}$ Veteran Soldiers.
- **REF Amphibian Assault:** After Declaration of Independence (`NationData::nationFlags & 0x04` or player SoL rebellion), `Man-O-War` squadrons deploy `Tory Regulars`, `Tory Cavalry`, and `Tory Artillery` onto coastal beachheads adjacent to rebel ports.

---

### 15.6 Native American Tribal AI & Raids (`OVL12`, `OVL16:0eda`)

1. **Village Turn Simulation & Musket Preservation (`OVL12:0000`, `152e`):**
   - Civilization level $L \in [0, 3]$ sets cap $P_{\max} = (2L + 3) + (L + 1 \text{ if capital})$.
   - Population growth accumulator (`growthProgress` $\mathrel{+}= \text{population}$) grows village population or spawns Braves at cap; traded muskets (`armedBraves`) only decrement with probability $\frac{1}{\text{difficulty} + 1}$.
   - Herd breeding accumulates $\text{horsePool} = \min((\text{villages} + 25) \times 2, \text{horsePool} + \text{horseHerds})$, mounting Braves when pools permit.
2. **Tory Revolution War Council (`OVL12:1816`):** During Revolution, provoked tribes roll alliance probability $\frac{1}{2(5 - \text{difficulty}) + 1}$ (`1/11` Discoverer .. `1/3` Viceroy), joining Tories (`armedBraves *= 4`, `+100 horsePool`, burning human missions via `@INDIANBURN` & emitting `@INDIANGRUDGE`).
3. **9-Direction Brave AI & Difficulty-Scaled Raids (`OVL12:021a`, `OVL16:0eda`):**
   - Peaceful braves patrol within `patrolRadius` and offer gifts/food (`@INDIANGIVEFOOD`, `@INDIANGIVESTUFF`, `@INDIANBEGFOOD`).
   - Hostile braves execute ambush surprises (`@INDIANSURPRISE`) and raid rolls $\text{rand}(0, 12) - 1 + (\text{diff} - 2) \ge 3 \cdot \text{fortLevel} + 1$. On Discoverer/Explorer ($\text{diff} \le 1$), burning/ship raids are blocked while $\text{turn} < (2 - \text{diff}) \times 40$.

---

### 15.7 AI Declaration of Independence (`OVL03:1e64`, `OVL06:0d3c`)

Each non-withdrawn European AI power tracks rebel supporters $\text{aiRebels} = \min(100, \lfloor \text{totalPop} \times \text{SoL\%} / 100 \rfloor)$ against the difficulty-scaled threshold $\text{requiredRebels} = (8 - \text{difficulty}) \times 10$ (`80` on Discoverer down to `40` on Viceroy), emitting `@OTHERMIGHT` / `@OTHERLESS` warnings and setting `NationData::nationFlags |= Colonize::kNationFlagIndependent`, renaming to `country.independentName`, and emitting `@OTHERGRANTED` once reached.

---

## 16. Music & Audio Track Selection Algorithm

The game engine manages background soundtrack playback, event stingers, and manual selection across four distinct thematic music categories.

---

### 16.1 Music Track Catalog & Thematic Categories

| Category | Track Name | Context / Mood |
| :--- | :--- | :--- |
| **Colonial / Exploration**<br>*(12 Tracks)* | 1. *"Bird Song"*<br>2. *"Smoky Tune"*<br>3. *"Cornwall"*<br>4. *"Shady Grove"*<br>5. *"Fiddler's Dance"*<br>6. *"Jine the Cavalry"*<br>7. *"Joe Clark"*<br>8. *"Little Fiddle"*<br>9. *"Hornpipe"*<br>10. *"Bonny Morn"*<br>11. *"Hole In The Wall"*<br>12. *"Nightingale"* | General exploration, peace, colony management, Atlantic navigation. |
| **Independence / Revolution**<br>*(5 Tracks)* | 1. *"Love Forever"*<br>2. *"York Fusiliers"*<br>3. *"Washington Artillery March"*<br>4. *"Road to Boston"*<br>5. *"Independence Way"* | Post-Declaration of Independence revolutionary gameplay, Continental Army mobilization. |
| **Military & Martial**<br>*(4 Tracks)* | 1. *"The Reveille"*<br>2. *"Successful Campaign"*<br>3. *"Morelli's Lesson"*<br>4. *"To Arms"* | Major combat engagement, colony siege, declaration of war, King's Expeditionary Force landing. |
| **Native American / Tribal**<br>*(4 Tracks)* | 1. *"Indian Victory"*<br>2. *"Natives"*<br>3. *"Tenochtitlan"*<br>4. *"Pizarro at Cuzco"* | Indian village entry, tribal diplomacy, Aztec/Inca city discoveries, native raid defense. |
| **Event Stingers / Fanfares**<br>*(One-Shot)* | - *Founding Father Elected*<br>- *Lost City / Fountain of Youth Found*<br>- *Declaration of Independence Fanfare*<br>- *Victory Anthem* (`CLOSING.TXT`)<br>- *Colonial Defeat / Suppression* | Immediate event cutscenes and woodcuts. |

---

### 16.2 Automatic Playlist Selection Algorithm

When `Background Music` is enabled in `Sound Options`, the engine automatically selects the next track based on the current game phase and contextual events.

```mermaid
flowchart TD
    Start([Song Finishes / Game State Change]) --> CheckOpt{Background Music Enabled?}
    CheckOpt -- No --> Stop[Silence]
    CheckOpt -- Yes --> CheckEvent{Event Music Active?}
    
    CheckEvent -- Yes (Stinger/Cutscene) --> PlayStinger[Play One-Shot Event Stinger]
    PlayStinger --> Resume[Return to Background Playlist]
    
    CheckEvent -- No --> CheckPhase{Is Independence Declared?}
    
    CheckPhase -- Yes --> PoolIndep["Active Pool = Independence Tunes (5 Tracks)"]
    CheckPhase -- No --> CheckContext{"Contextual Screen?"}
    
    CheckContext -- Native Village / Diplomacy --> PoolNative["Active Pool = Indian Tunes (4 Tracks)"]
    CheckContext -- Combat / Siege / War --> PoolMil["Active Pool = Military Tunes (4 Tracks)"]
    CheckContext -- Standard Map / Colony --> PoolColonial["Active Pool = Colonial Tunes (12 Tracks)"]
    
    PoolIndep --> SelectTrack["Select Random Track != Last K Played"]
    PoolNative --> SelectTrack
    PoolMil --> SelectTrack
    PoolColonial --> SelectTrack
    
    SelectTrack --> Play["Invoke Sound Driver: PlayTrack(track_id)"]
```

#### 1. Active Music Pool Resolution
$$\text{ActivePool} = \begin{cases} \text{IndependenceTunes}, & \text{if Independence is declared} \\ \text{IndianTunes}, & \text{if visiting Native Village / Indian diplomacy} \\ \text{MilitaryTunes}, & \text{if active Combat / Siege screen} \\ \text{ColonialTunes}, & \text{otherwise (Main Map / Colony / European Harbor)} \end{cases}$$

#### 2. Non-Repeating Shuffle (LRU Exclusion Filter)
To prevent immediate song repetition, the engine maintains a history ring buffer $\mathcal{H}$ of the last $K$ played tracks ($K = 3$ for Colonial pool, $K = 1$ for smaller pools):

$$\text{CandidateSet} = \{ t \in \text{ActivePool} \mid t \notin \mathcal{H} \}$$
$$\text{SelectedTrack} = \text{UniformRandomChoice}(\text{CandidateSet})$$
$$\mathcal{H} \leftarrow \text{Push}(\mathcal{H}, \text{SelectedTrack})$$

---

### 16.3 Event Music Interruption & Resumption

When an event occurs with `Event Music` enabled:
1. **Fade & Halt:** The current background track is halted or faded.
2. **Play Stinger:** The one-shot event fanfare (e.g. *Founding Father Fanfare* or *Fountain of Youth*) is played to completion.
3. **Playlist Transition:** Once the stinger finishes or the player dismisses the modal dialog:
   - If the game state transitioned (e.g. Declaration of Independence signed), the engine switches to the new pool (`IndependenceTunes`).
   - Otherwise, the background music engine triggers the next song in the active pool.

---

### 16.4 Manual Override (`PICKMUSIC`)

When the user selects a track directly from the **Pick Music** menu:
- The automatic playlist cycle is suspended.
- The sound driver is commanded: `PlayTrack(chosen_track_id)`.
- The chosen track loops continuously until:
  - The player selects a different song.
  - An event stinger interrupts it.
  - The player resets music in `Sound Options`.

---

## 17. Water Color Cycling (`CYCLE.DAT`)

Original MS-DOS `VICEROY.EXE` (`0x77ad7..0x77b0f`, `19ee:000a..01a8`) animates water features continuously on the world map and colony mini-map via VGA DAC palette cycling:

1. **Binary File Structure (`CYCLE.DAT`, 34 bytes):**
   - `uint16_t count` (`1` in stock `CYCLE.DAT`) followed by up to 8 `ColorCycleEntry` records (`length`, `position`, `startIndex`, `delayTicks`).
   - Active stock band: `startIndex = 120` (`0x78`), `length = 8` (palette indices `120..127`), `delayTicks = 35` (`0x23`).

2. **PIT Clock Rate & Rotation Direction:**
   - PIT channel 0 divisor `1960` (`0x7a8`), divided by `2` and `5` (`VICEROY.EXE:0x0e34e`, `1a0d:0011..01cd`):
     $$f_{\text{tick}} = \frac{1193181.8181818}{1960 \times 2 \times 5} \approx 60.8766\text{ Hz}$$
   - Step interval is $35 / f_{\text{tick}} \approx 0.575\text{ s}$ per palette shift.
   - At each step (`position = (position + 1) % length`), entries `[startIndex .. startIndex + length - 1]` rotate **rightward** (`STD` block copy at `19ee:0118..015a`):
     $$\text{out}[\text{start} + k] = \text{VICEROY.PAL}\big[\text{start} + ((k + \text{length} - \text{position}) \bmod \text{length})\big]$$

3. **Affected Map Assets & Incremental Refresh:**
   - Palette indices `120..127` appear in High Seas (`TERRAIN.SS[11]`), Swamp puddles (`TERRAIN.SS[7]`), Major & Minor Rivers (`PHYS0.SS[1..15, 17..31]`), and 3-sided Shoreline Coves (`PHYS0.SS[150..153]`).
   - Non-map UI sprite sheets (`ICONS.SS`, `BUILDING.SS`, `WDCUT*.SS`, `CC-*.SS`, etc.) retain their static palettes unaffected.
   - `GameOptions::waterColorCycling` uses inverted DOS polarity (`0 = enabled`, `1 = disabled`); disabling immediately resets `position = 0` (`VICEROY.EXE:0x22fe9..0x22ff7`).
   - `MapViewportWidget` tracks per-tile cycling flags (`_tileHasCycling`) and incrementally re-renders only visible stale tiles inside `_masterMapTexture` using tile-clipped 8-pass updates.
