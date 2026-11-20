# Terrain Rendering Specification

This document describes the complete terrain rendering logic for the CColonize map viewer, reverse-engineered from Sid Meier's Colonization (1994).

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
  │      │      └──────────────────────────────────────── Hills (0x20)
  │      └─────────────────────────────────────────────── River (0x40)
  └────────────────────────────────────────────────────── Mountain (0x80)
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
| 0x20   | Hills        | Hills terrain                  |
| 0x40   | River        | River present                  |
| 0x80   | Mountain     | Mountain terrain               |
| 0xC0   | Major River  | River + Mountain bits combined |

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
    // Arctic for first/last rows
    if (y == 0 || y == mapHeight - 1) return 9;
    
    bool isWater = (terrain & 0x18) == 0x18;
    int baseType = terrain & 0x07;
    
    if (isWater) {
        return 10 + baseType;  // Ocean tiles start at index 10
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

### Major Rivers (0xC0)

Major rivers set both the River bit (0x40) and Mountain bit (0x80), creating value 0xC0.

**Rules:**
- Render as major river, NOT as mountain
- Mountain connection checks must exclude 0xC0 tiles
- River connection checks include 0xC0 tiles

```cpp
bool isMajorRiver = (tile & 0xC0) == 0xC0;
bool hasMountain = (tile & 0x80) && !isMajorRiver;
```

### Hills with Mountains

Tiles can have both Hills (0x20) and Mountain (0x80) bits set.

**Rules:**
- Render only the mountain (higher priority)
- Hills connection checks must exclude tiles with mountains

```cpp
// When checking hills connections:
bool hasMountain = (tile & 0x80) != 0;
bool isMajorRiver = (tile & 0xC0) == 0xC0;
if (hasMountain && !isMajorRiver) return false;  // Not a hills connection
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
Shoreline sprites use palette index 255 (gray: RGB 129,129,129) as a mask:
- **Gray pixels (Index 255)** → Sample from adjacent land terrain texture using the matching sub-tile origin:
  - **NW Quadrant** `(cornerX=0, cornerY=0)`:
    - From North (`landN`): `sampleOffsetX = 0, sampleOffsetY = 8` (bottom-left of North land tile)
    - From West (`landW`): `sampleOffsetX = 8, sampleOffsetY = 0` (top-right of West land tile)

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
Resources and Lost City Rumors are placed dynamically based on $8 \times 8$ grid blocks using seeds in `TailData::mapFeatureSeed` (`0x264`, fallback `0x6C` if zero):
- `prime_offset = mapFeatureSeed & 0x0F`
- `lcr_offset = (mapFeatureSeed >> 4) & 0x0F`
- **Lost City Rumours**: Unforested land tiles where $((x \pmod 8) + (y \pmod 8) \times 8) == (17 \times \text{blockIndex} + \text{lcr\_offset}) \pmod{64} \rightarrow$ Sprite 103 (`LostCityRumour`).
- **Prime Resources**: Tiles where $(( (x + (\text{isForest} ? 4 : 0)) \pmod 8) + (y \pmod 8) \times 8) == (17 \times \text{blockIndex} + \text{prime\_offset}) \pmod{64}$.

### Native Villages & European Colonies (`ICONS.SS`)
- **European Colonies**:
  - Base Colony Defense Sprite (21x16):
    - Level 0 (None): Sprite 3
    - Level 1 (Stockade): Sprite 1
    - Level 2 (Fort): Sprite 0
    - Level 3 (Fortress): Sprite 2
  - Nation Flag Overlay (6x5 at offset +5, +0 on flagpole):
    - English (0): Sprite 118
    - French (1): Sprite 119
    - Spanish (2): Sprite 120
    - Dutch (3): Sprite 121
  - Colony population badge and centered name label beneath tile.
- **Indian Villages (21x16 at offset -2, +0)**:
  - Inca / Aztec: Sprite 11 (Pyramid / City)
  - Iroquois: Sprite 12 (Longhouse)
  - Arawak / Cherokee: Sprite 13 (Village)
  - Apache / Sioux / Tupi: Sprite 10 (Teepee / Camp)
  - Missionary Cross: Sprite 5 (13x16, rendered if `mission >= 0`)

### Gray Mask (Index 255)

Palette index 255 (RGB 129,129,129) is used as a mask in shoreline/cove sprites:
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
