# Colonization Game Data Reference

This document provides a comprehensive reference for all game data in Sid Meier's Colonization (1994). All data is sourced from the original game's text files.

> [!IMPORTANT]
> **Data-Driven Architecture & Zero Hardcoding Policy**
> All values, numerical parameters, yields, unit statistics, costs, and text labels detailed in this reference are defined in the original game assets (`NAMES.TXT`, `GAME.TXT`, `LABELS.TXT`, `MENU.TXT`, `PEDIA.TXT`, `COLONY.TXT`, `TRIBE.TXT`).
> - **Never hardcode these values in C++ source files**.
> - At runtime, all gameplay systems, models, formulas, and UI widgets must query these values dynamically through `Colonize::GameData` and `Colonize::TextParser`.
> - The tables below serve as an engineering reference and validation baseline for verifying runtime parsing against original game assets.
>
> **Palette Colors Policy**
> All UI colors and text styles (including `@COLORS` from `NAMES.TXT`) must be rendered using indices from the authentic 256-color palette (`VICEROY.PAL` / `PaletteConstants.h` / `PaletteIndex`), never ad-hoc RGB literals.

---


## Table of Contents

1. [Data Files Overview](#data-files-overview)
2. [Nations & Leaders](#nations--leaders)
3. [Terrain Types](#terrain-types)
4. [Special Resources](#special-resources)
5. [Cargo & Trade](#cargo--trade)
6. [Professions & Skills](#professions--skills)
7. [Unit Types](#unit-types)
8. [Buildings](#buildings)
9. [Indian Tribes](#indian-tribes)
10. [Founding Fathers](#founding-fathers)
11. [Difficulty Levels](#difficulty-levels)
12. [Game Events](#game-events)

---

## Data Files Overview

The game stores its configuration and text data in several `.TXT` files:

| File | Purpose |
|------|---------|
| `NAMES.TXT` | Core game constants: terrain, nations, units, buildings, professions, tribes, Founding Fathers |
| `GAME.TXT` | All in-game messages, dialogs, and UI text |
| `PEDIA.TXT` | Colonizopedia encyclopedia entries for all game concepts |
| `COLONY.TXT` | Default colony names for each nation (with historical founding dates) |
| `TRIBE.TXT` | Historical dispersal coordinates for Indian tribes on the America map |
| `WOODCUT.TXT` | Event titles displayed with woodcut illustrations |
| `LABELS.TXT` | Short UI labels and status text |
| `MENU.TXT` | Menu structure and navigation text |
| `OPENING.TXT` | Opening sequence text and credits |
| `CLOSING.TXT` | Ending sequence text |

---

## Nations & Leaders

> Source: `NAMES.TXT` — `@COUNTRY`, `@NATIONALITY`, `@HOMEPORT`, `@COLONYNAME`, `@INDEPENDENT`, `@LEADERNAME`

### Playable Nations

| Index | Nation | Nationality | Color | Home Port | Colony Name | Independent Name |
|-------|--------|-------------|-------|-----------|-------------|------------------|
| 0 | England | English | 12 | London | New England | United States of America |
| 1 | France | French | 9 | La Rochelle | New France | Republic of Quebec |
| 2 | Spain | Spanish | 14 | Seville | New Spain | Republic of Mexico |
| 3 | Netherlands | Dutch | 13 | Amsterdam | New Netherlands | Republic of Surinam |

### Leaders

Each leader has personality traits that affect AI behavior:

| Index | Leader | Nation | Aggressive | Expansionist | Militaristic |
|-------|--------|--------|------------|--------------|--------------|
| 0 | Walter Raleigh | England | +1 | -1 | 0 |
| 1 | Jacques Cartier | France | 0 | +1 | 0 |
| 2 | Christopher Columbus | Spain | +1 | 0 | -1 |
| 3 | Michiel De Ruyter | Netherlands | -1 | 0 | +1 |

### Mission Naming

> Source: `NAMES.TXT` — `@MISSION`

When establishing missions, the naming prefix varies by nation:
- **England**: "Church of [Village]"
- **France**: "Sainte Marie de [Village]"
- **Spain**: "Santa Maria del [Village]"
- **Netherlands**: "Church of [Village]"

---

## Terrain Types

> Source: `NAMES.TXT` — `@UNFORESTED`, `@FORESTED`, `@OTHER`

Terrain data format: `Name, Movement Cost, Defense Bonus, Improvement Cost, Base Value`

### Unforested Terrain (Index 0-7)

| Index | Terrain | Move | Def | Improve | Value | Best Yields |
|-------|---------|------|-----|---------|-------|-------------|
| 0 | Tundra | 1 | 0 | 4 | 2 | Ore (2), Food (2) |
| 1 | Desert | 1 | 0 | 3 | 2 | Ore (2), Cotton (1) |
| 2 | Plains | 1 | 0 | 3 | 4 | Food (4), Cotton (2), Ore (1) |
| 3 | Prairie | 1 | 0 | 3 | 4 | Cotton (3), Food (2) |
| 4 | Grassland | 1 | 0 | 3 | 4 | Tobacco (3), Food (2) |
| 5 | Savannah | 1 | 0 | 3 | 4 | Sugar (3), Food (3) |
| 6 | Marsh | 2 | 1 | 5 | 2 | Ore (2), Tobacco (2), Food (2) |
| 7 | Swamp | 2 | 1 | 7 | 2 | Sugar (2), Ore (2), Food (2) |

### Forested Terrain (Index 8-15)

Forest terrain provides lumber and fur yields, with defensive bonuses:

| Index | Terrain | Move | Def | Improve | Value | Best Yields |
|-------|---------|------|-----|---------|-------|-------------|
| 8 | Boreal | 2 | 2 | 4 | 3 | Furs (3), Lumber (2), Ore (1) |
| 9 | Scrub | 1 | 2 | 4 | 1 | Furs (2), Lumber (1), Ore (1) |
| 10 | Mixed | 2 | 2 | 4 | 3 | Furs (3), Lumber (3), Food (2) |
| 11 | Broadleaf | 2 | 2 | 4 | 3 | Furs (2), Lumber (2) |
| 12 | Conifer | 2 | 2 | 4 | 3 | Lumber (3), Furs (2), Tobacco (1) |
| 13 | Tropical | 2 | 2 | 6 | 3 | Furs (2), Lumber (2), Food (2), Sugar (1) |
| 14 | Wetland | 3 | 2 | 6 | 1 | Furs (2), Lumber (2), Ore (1), Tobacco (1) |
| 15 | Rain | 3 | 3 | 7 | 1 | Lumber (2), Furs (1), Sugar (1), Ore (1) |

### Other Terrain (Index 16-20)

| Index | Terrain | Move | Def | Improve | Value | Notes |
|-------|---------|------|-----|---------|-------|-------|
| 16 | Arctic | 2 | 0 | 4 | 0 | No yields |
| 17 | Ocean | 1 | 0 | 2 | 3 | Fish (3) |
| 18 | Sea Lane | 1 | 0 | 2 | 0 | Fish (3), faster naval movement |
| 19 | Mountains | 3 | 6 | 7 | 2 | Ore (4), Silver (1), highest defense |
| 20 | Hills | 2 | 4 | 4 | 2 | Ore (4), Food (1) |

### Terrain Modifiers

> Source: `NAMES.TXT` — `@OTHER_NAMES`

- **Forest**: Adds lumber and fur yields, +2 defense, +1 movement cost
- **River**: +1 movement (along river), enables fishing
- **Major River**: +2 trade bonus, enables large ship navigation
- **Road**: Reduces movement cost to 1/3
- **Plow**: +1 food yield (unforested only)

---

## Special Resources & Lost City Rumors

> Source: `NAMES.TXT` — `@RESOURCE`, `PHYS0.SS`

In DOS Colonization, natural resources and Lost City Rumors are not stored as static byte arrays in the save file. Instead, they are generated deterministically across an $8 \times 8$ tile block grid based on seeds stored in the save file's `TailData::mapFeatureSeed` (`0x264`, with fallback to `0x6C` if zero):

$$\text{prime\_offset} = \text{TailData}.\text{mapFeatureSeed} \ \& \ 0x0F$$
$$\text{lcr\_offset} = (\text{TailData}.\text{mapFeatureSeed} \gg 4) \ \& \ 0x0F$$

### Resource Placement Grid Algorithm
For any tile $(x, y)$ on the map:
$$\text{blockIndex} = \lfloor x / 8 \rfloor + \lfloor y / 8 \rfloor \times \lceil \text{MAP\_WIDTH} / 8 \rceil$$

1. **Lost City Rumors**: Unforested land tiles where $((x \pmod 8) + (y \pmod 8) \times 8) == (17 \times \text{blockIndex} + \text{lcr\_offset}) \pmod{64} \rightarrow$ Sprite 103 (`LostCityRumour`).
2. **Prime Resources**: Tiles where $(( (x + (\text{isForest} ? 4 : 0)) \pmod 8) + (y \pmod 8) \times 8) == (17 \times \text{blockIndex} + \text{prime\_offset}) \pmod{64}$.

### Terrain to Resource & Sprite Mapping

| Terrain | Unforested Resource | Forested Resource | Unforested Sprite | Forested Sprite |
|---------|---------------------|-------------------|-------------------|-----------------|
| **Tundra** | Game (+2 Fur, +2 Food) | Beaver (+3 Fur) | 98 (Deer) | 97 (Fur) |
| **Desert** | Oasis (+2 Food) | Oasis (+2 Food) | 90 (Oasis) | 90 (Oasis) |
| **Plains** | Wheat (+2 Food) | Beaver (+3 Fur) | 102 (Wheat) | 97 (Fur) |
| **Prairie** | Prime Cotton (+3 Cotton) | Game (+2 Fur, +2 Food) | 92 (Cotton) | 98 (Deer) |
| **Grassland** | Prime Tobacco (+3 Tobacco) | Prime Timber (+4 Lumber) | 93 (Tobacco) | 99 (Pine) |
| **Savannah** | Prime Sugar (+3 Sugar) | Game (+2 Fur, +2 Food) | 94 (Sugar) | 98 (Deer) |
| **Marsh** | Minerals (+2 Ore) | Minerals (+2 Ore) | 95 (Iron Ore) | 95 (Iron Ore) |
| **Swamp** | Minerals (+2 Ore) | Minerals (+2 Ore) | 95 (Iron Ore) | 95 (Iron Ore) |
| **Hills** | Ore Deposit (+3 Ore) | Ore Deposit (+3 Ore) | 95 (Iron Ore) | 95 (Iron Ore) |
| **Mountains**| Silver Deposit (+3 Silver) | Silver Deposit (+3 Silver) | 101 (Big Silver) | 101 (Big Silver) |
| **Ocean** | Fishery (+3 Food/Fish) | — | 96 (Fishery) | — |

---

## Cargo & Trade

> Source: `NAMES.TXT` — `@CARGO`

### Trade Goods

Cargo data format: `Name, StartPriceLow, StartPriceHigh, MinPrice, MaxPrice, ...`

| Index | Cargo | Start Range | Price Range | Notes |
|-------|-------|-------------|-------------|-------|
| 0 | Food | 1-3 | 1-6 | Cannot be sold in Europe |
| 1 | Sugar | 4-7 | 3-7 | Raw material → Rum |
| 2 | Tobacco | 3-5 | 2-5 | Raw material → Cigars |
| 3 | Cotton | 2-5 | 2-5 | Raw material → Cloth |
| 4 | Furs | 4-6 | 2-6 | Raw material → Coats |
| 5 | Lumber | 2 | 2 | Fixed price, building material |
| 6 | Ore | 3-6 | 2-6 | Raw material → Tools |
| 7 | Silver | 20 | 2-20 | High value, volatile |
| 8 | Horses | 2-3 | 2-11 | Breeds in colonies |
| 9 | Rum | 11-13 | 1-20 | Manufactured from Sugar |
| 10 | Cigars | 11-13 | 1-20 | Manufactured from Tobacco |
| 11 | Cloth | 11-13 | 1-20 | Manufactured from Cotton |
| 12 | Coats | 11-13 | 1-20 | Manufactured from Furs |
| 13 | Trade Goods | 2-3 | 2-12 | For Indian trade |
| 14 | Tools | 2 | 2-9 | Required for buildings/pioneers |
| 15 | Muskets | 3 | 2-20 | Required for soldiers |

### Production Goods (Non-Tradeable)

| Index | Good | Production Building |
|-------|------|---------------------|
| 16 | Hammers | Carpenter's Shop/Lumber Mill |
| 17 | Crosses | Church/Cathedral |
| 18 | Liberty Bells | Town Hall |
| 19 | Flags | (Internal use) |

---

## Professions & Skills

> Source: `NAMES.TXT` — `@JOB`

### Profession Levels

- **Level 1**: Can be learned from Indians or by working
- **Level 2**: Requires schoolhouse, can be learned by working
- **Level 3**: Requires college
- **Level 4**: Cannot be taught (innate status)

### Complete Profession List

| Index | Job | Expert Title | Level | Europe Cost |
|-------|-----|--------------|-------|-------------|
| 0 | Farmer | Expert Farmers | 1 | 1100 |
| 1 | Sugar Planter | Master Sugar Planters | 2 | — |
| 2 | Tobacco Planter | Master Tobacco Planters | 2 | — |
| 3 | Cotton Planter | Master Cotton Planters | 2 | — |
| 4 | Fur Trapper | Expert Fur Trappers | 1 | — |
| 5 | Lumberjack | Expert Lumberjacks | 1 | 700 |
| 6 | Ore Miner | Expert Ore Miners | 1 | 600 |
| 7 | Silver Miner | Expert Silver Miners | 1 | 900 |
| 8 | Fisherman | Expert Fishermen | 1 | 1000 |
| 9 | Distiller | Master Distillers | 2 | 1100 |
| 10 | Tobacconist | Master Tobacconists | 2 | 1200 |
| 11 | Weaver | Master Weavers | 2 | 1300 |
| 12 | Fur Trader | Master Fur Traders | 2 | 950 |
| 13 | Carpenter | Master Carpenters | 1 | 1000 |
| 14 | Blacksmith | Master Blacksmiths | 2 | 1050 |
| 15 | Gunsmith | Master Gunsmiths | 2 | 850 |
| 16 | Preacher | Firebrand Preachers | 3 | 1500 |
| 17 | Statesman | Elder Statesmen | 3 | 1900 |
| 18 | Teacher | Expert Teachers | 4 | — |
| 19 | Colonist | Free Colonists | 4 | — |
| 20 | Pioneer | Hardy Pioneers | 1 | 1200 |
| 21 | Soldier | Veteran Soldiers | 2 | 2000 |
| 22 | Scout | Seasoned Scouts | 1 | — |
| 23 | Dragoon | Veteran Dragoons | 2 | — |
| 24 | Missionary | Jesuit Missionaries | 3 | 1400 |
| 25 | Ind. Servant | Indentured Servants | 4 | — |
| 26 | Criminal | Petty Criminals | 4 | — |
| 27 | Convert | Indian Converts | 4 | — |

*Note: "—" indicates not available for purchase in Europe*

### European Immigration Classes

> Source: `NAMES.TXT` — `@CLASS`

| Index | Class | Transport Cost | Typical Skills |
|-------|-------|----------------|----------------|
| 0 | Petty Criminals | 300 | None (penalty to work) |
| 1 | Indentured Servants | 400 | None |
| 2 | Peasant Farmers | 600 | Farming bonus |
| 3 | Skilled Craftsmen | 800 | Random craft skill |
| 4 | Hardy Pioneers | 1450 | Pioneer expertise |
| 5 | Town Merchants | 1500 | Trading bonus |
| 6 | Trained Mercenaries | 1900 | Military training |
| 7 | Educated Elite | 2000 | Teaching/Statesman |

---

## Unit Types

> Source: `NAMES.TXT` — `@UNIT`

Unit data format: `Name, Icon, Movement, Attack, Combat, Cargo, Size, Cost, ...`

### Land Units

| Index | Unit | Move | Attack | Combat | Cost | Requirements |
|-------|------|------|--------|--------|------|--------------|
| 0 | Colonists | 1 | 0 | 1 | 1 | — |
| 1 | Soldiers | 1 | 2 | 2 | 2 | 50 Muskets |
| 2 | Pioneers | 1 | 0 | 1 | 2 | 100 Tools |
| 3 | Missionaries | 2 | 0 | 1 | 1 | — |
| 4 | Dragoons | 4 | 3 | 3 | 3 | 50 Muskets + 50 Horses |
| 5 | Scouts | 4 | 1 | 1 | 2 | 50 Horses |
| 6 | Regulars | 1 | 5 | 5 | 3 | Royal Expeditionary Force |
| 7 | Continental Cavalry | 4 | 5 | 5 | 3 | Post-independence |
| 8 | Cavalry | 4 | 6 | 6 | 4 | Royal Expeditionary Force |
| 9 | Continental Army | 1 | 4 | 4 | 3 | Post-independence |
| 10 | Treasure | 1 | 0 | 0 | 4 | From conquering natives |
| 11 | Artillery | 1 | 7 | 5 | 6 | 40 Tools |
| 12 | Wagon Train | 2 | 0 | 1 | 1 | — |

### Naval Units

| Index | Unit | Move | Attack | Combat | Cargo | Cost |
|-------|------|------|--------|--------|-------|------|
| 13 | Caravel | 4 | 0 | 2 | 2 | 4 |
| 14 | Merchantman | 5 | 0 | 6 | 4 | 6 |
| 15 | Galleon | 6 | 0 | 10 | 6 | 10 |
| 16 | Privateer | 8 | 8 | 8 | 2 | 8 |
| 17 | Frigate | 6 | 16 | 16 | 4 | 16 |
| 18 | Man-O-War | 5 | 24 | 24 | 6 | 32 |

### Indian Units

| Index | Unit | Move | Attack | Combat | Notes |
|-------|------|------|--------|--------|-------|
| 19 | Braves | 1 | 1 | 1 | Basic warrior |
| 20 | Armed Braves | 1 | 2 | 2 | With muskets |
| 21 | Mounted Braves | 4 | 2 | 2 | With horses |
| 22 | Mounted Warriors | 4 | 3 | 3 | Muskets + horses |

---

## Buildings

> Source: `NAMES.TXT` — `@BUILDING`

Building data format: `Name, HammerCost, ToolsRequired×10, Size, MinPopulation, Upkeep`

### Fortifications (Size 3)

| Index | Building | Hammers | Tools | Min Pop | Upkeep | Effect |
|-------|----------|---------|-------|---------|--------|--------|
| 0 | Stockade | 64 | 0 | 3 | 0 | +50% defense |
| 1 | Fort | 120 | 100 | 3 | 10 | +100% defense |
| 2 | Fortress | 320 | 200 | 8 | 15 | +150% defense |

### Military Production (Size 1)

| Index | Building | Hammers | Tools | Min Pop | Upkeep | Production |
|-------|----------|---------|-------|---------|--------|------------|
| 3 | Armory | 52 | 0 | 1 | 5 | Muskets (1:1) |
| 4 | Magazine | 120 | 50 | 8 | 10 | Muskets (2:1) |
| 5 | Arsenal | 240 | 100 | 8 | 15 | Muskets (3:1) |

### Shipyard (Size 4)

| Index | Building | Hammers | Tools | Min Pop | Upkeep | Capability |
|-------|----------|---------|-------|---------|--------|------------|
| 6 | Docks | 52 | 0 | 1 | 5 | Fish bonus, repair |
| 7 | Drydock | 80 | 50 | 4 | 10 | Build Caravel |
| 8 | Shipyard | 240 | 100 | 8 | 15 | Build all ships |

### Government (Size 2)

| Index | Building | Hammers | Tools | Min Pop | Upkeep | Liberty Bells |
|-------|----------|---------|-------|---------|--------|---------------|
| 9 | Town Hall (L1) | 64 | 0 | 1 | 0 | 1 per statesman |
| 10 | Town Hall (L2) | 64 | 50 | 4 | 10 | 2 per statesman |
| 11 | Town Hall (L3) | 120 | 100 | 8 | 15 | 3 per statesman |

### Education (Size 1)

| Index | Building | Hammers | Tools | Min Pop | Upkeep | Teaching Level |
|-------|----------|---------|-------|---------|--------|----------------|
| 12 | Schoolhouse | 64 | 0 | 4 | 5 | Level 1 skills |
| 13 | College | 160 | 50 | 8 | 10 | Level 1-2 skills |
| 14 | University | 200 | 100 | 10 | 15 | All skills |

### Storage (Size 1/0)

| Index | Building | Hammers | Tools | Min Pop | Upkeep | Capacity |
|-------|----------|---------|-------|---------|--------|----------|
| 15 | Warehouse | 80 | 0 | 1 | 5 | 200 units |
| 16 | Warehouse Expansion | 80 | 20 | 1 | 5 | +100 units |
| 17 | Stable | 64 | 0 | 1 | 5 | Horse breeding |
| 18 | Custom House | 160 | 50 | 1 | 15 | Auto-sell to Europe |

### Press (Size 0)

| Index | Building | Hammers | Tools | Min Pop | Upkeep | Bell Bonus |
|-------|----------|---------|-------|---------|--------|------------|
| 19 | Printing Press | 52 | 20 | 1 | 5 | +50% bells |
| 20 | Newspaper | 120 | 50 | 4 | 10 | +100% bells |

### Textile Production (Size 0)

| Index | Building | Hammers | Tools | Min Pop | Upkeep | Production |
|-------|----------|---------|-------|---------|--------|------------|
| 21 | Weaver's House | 64 | 0 | 1 | 0 | Cloth (1:1) |
| 22 | Weaver's Shop | 64 | 20 | 1 | 5 | Cloth (2:1) |
| 23 | Textile Mill | 160 | 100 | 8 | 15 | Cloth (3:1) |

### Tobacco Production (Size 0)

| Index | Building | Hammers | Tools | Min Pop | Upkeep | Production |
|-------|----------|---------|-------|---------|--------|------------|
| 24 | Tobacconist's House | 64 | 0 | 1 | 0 | Cigars (1:1) |
| 25 | Tobacconist's Shop | 64 | 20 | 1 | 5 | Cigars (2:1) |
| 26 | Cigar Factory | 160 | 100 | 8 | 15 | Cigars (3:1) |

### Rum Production (Size 0)

| Index | Building | Hammers | Tools | Min Pop | Upkeep | Production |
|-------|----------|---------|-------|---------|--------|------------|
| 27 | Rum Distiller's House | 64 | 0 | 1 | 0 | Rum (1:1) |
| 28 | Rum Distillery | 64 | 20 | 1 | 5 | Rum (2:1) |
| 29 | Rum Factory | 160 | 100 | 8 | 15 | Rum (3:1) |

### Capitol (Size 2)

| Index | Building | Hammers | Tools | Min Pop | Upkeep | Effect |
|-------|----------|---------|-------|---------|--------|--------|
| 30 | Capitol | 400 | 100 | 16 | 20 | +50% rebel sentiment |
| 31 | Capitol Expansion | 400 | 100 | 16 | 10 | Additional bonuses |

### Fur Production (Size 0)

| Index | Building | Hammers | Tools | Min Pop | Upkeep | Production |
|-------|----------|---------|-------|---------|--------|------------|
| 32 | Fur Trader's House | 56 | 0 | 1 | 0 | Coats (1:1) |
| 33 | Fur Trading Post | 56 | 20 | 1 | 5 | Coats (2:1) |
| 34 | Fur Factory | 160 | 100 | 6 | 15 | Coats (3:1) |

### Lumber Production (Size 1)

| Index | Building | Hammers | Tools | Min Pop | Upkeep | Production |
|-------|----------|---------|-------|---------|--------|------------|
| 35 | Carpenter's Shop | 39 | 0 | 1 | 0 | Hammers (1:1) |
| 36 | Lumber Mill | 52 | 0 | 3 | 10 | Hammers (2:1) |

### Religious (Size 2)

| Index | Building | Hammers | Tools | Min Pop | Upkeep | Crosses |
|-------|----------|---------|-------|---------|--------|---------|
| 37 | Church | 64 | 0 | 3 | 5 | 1 per preacher |
| 38 | Cathedral | 176 | 100 | 16 | 15 | 3 per preacher |

### Tool Production (Size 0)

| Index | Building | Hammers | Tools | Min Pop | Upkeep | Production |
|-------|----------|---------|-------|---------|--------|------------|
| 39 | Blacksmith's House | 64 | 0 | 1 | 0 | Tools (1:1) |
| 40 | Blacksmith's Shop | 64 | 20 | 1 | 5 | Tools (2:1) |
| 41 | Iron Works | 240 | 100 | 8 | 15 | Tools (3:1) |

---

## Indian Tribes

> Source: `NAMES.TXT` — `@TRIBES`, `@LEVELS`, `@ATTITUDE`

### Tribe Information

| Index | Tribe | Adjective | Treasure Type | Tech Level | Color |
|-------|-------|-----------|---------------|------------|-------|
| 0 | Incas | Inca | Jewelled Relics | Civilized (3) | 97 |
| 1 | Aztecs | Aztec | Gold Bars | Advanced (2) | 149 |
| 2 | Arawaks | Arawak | Bone Jewelry | Agrarian (1) | 54 |
| 3 | Iroquois | Iroquois | Wood Carvings | Agrarian (1) | 87 |
| 4 | Cherokee | Cherokee | Turquoise | Agrarian (1) | 67 |
| 5 | Apache | Apache | Beads | Semi-Nomadic (0) | 111 |
| 6 | Sioux | Sioux | Beads | Semi-Nomadic (0) | 118 |
| 7 | Tupi | Tupi | Gems | Semi-Nomadic (0) | 71 |

### Technology Levels

| Level | Name | Settlement Type | Skills Taught |
|-------|------|-----------------|---------------|
| 0 | Semi-Nomadic | Camp / Camps | Scouting, basic skills |
| 1 | Agrarian | Village / Villages | Farming, trapping |
| 2 | Advanced | City / Cities | Advanced crafts |
| 3 | Civilized | City / Cities | All skills, treasure |

### Attitude States

| Index | Attitude | Behavior |
|-------|----------|----------|
| 0 | Content | Friendly, willing to trade |
| 1 | Uneasy | Cautious, may refuse trade |
| 2 | Restless | Hostile posturing |
| 3 | Angry | May attack on sight |
| 4 | War | Active warfare |

### Tribe Dispersal

> Source: `TRIBE.TXT`

The `TRIBE.TXT` file contains historical starting coordinates for each tribe on the America map. Each tribe has multiple village locations defined as (x, y) coordinates.

---

## Founding Fathers

> Source: `NAMES.TXT` — `@FOUNDING`, `@FATHERS`  
> Descriptions: `PEDIA.TXT` — `@FATHER0` through `@FATHER24`

### Father Categories

| Index | Category | Focus |
|-------|----------|-------|
| 0 | Trade | Economic bonuses, trade privileges |
| 1 | Exploration | Movement, scouting, rumors |
| 2 | Military | Combat bonuses, military units |
| 3 | Political | Liberty bells, diplomacy |
| 4 | Religious | Immigration, native relations |
| 5 | Independence | Revolution bonuses |

### Trade Fathers

| Index | Name | Era Weights | Effect |
|-------|------|-------------|--------|
| 0 | Adam Smith | 2/8/6 | Allows factory-level buildings ($1.5$ manufactured goods per $1$ raw material) |
| 1 | Jakob Fugger | 0/5/8 | Forgives all current trade boycotts without back taxes |
| 2 | Peter Minuit | 9/1/0 | Natives no longer demand payment for their land |
| 3 | Peter Stuyvesant | 2/4/8 | Allows Custom House construction and European trade during Revolution |
| 4 | Jan de Witt | 2/6/10 | Allows trade with foreign colonies; expands Foreign Affairs report details |

### Exploration Fathers

| Index | Name | Era Weights | Effect |
|-------|------|-------------|--------|
| 5 | Ferdinand Magellan | 2/10/10 | +1 movement allowance for all naval vessels; shortens Atlantic crossing from west edge to Europe |
| 6 | Francisco Coronado | 3/5/7 | Reveals all existing colonies and surrounding areas on the map |
| 7 | Hernando de Soto | 5/10/5 | Lost City Rumors always yield positive results; extended sighting radius for all units |
| 8 | Henry Hudson | 10/1/0 | Increases output of all Fur trappers by 100% |
| 9 | Sieur De La Salle | 7/5/3 | Gives all existing and future colonies a stockade at population 3 |

### Military Fathers

| Index | Name | Era Weights | Effect |
|-------|------|-------------|--------|
| 10 | Hernan Cortes | 6/5/1 | Conquered native settlements always yield abundant treasure; King's galleons transport treasure free of charge |
| 11 | George Washington | 0/4/10 | Every winning non-veteran soldier or dragoon is automatically upgraded to veteran |
| 12 | Paul Revere | 10/2/1 | When an undefended colony is attacked, a colonist takes stockpiled muskets to defend |
| 13 | Francis Drake | 4/8/6 | Increases combat strength of all Privateers by 50% |
| 14 | John Paul Jones | 0/6/7 | Adds a free Frigate to your colonial navy |

### Political Fathers

| Index | Name | Era Weights | Effect |
|-------|------|-------------|--------|
| 15 | Thomas Jefferson | 4/5/6 | Increases Liberty Bell production of statesmen by 50% |
| 16 | Pocahontas | 7/5/3 | Reduces all native tension levels to content; halves Indian alarm generation rate |
| 17 | Thomas Paine | 1/2/8 | Increases Liberty Bell production in all colonies by current tax rate % |
| 18 | Simon Bolivar | 0/4/6 | Increases Sons of Liberty membership in all colonies by 20% |
| 19 | Benjamin Franklin | 5/5/5 | King's European wars no longer affect New World relations; Europeans always offer peace in negotiations |

### Religious Fathers

| Index | Name | Era Weights | Effect |
|-------|------|-------------|--------|
| 20 | William Brewster | 7/4/1 | No more criminals or servants appear on docks; choose which immigrant moves to docks |
| 21 | William Penn | 8/5/2 | Increases cross production in all colonies by 50% |
| 22 | Jean de Brebeuf | 6/6/1 | All missionaries function as Jesuit experts |
| 23 | Juan de Sepulveda | 3/8/3 | Increases chance that subjugated Indians convert and join a colony |
| 24 | Bartolomé de las Casas | 0/5/10 | Assimilates all currently existing Indian converts into free colonists |

*Era Weights: Probability weights for 1500s/1600s/1700s*

---

## Difficulty Levels

> Source: `NAMES.TXT` — `@DIFFICULTY`

| Index | Level | Starting Gold | King's Attitude | Native Hostility |
|-------|-------|---------------|-----------------|------------------|
| 0 | Discoverer | Most | Very Lenient | Peaceful |
| 1 | Explorer | High | Lenient | Low |
| 2 | Conquistador | Medium | Moderate | Medium |
| 3 | Governor | Low | Demanding | High |
| 4 | Viceroy | Least | Very Demanding | Very High |

---

## Game Events

> Source: `WOODCUT.TXT`

Woodcut illustrations are displayed for major game events:

| Index | Event Title | Trigger |
|-------|-------------|---------|
| 0 | A New World | — (placeholder) |
| 1 | Discovery of the New World | First landfall |
| 2 | Building a Colony | First colony established |
| 3 | Meeting the Natives | First native contact |
| 4 | The Aztec Empire | Discovering Aztec cities |
| 5 | The Inca Nation | Discovering Inca cities |
| 6 | Discovery of the Pacific Ocean | Reaching west coast |
| 7 | Entering Indian Village | Entering village for first time |
| 8 | The Fountain of Youth | Finding legendary fountain |
| 9 | Cargo from the New World | First treasure fleet |
| 10 | Meeting Fellow Europeans | First contact with other nations |
| 11 | Colony Burning | Colony under attack |
| 12 | Colony Destroyed | Colony razed |
| 13 | Indian Raid | Native attack on colony |

---

## Unit Orders

> Source: `NAMES.TXT` — `@ORDERS`

| Index | Order | Hotkey | Effect |
|-------|-------|--------|--------|
| 0 | No Orders | — | Unit waits for commands |
| 1 | Sentry | S | Unit ignores until enemy approaches |
| 2 | Trade Route | T | Automated cargo transport |
| 3 | Go To | G | Move to clicked destination |
| 4 | Live In Village | L | Learn skill from natives |
| 5 | Fortify | F | Begin fortifying (+50% defense) |
| 6 | Fortified | F | Fully fortified |
| 7 | Build Colony | B | Establish new colony |
| 8 | Clear/Plow | P | Pioneer clears forest or plows land |
| 9 | Build Road | R | Pioneer constructs road |

---

## Colony Names

> Source: `COLONY.TXT`

Each nation has historically-themed default colony names. Names include optional founding dates for historical authenticity.

**Example English colonies**: Jamestown (1607), Plymouth (1620), Roanoke (1585), Boston (1630)...

**Example French colonies**: Quebec, Montreal, New Orleans, Fort Detroit...

**Example Spanish colonies**: Isabella, Santo Domingo, Havana, Lima, Buenos Aires...

**Example Dutch colonies**: New Amsterdam, Fort Orange, Willemstad, Curaçao...

---

## See Also

- [PHYS0-sprites.md](PHYS0-sprites.md) — Terrain tile sprite documentation
- [terrain-rendering-spec.md](terrain-rendering-spec.md) — Terrain rendering specification

---

*Documentation generated from original Colonization (1994) game files.*  
*Copyright © 1994 MicroProse Software*
