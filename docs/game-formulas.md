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
16. [Music & Audio Track Selection Algorithm](#16-music--audio-track-selection-algorithm)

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
  $$\text{Year} = 1600 + \left\lfloor \frac{\Delta - 1}{2} \right\rfloor$$
  $$\text{Season} = \begin{cases} \text{Spring}, & \text{if } \Delta \pmod 2 = 1 \\ \text{Autumn}, & \text{if } \Delta \pmod 2 = 0 \end{cases}$$

### End-Game Limits
- Normal Game Limit: **1800** (Turn 508)
- Hard Cutoff / Extension Limit: **1850** (Turn 608)

---

## 2. Colony Food, Growth & Starvation

Each colonist in a colony (working on tiles, inside buildings, or stationed as garrison inside the colony stockade) consumes food each turn.

### Food Consumption & Horse Breeding
$$\text{Food Required} = 2 \times \text{Colony Population}$$
$$\text{Food Surplus} = \max(0, \text{Gross Food Produced} - \text{Food Required})$$

### Horse Breeding Formula & Pasture Capacity
Colonies with at least 2 horses in stock automatically breed additional horses each turn if food surplus is available:
$$\text{Horse Capacity} = \begin{cases} 8 & \text{if Stables constructed (`colony.buildings.stables == 1`)} \\ 4 & \text{otherwise (pasture base)} \end{cases}$$
$$\text{Horses Bred} = \min\left(\text{Horse Capacity}, \left\lfloor \frac{\text{Food Surplus}}{2} \right\rfloor\right)$$

Each bred horse consumes 1 food unit per turn:
$$\text{Net Food Surplus} = \text{Gross Food Produced} - \text{Total Consumed Food}$$
$$\text{Total Consumed Food} = \text{Food Required} + \text{Horses Bred}$$

In the colony screen food production row ($y = 163$), total consumed food is rendered using a $5 \times 7$ (or $9 \times 7$ for 2 digits) black badge at $x = 4$ followed by stacked icons of the dominant food type ($\text{Sprite } 57$ Fish when $\text{Gross Fish} \ge \text{Gross Crop}$, otherwise $\text{Sprite } 22$ Corn). Surplus food is rendered immediately after the consumed food divider as a single icon of the surplus commodity without a badge when count is $1$.

### Resource Production Tab (Tab 0: $x = 210..302, y = 130..175$)
The bottom-right production tab displays the per-turn resource flow and deficits across three rows:
- **Row 1 ($y = 136$): Raw Crops & Minerals (Sugar, Tobacco, Cotton, Furs, Ore, Silver)**:
  - Compares gross outdoor turn production against indoor workshop worker capacity (`workshopCap`).
  - Consumed input is rendered first (`consumed = min(workshopCap, prod)`).
  - Any raw deficit (`deficit = max(0, workshopCap - prod)`) is rendered with Sprite 55 (authentic Red X overlay) and red number badge text (`PaletteIndex::DeficitRed`, Index 112).
  - Any remaining harvest surplus (`surplus = max(0, prod - workshopCap)`) is rendered next.
- **Row 2 ($y = 150$): Horses & Manufactured Goods (Horses, Rum, Cigars, Cloth, Coats)**:
  - **Horses**: Compares breeding pasture capacity (`horseCap`, 4 or 8) against actual food-allotted breeding (`bred`). Unbred capacity slots are rendered as a horse deficit with Sprite 55 (Red X) overlay and red badge text.
  - **Manufactured Goods**: Compares workshop capacity against outdoor ingredient production. If ingredient flow is insufficient to support full indoor manufacturing, deficit manufactured goods are rendered with Sprite 55 (Red X) overlay.
- **Row 3 ($y = 164$): Heavy Goods & Construction (Lumber, Hammers, Trade Goods, Tools, Muskets)**:
  - **Lumber & Hammers**: Compares carpenter capacity against outdoor lumber harvest. Consumed lumber, deficit lumber with Red X (Sprite 55), surplus lumber, and constructed hammers are displayed sequentially.
  - **Tools & Muskets**: Compares Blacksmith/Armory capacity against available raw inputs (Ore/Tools); deficits are overlaid with Sprite 55 (Red X).
  - **Dynamic Horizontal Spacing**: Horizontal layout begins at $x = 213$ within an available span of 89 px ($x = 213..302$). Groups utilize a base gap of 4 px. When positive slack exists, extra space is dynamically allocated to the transition gap between raw inputs (lumber) and finished outputs (hammers) (expanding to 6–8 px). When horizontal space is constrained by many heavy goods, groups scale down proportionally to fit the available bounds.
- **Number Mode Toggle**: Number mode (`'n'`) superimposes solid black count badges directly over the resource icons without shifting or indenting icons. When an item has a deficit (`overlaySpriteIdx == 55`), the badge number is rendered in bright red (`PaletteIndex::DeficitRed`).

### Net Food Balance
$$\Delta \text{Food} = \text{Gross Food Produced} - \text{Total Consumed Food}$$

### Growth & Starvation Rules
1. **Growth:**
   - Food accumulates in the colony warehouse.
   - When $\text{Warehouse Food} \ge 200$ (evaluated at turn start in `TurnSystem`):
     - Warehouse Food decreases by $200$: $\text{Food} \leftarrow \text{Food} - 200$.
     - A new `Free Colonist` unit (`type = 0`) is spawned on the map at the colony tile `(col.x, col.y)` with full movement allowance (`unit.moves = 0`).
     - A turn notification alert (`@NEWCOLONIST`) is enqueued, presenting the colony Domestic / Colony Advisor portrait (`MSS4.SS`) and dialog message: *"Population increase in %STRING0. New colonist now available."*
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
   - Warehouse Expansion (`buildings.warehouse == 2`): $300$ tons per commodity.
2. **Turn Spoilage (`TurnSystem`):**
   - Food (`item == 0`) is explicitly exempt from warehouse capacity spoilage (accumulates up to 200 for natural population growth).
   - At turn start, non-food commodities ($1..15$) exceeding storage capacity are clamped to current capacity.
   - Triggers advisor notification: `@SPOIL1` (when warehouse is absent or level 1) or `@SPOIL3` (when warehouse expansion is present).
3. **Carrier Cargo Transfers & Warehouse Capacity Check (`ColonyScreen`):**
   - Unloading a cargo hold into colony warehouse checks: $\text{Current Stock} + \text{Unload Amount} > \text{Capacity}$.
   - Food is exempt from warehouse capacity warning checks.
   - For non-food commodities, triggers `@WAREHOUSEFULL` confirmation dialog with Domestic Advisor portrait (`MSS4.SS`):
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

### Base Tile Output Formula
For raw materials gathered on an adjacent map tile (Food, Sugar, Tobacco, Cotton, Furs, Lumber, Ore, Silver):

$$\text{Tile Yield} = \left( \text{Base} + \text{River} + \text{Plow} \right) \times M_{\text{specialist}} + \text{Resource Bonus} + \text{SoL Bonus}$$

Where:
- **$\text{Base}$**: Base yield from terrain type table (`NAMES.TXT`). For Lumberjacks (`job = 5`), the `@FORESTED` table value is doubled ($\times 2$, per `FUN_15d9_18c0`).
- **$\text{River}$**: $+1$ or $+2$ depending on minor vs. major river ($+2$ for Lumberjack in forest).
- **$\text{Plow}$**: $+1$ if improved by Pioneer (Clearing forest transforms tile into unforested equivalent; Plowing unforested tile gives $+1$ Food/Cash crop).
- **$\text{Road}$**: $+2$ for Lumberjack in forest and $+1$ for Ore Miner. Note: Road bonuses are added *after* the specialist doubling multiplier (i.e. $\text{Specialist} \times \text{EffectiveBase} + \text{Road}$).
- **$\text{Coastal Water / Land Border Bonus}$**: In `FUN_15d9_18c0` / `FUN_15d9_1712`, Ocean/Sea Lane Fish base yield ($3$) is modified by the count of adjacent water tiles among the 8 neighbors: $8$ water neighbors ($0$ land) gives $-2$ ($1$ Fish), $6\text{–}7$ water neighbors ($1\text{–}2$ land) gives $-1$ ($2$ Fish), and $0\text{–}5$ water neighbors ($3+$ land) gives $+1$ ($4$ Fish). A Fishery prime resource (`resIdx = 7`) adds $+3$ Fish.
- **$M_{\text{specialist}}$**:
  - Regular Colonist / Free Colonist = $1.0$
  - Expert Specialist (e.g., Expert Farmer, Master Sugar Planter) = $2.0$
  - Indentured Servant = $1.0$ (no outdoor penalty; $-1$ penalty applies only inside colony buildings)
  - Petty Criminal = $1.0$ (no outdoor penalty; $-2$ penalty applies only inside colony buildings)
  - Native Convert = $1.0$ (Convert $+1$ on outdoor gathering)
- **$\text{Resource Bonus}$**: Bonus resource tile modifier (e.g., Prime Tobacco, Minerals, Silver deposit $+2$ to $+4$).
- **$\text{SoL Bonus}$**: Sons of Liberty bonus ($+1$ if $\ge 50\%$, $+2$ if $100\%$).
- **Discoverer Harvest Bonus (`CODE_22:15d9:1caa`)**: On Discoverer difficulty (`difficulty == 0`), all worked outdoor tiles for agricultural and fur harvesting (`job <= 4`, i.e. Food, Sugar, Tobacco, Cotton, Furs) receive a $+1$ yield bonus to `effectiveBase` when base yield $> 0$, which is applied before specialist doubling. Industrial harvesting (Lumberjack `job == 5`, Ore Miner `job == 6`, Silver Miner `job == 7`) does not receive this bonus. On the colony center tile, secondary gathering (cash crop / furs) also receives this $+1$ Discoverer bonus.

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
- **Worked Tiles Yield Badges & Spacing:**
  - Solid black number badge ($5 \times 7$ rect with white numeral) is drawn at $y = \text{py} + 2$ with height 7 ($\text{py} + 2 .. \text{py} + 8$).
  - Starting X for badge: $x = \text{px} + 2$ when yield count $> 4$, and $x = \text{px} + 3$ when yield count $\le 4$.
  - **Resource Icons Layering & Fan-out:**
    - In MS-DOS Colonization, repeating resource icons are drawn *first*, starting under the badge, and the solid black badge overlays the first icon.
    - Starting X for icons:
      - For $7\text{px}$-wide sprites (Corn 22, Fish 57) when $\text{count} \le 4$: $\text{iconsStartX} = \text{actualStartX} + 3$, stepping by $5\text{px}$ ($\text{minStep} = 5, \text{defaultStep} = 5$).
      - For $10\text{px}$-wide sprites (Cotton 25, Lumber 27, Ore 28) and Fish $> 4$: $\text{iconsStartX} = \text{actualStartX} + 2$, stepping by $4\text{px}$ ($\text{minStep} = 3, \text{defaultStep} = 4$).
    - Vertical alignment:
      - 10px-wide sprites (Cotton, Lumber, Ore) and Fish (57) have transparent top padding in `ICONS.SS`; drawing at $y = \text{py} + 1$ ($\text{startY} - 1$) aligns their main body with the badge at $\text{py} + 2..8$.
      - Corn (22) has top stalk pixels at $y = 0$; drawing at $y = \text{py}$ ($\text{startY} - 2$) aligns its stalk with tile row 1 and ears with $\text{py} + 2..8$.
  - **Center tile (Colony):**
    - Top row (Food): Badge ($5 \times 7$) at $\text{px} + 6, \text{py} + 2$, single Corn icon at $\text{px} + 12, \text{py} + 1$.
    - Bottom row (Secondary: Ore/Lumber): Badge at $\text{px} + 3, \text{py} + 15$ with 4 resource icons across $\text{px} + 8..23$ drawn at $\text{py} + 14$ with step 4.
- **Worker Sprite Placement:**
  - Standard colonists (Free Colonist, Indentured Servant, Petty Criminal, Specialists other than Lumberjack) stand on the right at $\text{workerX} = \text{px} + 14, \text{workerY} = \text{py} + 9$, so feet rest at the tile bottom ($\text{py} + 21$) and heads clear the top resource yield icons ($\text{py} + 2..8$).
  - Only the Expert Lumberjack ($\text{Sprite } 86$), which features a wide footprint with sawhorse/shelter, is aligned on the left at $\text{workerX} = \text{px} + 2, \text{workerY} = \text{py} + 8$. Non-specialist lumberjacks (e.g. Petty Criminal assigned to forestry) are standard colonist sprites and remain on the right at $\text{px} + 14$.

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
  2. `Colonist`: Releases the colonist to the map outside the settlement at `(colony.x, colony.y)` as an active unarmed colonist (`moves = 1`, `order = 0`).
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
Inside a manufacturing building with $N$ assigned workers:

$$\text{Raw Units Used} = \min(\text{Warehouse Raw Goods}, \text{Maximum Work Capacity})$$
$$\text{Output Produced} = \sum_{i=1}^{N} \left( \text{Base Building Rate} \times M_{\text{worker}, i} + \text{SoL Bonus} \right) \times M_{\text{Factory}}$$

Where:
- Building levels: In the save file bitmask representation, building tier is encoded cumulatively: Tier 1 = 1 (`0b001`), Tier 2 = 3 (`0b011`), Tier 3 = 7 (`0b111`). Tier 1 (House/Shop) = Base 3; Tier 2 (Trading Post/Storehouse) = Base 6; Tier 3 (Factory) = Base 6 with $M_{\text{Factory}} = 1.5$ multiplier on total output (output 9 for standard colonist, 18 for Master specialist).
- Expert craftsman doubles worker output ($M_{\text{worker}} = 2.0$).
- 1 Unit of Raw Good produces exactly 1 Unit of Finished Good (1:1 conversion ratio). In the Colony Screen Resource Output view, gross manufacturing capacity is displayed rather than clamping to raw inventory stock.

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

1. **Distinguishable Icons vs. True Compaction:**
   - In *Colonization*, icons naturally overlap as a fan/stack across map tiles (e.g. 3–5 food or ore icons on a $24\text{px}$ tile) and in cargo summary slots. Overlapping icons remain visually distinguishable as long as the spacing between successive icons is at least $\text{minStep}$ (typically $2\text{px}$ to $4\text{px}$).
   - An icon stack is **only truly compacted** when all $\text{count}$ icons cannot fit within the available frontage with at least $\text{minStep}$ spacing:
     $$\text{stepToFit} = \begin{cases} \text{defaultStep} & \text{if } \text{count} \le 1 \\ \lfloor (\text{availableWidth} - \text{spriteW}) / (\text{count} - 1) \rfloor & \text{if } \text{count} > 1 \end{cases}$$
     $$\text{isCompacted} = (\text{count} > 1) \land \left( \text{availableWidth} < \text{spriteW} \lor \text{stepToFit} < \text{minStep} \right)$$
   - If $\text{stepToFit} \ge \text{minStep}$:
     - $\text{isCompacted} = \text{false}$.
     - All $\text{count}$ icons are drawn across the available space with $\text{step} = \min(\text{defaultStep}, \text{stepToFit})$.
     - When Number Mode is off, **no number badge is drawn**; each icon remains visible and distinguishable.
   - If $\text{stepToFit} < \text{minStep}$:
     - $\text{isCompacted} = \text{true}$.
     - The icons cannot be distinguished individually without crowding.
     - Icons are compressed down to $\text{minStep}$, and a solid black badge with the exact count in white `FontType::Tiny` (`FONTTINY.FF`) is drawn on top.

2. **Number Badge Visibility & Fanned Icon Stacking:**
   $$\text{shouldDrawNumber} = \text{drawNumber}$$
   - **Number Mode Inactive (Default):** Numbers are disabled across mini-map tiles, building lots, dock grass, and the resource production tab. Repeating commodity icons fan naturally across the available slot without any number badges.
   - **Number Mode Active (`'N'` key toggle):** All resource stacks (mini-map worked tiles, center colony tile, building production slots, dock grass food/bells/crosses, and the bottom-right resource production tab) display solid black badges with the exact count in white `FontType::Tiny` (`FONTTINY.FF`).
   - **Unindented Superimposed Badges:** Resource icons are **never indented** to make room for numbers; they always start at their natural baseline (`iconsStartX = actualStartX`). When Number Mode is active, the number badge is drawn directly on top of (superimposed above) the first icon at `(actualStartX, startY)`. Toggling Number Mode (`'N'`) draws or removes the badge in place with 0 pixels of horizontal shifting across all icons.
   - **Mini-Map Worked Tiles & Center Colony Tile:** On $24 \times 24$ mini-map tiles, resource icons span up to 24px across the tile with `availableWidth = 24`, `center = true`, and $\text{defaultStep} = 8$. When few icons are present (such as 1 or 2 icons), they form a natural cluster with maximum step 8 (icon + 1px spacer) and are centered horizontally within the tile (`centerShift = (24 - totalSpan) / 2`). When 3, 4, or 5+ icons are produced, the icons fan out and expand across the entire tile frontage (`fitStep = (24 - spriteW) / (numIcons - 1)`), utilizing the full horizontal tile space (step 5 for 4 icons, step 4 for 5 icons). The center colony tile applies this horizontal centering to both its top row (primary food yield) and bottom row (secondary yield over palisade base). In Number Mode, the badge is drawn on top at the same $x$ coordinate.

### Warehouse Storage Capacity, Spoilage & Expansion Formula
Each colony has a maximum storage capacity for each of the 16 cargo commodities, determined by warehouse construction tier:

$$\text{Warehouse Capacity} = \begin{cases} 100 & \text{if no warehouse built (`colony.buildings.warehouse == 0`)} \\ 200 & \text{if Warehouse constructed (`colony.buildings.warehouse == 1`)} \\ 300 & \text{if Warehouse Expansion constructed (`colony.buildings.warehouse >= 2`)} \end{cases}$$

- **Visual Rendering**:
  - The Warehouse is rendered on the colony lot using Sprite 15 (44x22) in `BUILDING.SS`.
  - When upgraded to **Warehouse Expansion** (tier 2, cumulative bitmask value 3), the building maintains Sprite 15, and an authentic white number `"2"` with 1px black drop shadow is superimposed in the middle of the warehouse (`layout.warehouse.x + 22, layout.warehouse.y + 8`) using `FontType::Tiny` (`FONTTINY.FF`).
- **Warehouse Bar Rendering**:
  - If a commodity's stored quantity $\text{stock}[s] > \text{Capacity}$, the entire quantity string is displayed in `PaletteIndex::DarkRed` to warn the player of upcoming spoilage.
  - If $100 \le \text{stock}[s] \le \text{Capacity}$, the hundreds digit is rendered in `PaletteIndex::StockYellow` and the remainder in `PaletteIndex::StockBlue`.
  - If $\text{stock}[s] < 100$, the quantity is rendered in `PaletteIndex::StockBlue`.
- **Turn Spoilage (`TurnSystem::advanceTurn`)**:
  - During turn advancement, for colonies without a Custom House (`colony.buildings.customHouse == 0`), any cargo exceeding warehouse capacity spoils:
    $$\text{Spoiled Units} = \max(0, \text{stock}[s] - \text{Warehouse Capacity})$$
    $$\text{stock}[s] \leftarrow \min(\text{stock}[s], \text{Warehouse Capacity})$$
  - Triggers the `@SPOIL1` notification alert for human players with the colony name, spoiled tonnage, and cargo name.

### Horse Breeding Formula
Surplus food is automatically converted into horses if the colony owns at least 2 horses and food balance is positive:
$$\text{Horses Bred} = \min\left( \text{Current Horses}, \left\lfloor \frac{\Delta \text{Food}}{2} \right\rfloor \right)$$
Horses bred are added to the colony's horse stock, and twice that amount of surplus food is consumed ($2 \times \text{Horses Bred}$).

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
In the construction view (View Mode 2), accumulated hammers are rendered using sprite 54 in `ICONS.SS`:
- **Rows**: Up to 3 rows ($y = 149, 155, 161$), starting at $x = 212$.
- **Hammers per Row**: $N = \lceil \text{Project Cost} / 3.0 \rceil$.
- **Dynamic Horizontal Spacing**:
  $$\text{spacing} = \operatorname{clamp}\left(\frac{88.0 - \text{spriteW}}{N - 1}, 1.0, \text{spriteW}\right)$$
  where $\text{spriteW} = 8$. Hammers stack from left to right down to a single visible pixel per hammer when $N$ is large.
- **Tools Requirement Display**:
  If $\text{Tools Required} > 0$, displays `(Requires <Tools Required> Tools)` centered at $x = 256, y = 170$ in `FontType::Tiny`.
  Color is `PaletteIndex::LightGray` (7) if $\text{Warehouse Tools} \ge \text{Tools Required}$, or `PaletteIndex::White` (15) if missing tools.

### Turn-Start Construction Alerts
- **`@NEEDTOOLS` / `@NEEDTOOLS0`**: Triggered when $\text{Hammers} \ge \text{Project Cost}$ and $\text{Warehouse Tools} < \text{Tools Required}$.
  - `@NEEDTOOLS0`: $\text{Warehouse Tools} == 0$.
  - `@NEEDTOOLS`: $\text{Warehouse Tools} > 0$.
  - Placeholders: `%STRING0` = Colony Name, `%STRING1` = Building Name, `%NUMBER0` = Missing Tools ($\text{Tools Required} - \text{Warehouse Tools}$), `%NUMBER1` = Available Warehouse Tools.
- **`@ALREADYHAVE`**: Triggered when $\text{Hammers} \ge \text{Project Cost}$ and the colony already contains that building tier (`Colony::hasBuilding`).
- **Interaction**: Dismissing or activating any of these 3 dialogs opens `ColonyScreen` focused on the colony with View Mode 2 (Construction tab) active.

---

## 5. Sons of Liberty (SoL) & Tory Sentiment

Liberty Bells generate revolutionary sentiment across the colony.

### Bell Production Formula
$$\text{Bells per Turn} = \text{Town Hall Base} + (\text{Statesmen Output} \times M_{\text{Jefferson}}) \times M_{\text{Printing/Newspaper}}$$

- Town Hall base = $1$ Bell (Free).
- Regular colonist = $+3$ Bells.
- Elder Statesman = $+6$ Bells (base $+3 \times 2$).
- Thomas Jefferson (Founding Father 20) grants $+50\%$ ($1.5\times$) specifically to statesman bell yield ($\lfloor \text{yield} \times 3 / 2 \rfloor$).
- Printing Press = $+50\%$ ($1.5\times$); Newspaper = $+100\%$ ($2.0\times$) applied to total bell output.

### Sons of Liberty Percentage
$$\text{SoL \%} = \min\left(100, \left\lfloor \frac{\text{Accumulated Liberty Bells}}{\text{Colony Population} \times K_{\text{diff}}} \times 100 \right\rfloor\right)$$

Where $K_{\text{diff}}$ difficulty divisor:
- Discoverer: $K = 20$
- Explorer: $K = 25$
- Conquistador: $K = 30$
- Governor: $K = 35$
- Viceroy: $K = 40$

### Effects of Rebel Sentiment
- **Rebel Majority ($\text{SoL} \ge 50\%$):** $+1$ to all colony production tiles and factory lines (`REBELMAJORITY`).
- **Rebel Unanimous ($\text{SoL} = 100\%$):** $+2$ to all colony production tiles and factory lines (`REBELUNANIMOUS`).
- **Tory Inefficiency Penalty:**
  Per `GAME.TXT @INEFFICIENT`, when rebel sentiment is low in larger colonies, Tory colonists produce a production penalty:
  $$\text{Tories} = \max\left(0, \text{Population} - \left\lfloor \frac{\text{Population} \times \text{SoL}}{100} \right\rfloor\right)$$
  $$\text{Threshold} = \text{clamp}(10 - \text{Difficulty}, 6, 10) \quad (\text{Discoverer: 10 down to Viceroy: 6})$$
  $$\text{Penalty} = \begin{cases} \left\lfloor \frac{\text{Tories}}{\text{Threshold}} \right\rfloor & \text{if } \text{Tories} \ge \text{Threshold} \\ 0 & \text{otherwise} \end{cases}$$
  Applies $-1$ production penalty per threshold exceeded across worked resource tiles and indoor workshops.
  > [!NOTE]
  > **Authentic Food Exemption**: In authentic DOS Colonization (`CODE_22:FUN_15d9_18c0` and Instruction Manual p. 57), raw land food farming (`job == 0` / Farmer) is strictly exempt from the Tory Inefficiency penalty ("Each colonist produces one less unit of everything except food"). Farmers always harvest their full yield regardless of Tory unrest. Other outdoor resource gathering (including Ocean fishing `job == 8`, lumberjacking `job == 5`, and mining `job == 6`) and indoor workshops suffer the Tory penalty when Tory sentiment is high. Furthermore, raw forested center tiles produce their exact base terrain yield (e.g. Boreal Forest base = 3 Furs, Wetland base = 2 Furs) without artificial adjustments.

---

## 6. Crosses, Religious Freedom & Immigration

### Cross Accumulation & Docks Queue
Colonies produce crosses each turn:
- Base cross production: $1$ Cross/turn (every colony produces 1 base cross even without a church).
- If `colony.buildings.church == 1` (Church): Base increases to $2$ Crosses/turn (`NAMES.TXT` Church yield).
- If `colony.buildings.church == 2` (Cathedral): Base increases to $4$ Crosses/turn (`NAMES.TXT` Cathedral yield).

#### Preacher Production Formula
Colonists assigned to preach in the church (occupation 16: Firebrand Preacher) contribute additional crosses:
- Free Colonist / standard colonist: $+3$ Crosses
- Expert Firebrand Preacher: $+6$ Crosses
- Indentured Servant: $+2$ Crosses ($-1$ indoor penalty)
- Petty Criminal: $+1$ Cross ($-2$ indoor penalty)
When a Cathedral is constructed, the preacher's cross output is doubled ($\times 2$).
William Penn (Founding Father 21) grants a $+50\%$ bonus ($\lfloor \text{yield} \times 3 / 2 \rfloor$) specifically to the preacher cross yield across all player colonies.

### Next Immigrant Cost Formula
The number of crosses required to produce the $N$-th European immigrant recruit on the docks:

$$\text{Crosses Required}(N) = C_{\text{base}} + (N - 1) \times C_{\text{step}}$$

Where:
- Standard: $C_{\text{base}} = 10$, $C_{\text{step}} = 10$ (i.e., 10, 20, 30, 40, 50...).
- **William Penn:** $+50\%$ Cross production across all colonies.
- **William Brewster:** Removes Petty Criminals and Indentured Servants from the dock recruitment queue, allowing player selection.

---

## 7. Education & Specialty Training

Colonies with educational institutions can train colonists into specialists by placing a student colonist and an expert instructor in the school.

### Schoolhouse Slot Layout & Memory Structure
In the Colonization binary save layout, educational pairings are stored in `ColonyData::unk8[12]` organized into 3 faculty slots of 4 bytes each:
- `Byte 0`: `teacherIdx` (Colonist index in population, or `255` if unoccupied)
- `Byte 1`: `studentIdx` (Colonist index in population, or `255` if unoccupied)
- `Byte 2`: `turnsWorked` (Accumulated turns of training)
- `Byte 3`: `turnsRequired` (Total turns needed for completion)

### Institutional Capacity
- **Schoolhouse (`unk1[11] == 1`):** 1 training slot. Teaches Basic skills.
- **College (`unk1[11] == 2`):** 2 training slots. Teaches Basic and Intermediate skills.
- **University (`unk1[11] == 3`):** 3 training slots. Teaches Basic, Intermediate, and Advanced skills.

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
- **Seasoned Scout on foot (`profession == 22`):** Sprite `60` (Scout without horses).
- **Veteran Dragoon on foot (`profession == 23`):** Sprite `102` (Veteran Soldier).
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
  - Armed units (Soldier, Dragoon, Pioneer, Scout) automatically disarm upon joining the colony, refunding weapons/tools (50 muskets, 50 horses, 100 tools) back into colony warehouse stock.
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
- **Thomas Paine:** Generates national Liberty Bells equal to current tax rate each turn.
- **Pocahontas:** All Indian tensions reduced to content; alarm generated half as fast.
- **Father Jean de Brebeuf:** All missionaries function as experts.
- **William Brewster:** Player chooses dock immigrants; removes criminals/servants from dock queue.
- **Bartolome de Las Casas:** All currently existing Indian converts in colonies instantly assimilate into free colonists.
- **William Penn:** Cross production increased by $+50\%$ across all colonies.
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
European commodity prices adjust dynamically based on net transaction volume:

$$\text{Price Adjustment Trigger}: \sum \text{Tons Traded} \ge V_{\text{threshold}}$$

- **Volume Threshold:** $V_{\text{threshold}} \approx 100 \times \text{Base Price} \times \text{Difficulty Scale}$.
- If net exported tons exceeds threshold $\to$ Price drops by $1$ gold (down to commodity price floor).
- If net imported tons exceeds threshold $\to$ Price rises by $1$ gold (up to commodity price ceiling).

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

### King's Tax Hike Algorithm
At periodic intervals (governed by turn count and gold in treasury):
1. The King demands a tax increase of $\Delta \text{Tax} \in [1\%, 8\%]$.
2. Player Choices:
   - **Accept:** Current tax rate increases: $\text{Tax Rate} \leftarrow \text{Tax Rate} + \Delta \text{Tax}$.
   - **Refuse (Boston Tea Party):** The King institutes a **Boycott** on a specific cargo type. The player cannot buy or sell that commodity in Europe until back-taxes are paid or *Jacob Fugger* is in Congress.

### European Dock Colonist Orders & Equipping Engine (`@EUROPEARM` / `@ARMOPTIONS`)
When clicking an actively selected colonist or double-clicking on a dock colonist in Europe, the `@EUROPEARM` modal dialog opens displaying the unit composite icon (16×16 with national emblem badge) in the top-left of the dialog box alongside the prompt `"European dock options:"`.

All units arriving at the European dock—including recruited immigrants (`openRecruitDialog`), purchased artillery (`openPurchaseDialog`), trained specialists from the Royal University (`openTrainDialog`), and natural religious cross immigrant milestones (`TurnSystem::advanceTurn`)—are initialized with the **Sentry** order (`order = 1` / `UnitActionSystem::kOrderSentry`) by default, enabling automatic boarding onto the next departing ship.

#### Format Token Substitutions
- `%NUMBER0$`: If unit is Soldier or Dragoon, set to $50 \times \text{bidPrice}(\text{Muskets})$ (selling amount). Otherwise, set to $50 \times \text{askPrice}(\text{Muskets})$ (equipping cost).
- `%NUMBER1$`: If unit is Pioneer, set to $100 \times \text{bidPrice}(\text{Tools})$ (selling amount). Otherwise, set to $100 \times \text{askPrice}(\text{Tools})$ (equipping cost).
- `%NUMBER2$`: If unit is Scout or Dragoon, set to $50 \times \text{bidPrice}(\text{Horses})$ (selling amount). Otherwise, set to $50 \times \text{askPrice}(\text{Horses})$ (equipping cost).

#### Option Availability & Mutation Rules
1. **Don't get on next ship (`actionId = 0`):** Available when `order == 1` (default dock state: Sentry / Board next ship). Sets `order = 0` (cancels sentry duty so unit remains on dock).
2. **Board next ship (`actionId = 1`):** Available when `order != 1`. Sets `order = 1` (restores sentry duty to board next departing ship).
3. **Move to front of dock (`actionId = 2`):** Available when dock position index $> 0$. Swaps unit to front of dock.
4. **Arm with Muskets (`actionId = 3`):** Available when `type \in {Colonist, Scout}`, `profession != IndianConvert`, and Muskets not boycotted. Costs $50 \times \text{askPrice}(\text{Muskets})$ (disabled if treasury insufficient). Colonist $\to$ Soldier; Scout $\to$ Dragoon.
5. **Sell Muskets (`actionId = 4`):** Available when `type \in {Soldier, Dragoon}` and Muskets not boycotted. Gains $50 \times \text{bidPrice}(\text{Muskets})$. Soldier $\to$ Colonist; Dragoon $\to$ Scout.
6. **Equip with Tools (`actionId = 5`):** Available when `type == Colonist`, `profession != IndianConvert`, and Tools not boycotted. Costs $100 \times \text{askPrice}(\text{Tools})$ (disabled if treasury insufficient). Colonist $\to$ Pioneer (tools = 100).
7. **Sell Tools (`actionId = 6`):** Available when `type == Pioneer` and Tools not boycotted. Gains $100 \times \text{bidPrice}(\text{Tools})$. Pioneer $\to$ Colonist.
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

#### Passability Constraints
- **Naval Units:** Passable only on Ocean, Sea Lane, Lake, or friendly coastal colony harbors.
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
| **Build Road** | `R` | $3$ turns | $20$ tools | Sets Layer 1 road bitmask (`0x10`); connects colony road network |
| **Plow Field** | `P` | $5$ turns | $20$ tools | Sets Layer 1 plow bitmask (`0x20`); $+1$ Food / Cash crop tile yield |
| **Clear Forest** | `P` | $8$ turns | $20$ tools | Converts forest tile to unforested base; delivers $20$ Lumber to nearest colony; **land cannot be re-forested** |

- **Hardy Pioneer Bonus:** Units with innate `Profession::HardyPioneer` complete improvements at double speed ($T_{\text{req}} \leftarrow \lceil T_{\text{req}} / 2 \rceil$).
- **Tool Depletion:** Upon completing work, $20$ tools are deducted from the unit's tool pool. When tools reach $0$, the unit reverts to a Free Colonist (`UnitType::Colonist`).

---

### 10.5 Transport Chains & Field Operations
- **Cargo / Passenger Holds:**
  - Caravel / Privateer: $2$ holds
  - Merchantman / Frigate: $4$ holds
  - Galleon / Man-O-War: $6$ holds
  - Wagon Train: $2$ holds
- **Transport Chain Traversal:**
  Transports and co-located units maintain an intrusive doubly-linked list (`nextUnitIdx`, `prevUnitIdx`). Traversal uses bidirectional breadth-first search starting from the carrier, never traversing across another naval unit. In colonies, the chain links all units present on the colony tile; units in the settlement without `kOrderSentry` (`order != 1`, such as free colonists or military units with `order == 0`) are ground colony units stationed in the settlement and are not passengers aboard docked ships, even if linked on the tile chain. Cargo/passenger hold rendering is also guarded by `holdsOccupied`.
- **Boarding:**
  - **Field Move:** Moving a land unit onto an adjacent ocean tile containing a friendly naval transport with open holds loads the passenger (`unit->order = kOrderSentry`, `holdsOccupied` increments, linked into `transportChain`).
  - **Colony / Port:** In `ColonyScreen`, selecting a military unit and clicking a docked ship loads the unit into the ship's hold.
- **Synchronous Passenger Movement:**
  When a naval transport moves via `MovementSystem::executeMove` or multi-turn GoTo drag movement, all contained units (`getContainedUnits`) are moved synchronously to the destination `(toX, toY)` with their movement points preserved ($S_{\text{passenger}} \leftarrow S_{\text{passenger}}$).
- **Map Viewport Rendering & Selection Suppression:**
  Units aboard a carrier (`MovementSystem::getCarrierUnitIndex(state, unitIndex) >= 0`) are suppressed from standalone map piece rendering in `MapViewportWidget::renderUnits` and are excluded from map mouse-click selection/cycling (`handleMouseClick`).
- **Multi-Ship Co-Location:**
  When multiple friendly ships occupy the same tile, each ship strictly moves only the units associated with its own transport chain. Sentry units belonging to one ship will not be moved by or transferred to another ship.
- **Disembarkation:**
  Disembarking onto an adjacent land tile or into a colony unlinks the unit from the transport chain, decrements `holdsOccupied`, sets `order = kOrderNone`, and exhausts remaining movement points ($S \leftarrow 0$).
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
| **10** | `@SCREWED` | **Sacred Burial Ambush (No Choice)**: Unit inadvertently plunders sacred burial mounds. Immediately escalates Indian alarm and chains to burial resolution. | `51` (`0x33`) | Follow-up `@BURIAL1..3` |

#### Burial Ground Follow-Up Outcomes
When searching burial mounds (`@LOSTCITY4` Option 0 or `@SCREWED`), a secondary outcome dialog is triggered:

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
- **`AdvisorType::Religious` (`MSS0.SS`, ID 0):** High seas navigation, naval combat, disbanding, routing (`SAILHOME`, `SHIPCOMBAT`, `DISBANDSHIP`, `ROUTELOOP`, etc.).
- **`AdvisorType::Economic` (`MSS1.SS`, ID 1):** Taxation, trade boycotts, continental congress, embargoes, revolts (`TEAPARTY`, `INDEPENDENCE`, `KINGBUY`, `KINGMOBILIZE`, etc.).
- **`AdvisorType::Political` (`MSS2.SS`, ID 2):** Court, European dock recruitment, royal purchases, treaties, wars (`RECRUIT`, `PURCHASE`, `SUCCESSION`, `DECLAREWAR`, `SIGNTREATY`, etc.).
- **`AdvisorType::Exploration` (`MSS3.SS`, ID 3):** Landfalls, discovery, terrain improvements, rumors (`LANDHO`, `LANDFALL`, `LANDFALL2`, `NOPLOW`, `NOROAD`, `LOSTCITY0..9`, `BURIAL1..3`, etc.).
- **`AdvisorType::Military` (`MSS4.SS`, ID 4):** Combat losses, colony unrest, dead converts, heresy (`UNREST`, `DEADCONVERTS`, `HERESY0..1`, `NEWCOLONIST`, etc.).
- **`AdvisorType::IndianAffairs` (`MSS5.SS`, ID 5):** Native diplomacy, clear-cutting complaints, warehouse overflows, raids (`CLEARCUT`, `WAREHOUSEFULL`, `KEEPSTOCKADE`, `RAIDSTORES..GOLD`, etc.).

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
- **Fast Piece Slide Increment:** Enabled via bit 2 of `gameOptions` (`@GAMEOPTIONS` option 2), piece translation steps in 2-pixel strides (8 steps) or with halved delay:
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
- All pacing constants are defined centrally in [`MovementAnimationConstants.h`](file:///Users/maxime/Projects/Viceroy/src/viceroy/include/game/MovementAnimationConstants.h).

---

## 11. Combat Resolution & Loss Hierarchy

### Combat Strength Calculation
$$\text{Effective Attack} = \text{Base Attack} \times \prod (1 + \text{Bonus}_{\text{att}})$$
$$\text{Effective Defense} = \text{Base Defense} \times \prod (1 + \text{Bonus}_{\text{def}})$$

### Modifiers

| Modifier | Condition | Value |
| :--- | :--- | :--- |
| **Veteran Status** | Veteran Soldier / Veteran Dragoon | $+50\%$ ($1.5\times$) |
| **Mounted Charge** | Dragoon attacking in open unforested terrain | $+50\%$ |
| **Artillery vs Colony** | Artillery attacking settlement / open ground | $+100\%$ |
| **Terrain Defense** | Forest / Hills / Mountains / Swamp | $+50\% / +100\% / +150\% / +50\%$ |
| **Fortified Unit** | Order 6 (`kOrderFortified`, after 1 turn of preparation) | $+50\%$ (Order 5 gives $+0\%$, Order 6 gives $+50\%$ and dark tone nation 'F' badge) |
| **Fortifications** | Stockade / Fort / Fortress | $+100\% / +150\% / +200\%$ |
| **Artillery in Defense** | Artillery defending inside settlement/fort | $+100\%$ (negated if fortress breached) |
| **Ambush Bonus** | Indian brave attacking/defending in forest against European | $+100\%$ (negated if player has *George Washington*) |

### Outcome Probability
The probability that the Attacker defeats the Defender:

$$P(\text{Attacker Wins}) = \frac{\text{Effective Attack}}{\text{Effective Attack} + \text{Effective Defense}}$$

### Unit Loss & Demotion Cascade

```
[Veteran Dragoon] -> (Loss) -> [Veteran Soldier] (Horses lost)
[Veteran Soldier] -> (Loss) -> [Free Colonist / Specialist] (Muskets lost)
[Armed Colonist]  -> (Loss) -> [Unarmed Colonist]
[Unarmed Colonist]-> (Loss) -> [Captured as Prisoner / Slain]

[Artillery]       -> (Loss) -> [Damaged Artillery]
[Damaged Art.]    -> (Loss) -> [Destroyed]

[Naval Ship]      -> (Loss) -> [Damaged; sent to home European port for repairs]
[Privateer]       -> (Loss) -> [Sunk permanently]
```

---

## 12. Native American Tribes, Alarm & Missions

### Tribal Alarm & Tension Formula
$$\text{Tension} = \text{Base Aggression} + \frac{\text{Colony Population}}{\text{Distance to Village}} + \text{Armed Units Encroaching} - \text{Missionary Bonus}$$

- **Land Encroachment:** Founding a colony or plowing within 1 tile of an Indian village increases alarm by $+20$/turn.
- **Pocahontas:** Caps native alarm and reduces tension accumulation rate by $50\%$.
- **Jesuit Missionary:** Stationing an Expert Jesuit Missionary in a village converts natives into **Native Converts** with rate:
  $$P(\text{Convert per turn}) = \frac{\text{Bells Produced in Mother Colony}}{100} \times 1.5$$

### Native Land Purchase & Colonist Movement Formula (`@INDIANLAND`)
When assigning a colonist or outside unit onto an Indian-claimed tile in `ColonyScreen`:

1. **Claim Detection**:
   - Tile layer 2 owner bits `(l2 >> 4) & 0x0F` in $[4..11]$ (Tribe index = $\text{owner} - 4$), or active native village within Chebyshev distance $\le 1$.
   - Unclaimed / European tiles have $\text{owner} < 4$.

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
     - If $\text{Treasury Gold} \ge \text{Compensation}$: Gold is deducted, layer 2 tile owner is updated to `colony.nation`, colonist is assigned to the tile, and follow-up `@INDIANBRIBE` is displayed with the chieftain portrait.
     - If $\text{Treasury Gold} < \text{Compensation}$: Move is canceled, colonist returns to origin, and `@NOTENOUGH` is displayed with Economic/Treasury Advisor portrait `MSS2.SS` and current gold in `%NUMBER0`.
   - **Option 2 ("You are mistaken; this is OUR land now!")**:
     - Layer 2 tile owner is updated to `colony.nation`, colonist is assigned to the tile, and tribal aggression increases:
       $$\text{aggr}_{\text{new}} = \min(100, \text{aggr}_{\text{current}} + 20)$$

---

## 13. War of Independence & Expeditionary Forces

### Declaration of Independence Requirements
- Overall National Sons of Liberty sentiment $\ge 50\%$ across all colonies.

### King's Royal Expeditionary Force (REF) Scaling
Throughout the game, for every $100$ Liberty Bells generated before the declaration:

$$\Delta \text{Royal Force} \propto \frac{\text{National Liberty Bells}}{K_{\text{King}}}$$

The King purchases reinforcements:
- **Royal Regulars** (Infantry, Strength 5)
- **Royal Cavalry** (Cavalry, Strength 7)
- **Royal Artillery** (Strength 5)
- **Men-O'-War** (Naval Strength 18)

### French / Foreign Intervention Force
Once Independence is declared, accumulating post-declaration Liberty Bells summons the French Intervention Force:

$$\text{Post-Declaration Bells Required} = 100 \times \text{Difficulty Multiplier}$$

- Unlocks French Army and French Navy assistance (Regulars, Dragoons, and Ships-of-the-line).

---

## 14. Final Victory Score & Rating

Upon defeating the King's Expeditionary Force, the player's final score is calculated:

### Score Formula
$$\text{Score} = \left( \text{Pop}_{\text{citizens}} \times 2 + \text{Treasury Bonus} + \text{SoL Bonus} + \text{KEF Defeated} - \text{Turn Penalty} \right) \times M_{\text{difficulty}}$$

Where:
- $\text{Pop}_{\text{citizens}}$: Total free citizens and specialists in independent colonies ($+2$ points each).
- $\text{Treasury Bonus}$: $+1$ point per $1,000$ gold.
- $\text{SoL Bonus}$: $+2$ points per $1\%$ final national Sons of Liberty sentiment.
- $\text{Turn Penalty}$: Points deducted for turns taken past 1776.
- $M_{\text{difficulty}}$:
  - Discoverer: $1.0\times$
  - Explorer: $1.25\times$
  - Conquistador: $1.5\times$
  - Governor: $1.75\times$
  - Viceroy: $2.0\times$

### Historical Rank Assignment
- $> 1000$ pts: **George Washington / Continental General**
- $800 - 999$ pts: **Thomas Jefferson**
- $600 - 799$ pts: **Benjamin Franklin**
- $400 - 599$ pts: **Alexander Hamilton**
- $200 - 399$ pts: **John Adams**
- $< 200$ pts: **Benedict Arnold**

---

## 15. Artificial Intelligence (AI) Formulas & Decision Engines

This section specifies the decision rules, scoring heuristics, and state machines governing both European AI competitors and Native American tribes.

---

### 15.1 European Leader Personalities & Base Traits

Each AI leader's baseline diplomatic and strategic behavior is parameterized by three fundamental personality values ($\in \{-1, 0, +1\}$):

| Nation | Leader | Aggressive ($A_{\text{lead}}$) | Expansionist ($E_{\text{lead}}$) | Militaristic ($M_{\text{lead}}$) | Strategic Focus |
| :--- | :--- | :---: | :---: | :---: | :--- |
| **England** | Sir Walter Raleigh | $+1$ | $-1$ | $0$ | Aggressive expansion, colonial border friction |
| **France** | Jacques Cartier | $0$ | $+1$ | $0$ | Native diplomacy, fur trade, territorial spread |
| **Spain** | Christopher Columbus | $+1$ | $0$ | $-1$ | Native conquest (Aztec/Inca gold), treasure transport |
| **Netherlands** | Michiel De Ruyter | $-1$ | $0$ | $+1$ | Merchant trade fleet, privateer raiding, strong defense |

---

### 15.2 AI Colony Site Evaluation Heuristic

When a European AI Pioneer or Colonist searches for a new settlement location, each prospective map tile $(x, y)$ is assigned a **Colony Site Score**:

$$\text{SiteScore}(x, y) = \text{CenterYield} + \sum_{k=1}^{8} \text{TileScore}(x_k, y_k) + B_{\text{port}} - P_{\text{neighbor}} - P_{\text{native}}$$

#### 1. Individual Tile Scoring
$$\text{TileScore} = 3.0 \times \text{FoodYield} + 2.0 \times \max(\text{Sugar}, \text{Tobacco}, \text{Cotton}, \text{Furs}) + 1.5 \times \text{OreYield} + 1.0 \times \text{LumberYield} + 2.5 \times \text{SilverYield}$$

#### 2. Strategic Modifiers
- **Coastal / Port Bonus ($B_{\text{port}}$):**
  - Coastal tile (adjacent to ocean / sea lane) $\to B_{\text{port}} = +25$.
  - Landlocked tile $\to B_{\text{port}} = 0$ (heavily deprioritized for initial colonies).
- **Proximity Penalty ($P_{\text{neighbor}}$):**
  - Distance $d \le 2$ tiles from existing friendly colony $\to P_{\text{neighbor}} = \infty$ (illegal/invalid).
  - Distance $d = 3$ tiles $\to P_{\text{neighbor}} = 15$.
  - Distance $d \in [4, 7]$ tiles $\to P_{\text{neighbor}} = 0$ (ideal spacing).
  - Distance $d > 10$ tiles $\to P_{\text{neighbor}} = (d - 10) \times 3$ (isolation penalty).
- **Native Settlement Penalty ($P_{\text{native}}$):**
  - Inside or adjacent to Indian Village $\to P_{\text{native}} = 30 \times (1 - E_{\text{lead}})$.

---

### 15.3 AI Colony Construction Priorities

The AI selects the next building to construct in a colony using a priority evaluation hierarchy:

1. **Survival & Access Tier:**
   - If Coastal and Colony has no **Docks** $\to$ Priority = $100$ (Construct Docks).
   - If Population $\ge 3$ and Colony has no **Stockade** $\to$ Priority = $90$ (Construct Stockade).
2. **Economic Processing Tier:**
   - If Warehouse raw material (e.g. Sugar) accumulates $\ge 40$ tons and respective workshop (Distillery) is missing $\to$ Priority = $80$.
   - If Warehouse total cargo $\ge 150$ tons and no **Warehouse Expansion** $\to$ Priority = $75$.
3. **Military & Liberty Tier:**
   - If Colony Population $\ge 4$ and at War $\to$ Priority = $70$ (Construct Armory / Fort).
   - If Turn Count $> 150$ and Colony has no **Town Hall / Newspaper** $\to$ Priority = $65$ (Construct Printing Press).
4. **Advanced Tier:**
   - If Population $\ge 8$ and no **Schoolhouse / College** $\to$ Priority = $50$.

---

### 15.4 AI Diplomatic Stance & War Decision Formula

Every 4 turns, each European AI evaluates its diplomatic relationship with every other power (Human and AI).

#### Tension / War Score Formula
$$\text{WarScore} = 25 \times A_{\text{lead}} + 30 \times \left(\frac{\text{AI Military Strength}}{\text{Target Military Strength}} - 1.0\right) + \text{Friction}_{\text{border}} + \text{Tension}_{\text{treaty}} - 40 \times \text{TreatyActive}$$

Where:
- **$\text{Friction}_{\text{border}}$**: $+10$ for each colony within 6 tiles of target's colonies.
- **$\text{Tension}_{\text{treaty}}$**: $+20$ if European Peace Treaty expired or European War event occurred in `GAME.TXT`.
- **$\text{TreatyActive}$**: $1$ if active peace treaty exists, $0$ otherwise.

#### Stance Transitions
- If $\text{WarScore} > 40$: AI breaks treaty and **Declares War**.
- If $15 < \text{WarScore} \le 40$: AI adopts **Hostile / Demanding Stance** (demands gold tribute or territorial concessions).
- If $-20 \le \text{WarScore} \le 15$: AI maintains **Peaceful Stance**.
- If $\text{WarScore} < -20$: AI is eager to sign an **Alliance / Peace Treaty**.

---

### 15.5 AI European Transatlantic Shipping State Machine

AI merchant and naval vessels operate under a deterministic mission state machine:

```
[In Port America] 
       │ (Cargo >= 50 tons OR Hold Full)
       ▼
[Sailing East (Atlantic)] ───(Transit Turns = 3)───► [In Europe Port]
                                                           │
                                                           │ (1. Sell Cargo)
                                                           │ (2. Buy Tools/Muskets/Horses)
                                                           │ (3. Load Recruits)
                                                           ▼
[Sailing West (America)] ◄───(Transit Turns = 3)─── [Leave Europe]
```

- **Cargo Priority for Loading in Europe:**
  1. Recruits on Docks (Specialists $\to$ Free Colonists $\to$ Servants).
  2. Tools (if colonial stockpiles $< 100$).
  3. Muskets & Horses (if militaristic focus or at war).
  4. Trade Goods (for native commerce).

---

### 15.6 Native American Tribal AI & Behavior

#### 1. Tribe Categories & Initial Dispersal

| Tribe Class | Tribes | Base Alarm ($A_0$) | Aggressiveness | Capital Gold | Skill Taught |
| :--- | :--- | :---: | :---: | :---: | :--- |
| **Nomadic / Woodland** | Apache, Sioux, Tupi | $30$ | High ($+1$) | $50 – 200$ | Scout, Trapper, Farmer |
| **Agrarian** | Arawak, Cherokee, Iroquois | $10$ | Medium ($0$) | $100 – 400$ | Planters (Sugar, Tobacco, Cotton) |
| **Advanced Empire** | Aztec, Inca | $20$ | High ($+1$) | $2000 – 8000$ | Master Miner, Silver Miner |

#### 2. Tribal Alarm Accumulation Formula
Each village maintains an individual alarm level $\in [0, 100]$:

$$\Delta \text{Alarm} = \frac{\text{Colony Pop}}{\max(1, \text{Distance})} + 5 \times N_{\text{Armed Units in Territory}} + 20 \times \text{PlowSacredLand} - 15 \times \text{ActiveMissionary} - 10 \times \text{PocahontasActive}$$

#### 3. Native Raid Decision
A village launches a war party/raid against a European settlement or unit if:

$$\text{RaidScore} = \text{Alarm} + 20 \times \text{Aggressiveness} - 15 \times \text{ColonyGarrisonStrength} > 60$$

- **Target Priority:**
  1. Unescorted Wagon Trains or Pioneers on rural tiles.
  2. Unfortified Colonies with Population $\le 3$.
  3. Fortified Colonies (only if $\text{Alarm} \ge 90$ or Empire status).

#### 4. Brave Upgrades & Weapon Acquisition
When a native village acquires weapons or horses through trade or raiding:
- $\text{Village Muskets} \ge 50 \to$ Spawns **Armed Brave** (Strength $2 \to 3$).
- $\text{Village Horses} \ge 50 \to$ Spawns **Mounted Brave** (Strength $2 \to 4$, Movement $1 \to 4$).
- Both Muskets $\ge 50$ and Horses $\ge 50 \to$ Spawns **Mounted & Armed Brave** (Strength $5$, Movement $4$).

---

### 15.7 AI Declaration of Independence Threshold

AI European nations evaluate declaring independence each turn starting in **1750** (Turn 308).

#### AI Independence Criteria
The AI declares independence if **all** of the following conditions are met:
1. $\text{Overall Sons of Liberty} \ge 60\%$.
2. $\text{Total Continental Units} \ge 0.75 \times \text{King's REF Unit Count}$.
3. $\text{Colonies with Stockade / Fort} \ge 70\%$.
4. Total Arsenal Muskets + Equipped Soldiers $\ge 2 \times \text{Total Colonies}$.

Upon declaration, all AI military units immediately convert into Continental Regulars and Continental Cavalry.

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
    
    CheckPhase -- Yes --> PoolIndep[Active Pool = Independence Tunes (5 Tracks)]
    CheckPhase -- No --> CheckContext{Contextual Screen?}
    
    CheckContext -- Native Village / Diplomacy --> PoolNative[Active Pool = Indian Tunes (4 Tracks)]
    CheckContext -- Combat / Siege / War --> PoolMil[Active Pool = Military Tunes (4 Tracks)]
    CheckContext -- Standard Map / Colony --> PoolColonial[Active Pool = Colonial Tunes (12 Tracks)]
    
    PoolIndep --> SelectTrack[Select Random Track != Last K Played]
    PoolNative --> SelectTrack
    PoolMil --> SelectTrack
    PoolColonial --> SelectTrack
    
    SelectTrack --> Play[Invoke Sound Driver: PlayTrack(track_id)]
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
