# Terrain Rendering Specification

This document describes the complete terrain rendering logic for Viceroy, reverse-engineered from Sid Meier's Colonization (1994).

## Table of Contents

1. [Tile Data Format](#tile-data-format)
2. [Base Terrain Tiles](#base-terrain-tiles)
3. [Terrain Features](#terrain-features)
4. [Rendering Order](#rendering-order)
5. [Connection System](#connection-system)
6. [Special Cases](#special-cases)
7. [Shoreline Rendering](#shoreline-rendering)
8. [River Mouths](#river-mouths)
9. [Resources](#resources)

---

## Tile Data Format

Each map tile is stored as a single byte with the following bit layout:

```
Bit 7  Bit 6  Bit 5  Bit 4  Bit 3  Bit 2  Bit 1  Bit 0
  │      │      │      │      │      └──────┴──────┴────── Terrain Type (0-7)
  │      │      │      └──────┴────────────────────────── Forest (0x08=Light, 0x10=Heavy)
  │      │      └──────────────────────────────────────── Hills (0x20; combined with 0x80 for Mountain 0xA0)
  │      └─────────────────────────────────────────────── River (0x40)
  └────────────────────────────────────────────────────── Prominent (0x80; Mountain 0xA0 = 0x20|0x80, Major River 0xC0 = 0x40|0x80)
```

### Terrain Type Values (bits 0-2)

| Value | Land Type   | Water Type |
|-------|-------------|------------|
| 0     | Tundra      | Arctic     |
| 1     | Desert      | Sea        |
| 2     | Plains      | Sea Lane   |
| 3     | Prairie     | -          |
| 4     | Grassland   | -          |
| 5     | Savannah    | -          |
| 6     | Marsh       | -          |
| 7     | Swamp       | -          |

### Feature Flags (bits 3-7)

| Flag   | Value | Description                           |
|--------|-------|---------------------------------------|
| 0x08   | Light Forest | Sparse tree coverage           |
| 0x10   | Heavy Forest | Dense tree coverage            |
| 0x18   | Sea          | **Water tile indicator**       |
| 0x20   | Hills        | Hills terrain (`(tile & 0x20) != 0 && (tile & 0x80) == 0`) |
| 0x40   | River        | River present                  |
| 0x80   | Prominent    | Prominent bit (used in `0xA0` Mountain and `0xC0` Major River) |
| 0xA0   | Mountain     | Mountain terrain (`0x20 \| 0x80`) |
| 0xC0   | Major River  | Major river (`0x40 \| 0x80`)  |

### Detecting Water vs Land

```cpp
bool isWater = (tile & 0x18) == 0x18;
```

Water tiles have **both** bits 3 and 4 set (0x18).

---

## Base Terrain Tiles

Base terrain is rendered from `TERRAIN.SS` sprite sheet with the following tile indices:

| Index | Terrain Type                    |
|-------|---------------------------------|
| 0     | Tundra                          |
| 1     | Desert                          |
| 2     | Plains                          |
| 3     | Prairie                         |
| 4     | Grassland                       |
| 5     | Savannah                        |
| 6     | Marsh                           |
| 7     | Swamp                           |
| 8     | **Desert with Cacti** (special) |
| 9     | **Arctic** (special)            |
| 10    | Ocean                           |
| 11    | Ocean Lane                      |

### Special Tile Selection Rules

1. **Arctic (Tile 9)**: First row (y=0) and last row (y=mapHeight-1) are always arctic, regardless of terrain byte.

2. **Cacti (Tile 8)**: Desert (type 1) with forest flag renders as cacti instead of desert + forest overlay.

```cpp
int getTileIndex(uint8_t terrain, int y, int mapHeight) {
    // Arctic for first/last rows or explicit Arctic tile (0x18)
    if (y == 0 || y == mapHeight - 1 || (terrain & 0x1F) == 0x18) return 9;
    
    bool isWater = (terrain & 0x18) == 0x18;
    int baseType = terrain & 0x07;
    
    if (isWater) {
        return (baseType == 2) ? 11 : 10;  // 11 = Sea Lane, 10 = Ocean Water
    }
    
    // Desert with forest = cacti
    bool hasForest = (terrain & 0x08) || (terrain & 0x10);
    if (baseType == 1 && hasForest) {
        return 8;  // Cacti tile
    }
    
    return baseType;  // Normal land tile
}
```

---

## Terrain Features

Terrain features are rendered from `PHYS0.SS` sprite sheet (154 sprites).

### Feature Categories

| Category     | Sprite Range | Description                |
|--------------|--------------|----------------------------|
| Major River  | 0-15         | Wide rivers (16 patterns)  |
| Small River  | 16-31        | Narrow rivers (16 patterns)|
| Mountain     | 32-47        | Mountains (16 patterns)    |
| Hill         | 48-63        | Hills (16 patterns)        |
| Forest       | 64-79        | Forests (16 patterns)      |
| Road         | 80-88        | Roads (9 patterns)         |
| Resource     | 89-102       | Resource markers           |
| Special      | 103-111      | LCR, blend masks, etc.     |
| Shoreline    | 112-139      | Shoreline tiles (8x8)      |
| River Mouth  | 140-147      | River mouth sprites        |
| Misc         | 148-153      | Ocean, plowed, coves       |

---

## Rendering Order

Terrain must be rendered in the correct layer order (bottom to top):

### Layer Order

1. **Base terrain** (TERRAIN.SS)
2. **Terrain blending** (optional, between different terrain types)
3. **Shorelines** (on water tiles adjacent to land)
4. **Forests** (skip for desert+cacti)
5. **Mountains** (skip for major rivers)
6. **Hills** (skip if tile has mountains)
7. **Rivers** (small or major)
8. **River mouths** (on water tiles where rivers connect)
9. **Resources** (from save game Layer 2)

```cpp
// Feature rendering order
if (hasForest && !isDesertWithCacti) renderForest();
if (hasMountain && !isMajorRiver)    renderMountain();
else if (hasHills)                    renderHills();
if (hasMajorRiver)                    renderMajorRiver();
else if (hasRiver)                    renderSmallRiver();
```

---

## Connection System

Features like mountains, hills, forests, and rivers use a 4-bit connection system to select the appropriate sprite based on adjacent tiles with the same feature.

### Connection Bits

| Bit | Value | Direction |
|-----|-------|-----------|
| 0   | 0x01  | East      |
| 1   | 0x02  | West      |
| 2   | 0x04  | South     |
| 3   | 0x08  | North     |

### Sprite Index Calculation

```cpp
int spriteIndex = baseIndex + connectionBits;

// Examples:
// Isolated mountain: 32 + 0 = 32
// Mountain with neighbor to east: 32 + 1 = 33
// Mountain with neighbors N+S: 32 + 12 = 44
// Forest connecting all 4 directions: 64 + 15 = 79
```

### Connection Pattern Examples

| Pattern        | Bits   | Value |
|----------------|--------|-------|
| Isolated       | ----   | 0     |
| East only      | ---E   | 1     |
| West only      | --W-   | 2     |
| East-West      | --WE   | 3     |
| South only     | -S--   | 4     |
| North-South    | N-S-   | 12    |
| All connected  | NSWE   | 15    |

---

## Special Cases

### Major Rivers (0xC0) & Mountains (0xA0)

Major rivers set `0xC0` (`0x40 | 0x80`), whereas mountains require both Hills (`0x20`) and Prominent (`0x80`) bits (`0xA0 = 0x20 | 0x80`):

**Rules:**
- Render `0xC0` as major river, NOT as mountain
- Mountain checks require `(tile & 0xA0) == 0xA0`
- Hills checks require `(tile & 0x20) != 0 && (tile & 0x80) == 0`
- River connection checks include `0x40` and `0xC0` tiles

```cpp
bool isMajorRiver = (tile & 0xC0) == 0xC0;
bool hasMountain  = (tile & 0xA0) == 0xA0;
bool hasHills     = (tile & 0x20) != 0 && (tile & 0x80) == 0;
```

### Hills with Mountains

Tiles with Mountain (`0xA0`) have bit `0x20` set alongside `0x80`:

**Rules:**
- Render only the mountain (higher priority)
- Hills connection checks must exclude mountain (`0x80`) tiles

```cpp
// When checking hills connections:
bool hasMountain = (tile & 0xA0) == 0xA0;
if (hasMountain) return false;  // Not a standalone hills connection
```

### Desert with Forest (Cacti)

Desert (terrain type 1) with forest flag is a special case.

**Rules:**
- Render tile 8 (cacti) instead of desert + forest overlay
- Forest connection checks must exclude cacti tiles

```cpp
bool isDesertCacti = (tile & 0x07) == 1 && hasForest;
// Skip forest overlay for cacti tiles
// Exclude cacti from forest connection checks
```

### Arctic Tiles

First and last map rows are arctic.

**Rules:**
- Always render as arctic (tile 9)
- Treat as **land** for shoreline purposes (not water)
- Features still render on arctic tiles

```cpp
bool isArctic = (y == 0 || y == mapHeight - 1);
bool isLand = isArctic || (tile & 0x18) != 0x18;
```

---

## Shoreline Rendering

Shorelines are rendered on **water tiles** that have adjacent land tiles. Uses 8x8 sprites from PHYS0.SS.

### Rendering Location

Each 16x16 water tile is divided into four 8x8 quadrants:

```
+-------+-------+
|  NW   |  NE   |
| (0,0) |(8,0)  |
+-------+-------+
|  SW   |  SE   |
| (0,8) |(8,8)  |
+-------+-------+
```

### Sprite Selection per Quadrant

For each quadrant, check cardinal and diagonal neighbors:

#### NW Quadrant
| Condition                     | Sprite | Description                         |
|-------------------------------|--------|-------------------------------------|
| landN && landW (landNW)       | 136    | Diagonal land corner (Corner2SE)    |
| landN && landW (!landNW)      | 128    | Inner sea inlet corner (InnerSE)    |
| landN (landNW)                | 121    | E-W shore (EW_SeaSouth)             |
| landN (isolated)              | 113    | Extend from north                   |
| landW (landNW)                | 120    | N-S shore (NS_SeaEast)              |
| landW (isolated)              | 112    | Extend from west                    |
| landNW only                   | 116    | Diagonal corner (CornerSE)          |

#### NE Quadrant
| Condition                     | Sprite | Description                         |
|-------------------------------|--------|-------------------------------------|
| landN && landE (landNE)       | 137    | Diagonal land corner (Corner2SW)    |
| landN && landE (!landNE)      | 129    | Inner sea inlet corner (InnerSW)    |
| landN (landNE)                | 132    | E-W shore (EW_SeaSouth3)            |
| landN (isolated)              | 124    | E-W shore end (EW_SeaSouth2)        |
| landE (landNE)                | 133    | N-S shore (NS_SeaWestBend)          |
| landE (isolated)              | 125    | N-S shore (NS_SeaWest2)             |
| landNE only                   | 117    | Diagonal corner (CornerSW)          |

#### SW Quadrant
| Condition                     | Sprite | Description                         |
|-------------------------------|--------|-------------------------------------|
| landS && landW (landSW)       | 139    | Diagonal land corner (Corner2NE)    |
| landS && landW (!landSW)      | 131    | Inner sea inlet corner (InnerNE)    |
| landS (landSW)                | 123    | E-W shore (EW_SeaNorth)             |
| landS (isolated)              | 115    | Extend from south                   |
| landW (landSW)                | 127    | N-S shore (NS_SeaEast2)             |
| landW (isolated)              | 112    | Extend from west                    |
| landSW only                   | 119    | Diagonal corner (CornerNE)          |

#### SE Quadrant
| Condition                     | Sprite | Description                         |
|-------------------------------|--------|-------------------------------------|
| landS && landE (landSE)       | 138    | Diagonal land corner (Corner2NW)    |
| landS && landE (!landSE)      | 130    | Inner sea inlet corner (InnerNW)    |
| landS (landSE)                | 134    | E-W shore (EW_SeaNorth3)            |
| landS (isolated)              | 126    | E-W shore end (EW_SeaNorth2)        |
| landE (landSE)                | 125    | N-S shore (NS_SeaWest2)             |
| landE (isolated)              | 114    | Extend from east                    |
| landSE only                   | 118    | Diagonal corner (CornerNW)          |

### Shoreline Masking & Pixel Sampling
Shoreline sprites use palette index 255 (`RGB(206, 206, 206)`, `PaletteIndex::TransparentMask`) as a mask:
- **Mask pixels (Index 255)** -> Sample from adjacent land terrain texture using the matching sub-tile origin:
  - **NW Quadrant** `(cornerX=0, cornerY=0)`:
    - From North (`landN` or InnerSE): `sampleOffsetX = 0, sampleOffsetY = 8` (bottom-left of North land tile)
    - From West (`landW` or Corner2SE): `sampleOffsetX = 0, sampleOffsetY = 0` (`landNW` diagonal uses `sampleOffsetX = 8, sampleOffsetY = 8`)

| Pattern                    | Sprite | Description          |
|----------------------------|--------|----------------------|
| landN && landNW && landW   | 150    | Water pocket in SE   |
| landN && landNE && landE   | 151    | Water pocket in SW   |
| landS && landSW && landW   | 152    | Water pocket in NE   |
| landS && landSE && landE   | 153    | Water pocket in NW   |

Cove tiles are checked **before** 8x8 shorelines. They also use gray masking for land texture sampling.

---

## River Mouths

River mouths render on **water tiles** that have river flags (0x40 or 0xC0).

### Detection

```cpp
bool isWater = (tile & 0x18) == 0x18;
bool hasRiver = (tile & 0x40) != 0;
bool hasMajorRiver = (tile & 0xC0) == 0xC0;
bool isRiverMouth = isWater && (hasRiver || hasMajorRiver);
```

### Direction Detection

Find which adjacent **land** tile has a river connecting to this water tile:

```cpp
bool riverFromN = isLand(x, y-1) && hasRiver(x, y-1);
bool riverFromS = isLand(x, y+1) && hasRiver(x, y+1);
bool riverFromE = isLand(x+1, y) && hasRiver(x+1, y);
bool riverFromW = isLand(x-1, y) && hasRiver(x-1, y);
```

### Sprite Selection

| Direction | Major River | Small River |
|-----------|-------------|-------------|
| North     | 140         | 144         |
| East      | 141         | 145         |
| South     | 142         | 146         |
| West      | 143         | 147         |

### Rendering Order

River mouth sprites render **on top of** shorelines and cove tiles:

```cpp
renderShorelines();  // or renderCoveTile()
if (isRiverMouth) {
    renderRiverMouthSprite();  // Overlay on top
}
```

---

## Resources & Map Entities
### Resource Sprite Indices (`PHYS0.SS`)

|-------|--------------|
| 89    | Small Silver |
| 90    | Oasis        |
| 91    | Corn         |
| 92    | Cotton       |
| 93    | Tobacco      |
| 94    | Sugar Cane   |
| 95    | Iron Ore     |
| 96    | Fishery      |
| 97    | Fur          |
| 98    | Deer         |
| 99    | Pine         |
| 101   | Big Silver   |
| 102   | Wheat        |
| 103   | Lost City Rumour |

### Dynamic Resource Calculation
Resources and Lost City Rumors are placed dynamically from `TailData::mapFeatureSeed` (`offsetByte`, using `prime = (offsetByte != 0) ? (offsetByte & 0x0F) : 8` and `lcr = (offsetByte != 0) ? ((offsetByte >> 4) & 0x0F) : 7`):
- **Lost City Rumours (`TileRenderer.cpp`, `ExplorationSystem.cpp`)**: Unforested wilderness land (`(l2 >> 4) == 0x0F`, `l1 & 0x04 == 0`) where `rVal = (x + 64 * lcr + 68 * prime + (y / 4) * 12) % 128` matches `rumorPatterns[y % 4]` (`{2,19,96,113}`, `{36,53,70,87}`, `{10,27,104,121}`, `{44,61,78,95}`) -> Sprite 103 (`LostCityRumour`).
- **Prime Resources (`TileRenderer.cpp`)**: Uses `primePatterns[y % 4]` (`{0,10,17,27,34,40,51,57}`, `{4,14,21,31,38,44,55,61}`, `{2,8,19,25,32,42,49,59}`, `{6,12,23,29,36,46,53,63}`):
  - **Forested**: `(x + 4 * prime + (y / 4) * 12 + 60) % 64` (requires `l1 & 0x04 == 0`)
  - **Unforested**: `(x + 4 * prime + (y / 4) * 12) % 64` (Mountains `0xA0` downgrade from Big Silver to Small Silver when `l1 & 0x04 != 0`; coastal Fisheries require land within Chebyshev radius `2` and `l1 & 0x04 == 0`).

### Native Villages & European Colonies (`ICONS.SS`)
- **European Colonies**:
  - Base Colony Defense Sprite (`EntityRenderer::getColonySpriteIndex`, 21x16):
    - Level 0 (None): Sprite 3
    - Level 1 (Stockade): Sprite 0
    - Level 2 / 3 (Fort): Sprite 1
    - Level >= 4 / 7 (Fortress): Sprite 2
  - Nation Flag Overlay (6x5 at offset +5, +0 on flagpole):
    - English (0): Sprite 118
    - French (1): Sprite 119
    - Spanish (2): Sprite 120
    - Dutch (3): Sprite 121
  - Colony population badge and centered name label beneath tile.
- **Indian Villages (`EntityRenderer::getIndianVillageSpriteIndex`, 21x16)**:
  - Inca (0): Sprite 13 (Stone City)
  - Aztec (1): Sprite 12 (Step Pyramid)
  - Arawak (2) / Iroquois (3) / Cherokee (4): Sprite 11 (Longhouse / Village)
  - Apache (5) / Sioux (6) / Tupi (7): Sprite 10 (Camp / Teepee)
  - Capital Star Overlay: `ICONS.SS` Sprite 17 (16x16, `isCapital`)
  - Missionary Cross: Programmatic inline 5x6 black-boxed pixel cross right of exclamation marks (`mission >= 0`)

### Mask Color (Index 255)

Palette index 255 (`RGB(206, 206, 206)`, `PaletteIndex::TransparentMask`) is used as a mask in shoreline/cove sprites:
- Sample from land terrain texture at corresponding position
- Enables smooth blending between water and various land types

### Rendering with SDL

```cpp
// For sprites with transparency
SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);

// For masked compositing (gray → sample from land)
// Render to temporary surface, then composite
```

---

## Summary

The terrain rendering pipeline:

1. Determine tile type and features from terrain byte
2. Handle special cases (arctic, cacti, major rivers)
3. Render base terrain tile
4. For water tiles: render shorelines with land texture masking
5. Render terrain features in order: forest → mountains/hills → rivers
6. For river mouth tiles: overlay river mouth sprite
7. Render resource markers (if from save game)

All feature sprites use 4-bit connection encoding for seamless tiling between adjacent tiles with the same feature type.
