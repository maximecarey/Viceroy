# PHYS0.SS - Physical Terrain Feature Sprites

The `PHYS0.SS` sprite sheet contains 154 sprites used for rendering physical terrain features, resources, shorelines, and other map overlays.

## Organization Overview

| Index Range | Category | Count |
|-------------|----------|-------|
| 0-15 | Major Rivers (16 connection patterns) | 16 |
| 16-31 | Small Rivers (16 connection patterns) | 16 |
| 32-47 | Mountains (16 connection patterns) | 16 |
| 48-63 | Hills (16 connection patterns) | 16 |
| 64-79 | Forests (16 connection patterns) | 16 |
| 80-88 | Roads (8 directions + isolated) | 9 |
| 89-102 | Resources | 14 |
| 103-111 | Special Tiles (LCR, blends, empty) | 9 |
| 112-139 | Shorelines (8x8 tiles) | 28 |
| 140-147 | River Mouths | 8 |
| 148-153 | Miscellaneous (ocean, plowed, coves) | 6 |

## Connection Pattern Encoding

The terrain features (rivers, mountains, hills, forests) use a consistent 4-bit encoding for adjacency connections to neighboring tiles:

```
Bit 0 (0x01) = East connection
Bit 1 (0x02) = West connection  
Bit 2 (0x04) = South connection
Bit 3 (0x08) = North connection
```

This gives 16 possible combinations (0-15) for each feature type, covering all possible neighbor configurations:
- `0000` = Isolated (no connections)
- `0001` = East only
- `0010` = West only
- `0011` = East-West
- `0100` = South only
- `0101` = South-East corner
- `0110` = South-West corner
- `0111` = T-junction (East-South-West)
- `1000` = North only
- `1001` = North-East corner
- `1010` = North-West corner
- `1011` = T-junction (East-North-West)
- `1100` = North-South
- `1101` = T-junction (North-East-South)
- `1110` = T-junction (North-West-South)
- `1111` = Cross (all four directions)

## Sprite Index Reference

### Major Rivers (0-15)
| Index | Description |
|-------|-------------|
| 0 | Separator (unused) |
| 1 | River beginning flowing east |
| 2 | River beginning flowing west |
| 3 | River flowing east-west |
| 4 | River beginning flowing south |
| 5 | River flowing south to east, 90 degree |
| 6 | River flowing south to west, 90 degree |
| 7 | River T, west, south, east |
| 8 | River beginning flowing north |
| 9 | River flowing north to east, 90 degree |
| 10 | River flowing north to west, 90 degree |
| 11 | River T, west, north, east |
| 12 | River flowing north-south |
| 13 | River T, north, east, south |
| 14 | River T, north, west, south |
| 15 | River cross, north, east, south, west |

### Small Rivers (16-31)
| Index | Description |
|-------|-------------|
| 16 | Separator (unused) |
| 17 | Small river beginning flowing east |
| 18 | Small river beginning flowing west |
| 19 | Small river flowing east-west |
| 20 | Small river beginning flowing south |
| 21 | Small river flowing east-south, 90 degree |
| 22 | Small river flowing west-south, 90 degree |
| 23 | Small river T, flowing east, south, west |
| 24 | Small river beginning flowing north |
| 25 | Small river flowing north-east, 90 degree |
| 26 | Small river flowing north-west, 90 degree |
| 27 | Small river T, flowing east, north, west |
| 28 | Small river flowing north-south |
| 29 | Small river T, flowing north, east, south |
| 30 | Small river T, flowing north, west, south |
| 31 | Small river cross, north, east, south, west |

### Mountains (32-47)
| Index | Description |
|-------|-------------|
| 32 | Isolated mountain |
| 33 | Mountain start heading east |
| 34 | Mountain start heading west |
| 35 | Mountain chain connecting from east to west |
| 36 | Mountain start heading south |
| 37 | Mountain chain connecting from east to south |
| 38 | Mountain chain connecting from west to south |
| 39 | Mountain chain T connecting east, south, west |
| 40 | Mountain chain start heading north |
| 41 | Mountain chain connecting north to east |
| 42 | Mountain chain connecting north to west |
| 43 | Mountain chain T connecting east, north, west |
| 44 | Mountain chain connecting north to south |
| 45 | Mountain chain T connecting north, east, south |
| 46 | Mountain chain T connecting north, west, south |
| 47 | Mountain chain cross, north, east, south, west |

### Hills (48-63)
| Index | Description |
|-------|-------------|
| 48 | Isolated hill |
| 49 | Hill start connecting east |
| 50 | Hill start connecting west |
| 51 | Hill connecting east to west |
| 52 | Hill start connecting south |
| 53 | Hill connecting east to south, 90 degree |
| 54 | Hill connecting west to south, 90 degree |
| 55 | Hill T connecting east, south, west |
| 56 | Hill start connecting north |
| 57 | Hill connecting north to east |
| 58 | Hill connecting north to west |
| 59 | Hill T connecting east, north, west |
| 60 | Hill connecting south to north |
| 61 | Hill T connecting north, east, south |
| 62 | Hill T connecting north, west, south |
| 63 | Hill cross, north, east, south, west |

### Forests (64-79)
| Index | Description |
|-------|-------------|
| 64 | Isolated forest |
| 65 | Forest start heading east |
| 66 | Forest start heading west |
| 67 | Forest connecting east-west |
| 68 | Forest start heading south |
| 69 | Forest connecting east-south |
| 70 | Forest connecting west-south |
| 71 | Forest T connecting east-south-west |
| 72 | Forest start heading north |
| 73 | Forest connecting north-east |
| 74 | Forest connecting north-west |
| 75 | Forest T connecting north-east-west |
| 76 | Forest connecting north-south |
| 77 | Forest T connecting north-east-south |
| 78 | Forest T connecting north-west-south |
| 79 | Forest cross, north-east-south-west |

### Roads (80-88)
| Index | Description |
|-------|-------------|
| 80 | Isolated road |
| 81 | Road start heading north |
| 82 | Road start heading north-east |
| 83 | Road start heading east |
| 84 | Road start heading south-east |
| 85 | Road start heading south |
| 86 | Road start heading south-west |
| 87 | Road start heading west |
| 88 | Road start heading north-west |

### Resources (89-102)
| Index | Description |
|-------|-------------|
| 89 | Small silver patch |
| 90 | Oasis |
| 91 | Cornfield |
| 92 | Cotton |
| 93 | Tobacco |
| 94 | Sugar cane |
| 95 | Iron ore |
| 96 | Fishery |
| 97 | Fur |
| 98 | Deer |
| 99 | Pine |
| 100 | Separator (unused) |
| 101 | Big silver patch |
| 102 | Wheat field |

### Special Tiles (103-111)
| Index | Description |
|-------|-------------|
| 103 | Lost city rumour |
| 104 | Blending pattern, north tile |
| 105 | Blending pattern, east tile |
| 106 | Blending pattern, south tile |
| 107 | Blending pattern, west tile |
| 108 | Empty 8x8 black tile |
| 109 | Empty 8x8 black tile |
| 110 | Empty 8x8 black tile |
| 111 | Empty 8x8 black tile |

### Shorelines (112-139)

Shoreline sprites are 8x8 tiles used to create smooth land/water transitions. They use palette index 255 (gray) as a mask to sample from adjacent land terrain texture.

| Index | Name | Description |
|-------|------|-------------|
| 112 | ExtendEast | Land extending into water (from west) |
| 113 | ExtendSouth | Land extending into water (from north) |
| 114 | ExtendWest | Land extending into water (from east) |
| 115 | ExtendNorth | Land extending into water (from south) |
| 116 | CornerSE | Outer corner, land to NW diagonal only |
| 117 | CornerSW | Outer corner, land to NE diagonal only |
| 118 | CornerNW | Outer corner, land to SE diagonal only |
| 119 | CornerNE | Outer corner, land to SW diagonal only |
| 120 | NS_SeaEast | Straight N-S shoreline, sea to east |
| 121 | EW_SeaSouth | Straight E-W shoreline, sea to south |
| 122 | NS_SeaWest | Straight N-S shoreline, sea to west |
| 123 | EW_SeaNorth | Straight E-W shoreline, sea to north |
| 124 | EW_SeaSouth2 | Straight E-W shoreline, sea to south (variant) |
| 125 | NS_SeaWest2 | Straight N-S shoreline, sea to west (variant) |
| 126 | EW_SeaNorth2 | Straight E-W shoreline, sea to north (variant) |
| 127 | NS_SeaEast2 | Straight N-S shoreline, sea to east (variant) |
| 128 | InnerSE | Inner corner, land on N and W cardinals |
| 129 | InnerSW | Inner corner, land on N and E cardinals |
| 130 | InnerNW | Inner corner, land on S and E cardinals |
| 131 | InnerNE | Inner corner, land on S and W cardinals |
| 132 | EW_SeaSouth3 | Straight E-W shoreline, sea to south (variant) |
| 133 | NS_SeaWestBend | N-S shoreline with inward bend, sea to west |
| 134 | EW_SeaNorth3 | Straight E-W shoreline, sea to north (variant) |
| 135 | NS_SeaEast3 | Straight N-S shoreline, sea to east (variant) |
| 136 | Corner2SE | Corner variant, sea to SE |
| 137 | Corner2SW | Corner variant, sea to SW |
| 138 | Corner2NW | Corner variant, sea to NW |
| 139 | Corner2NE | Corner variant, sea to NE |

### River Mouths (140-147)

River mouth sprites overlay on water tiles where rivers connect to ocean/lake.

| Index | Name | Description |
|-------|------|-------------|
| 140 | BigNorth | Major river mouth, river from north |
| 141 | BigEast | Major river mouth, river from east |
| 142 | BigSouth | Major river mouth, river from south |
| 143 | BigWest | Major river mouth, river from west |
| 144 | SmallNorth | Small river mouth, river from north |
| 145 | SmallEast | Small river mouth, river from east |
| 146 | SmallSouth | Small river mouth, river from south |
| 147 | SmallWest | Small river mouth, river from west |

### Miscellaneous (148-153)

| Index | Name | Description |
|-------|------|-------------|
| 148 | Ocean / FogOfWar | Ocean water tile (`PhysMisc::FogOfWar` alias for Fog of War shroud) |
| 149 | PlowedField | Plowed/cultivated field overlay |
| 150 | CoveSE | 16x16 cove tile, water pocket in SE (land on N, NW, W) |
| 151 | CoveSW | 16x16 cove tile, water pocket in SW (land on N, NE, E) |
| 152 | CoveNE | 16x16 cove tile, water pocket in NE (land on S, SW, W) |
| 153 | CoveNW | 16x16 cove tile, water pocket in NW (land on S, SE, E) |

## Cove Tiles

The cove tiles (150-153) are special 16x16 tiles used when a water tile has land on two adjacent cardinal directions plus the diagonal between them (L-shaped land pattern). They use gray masking like shoreline sprites to sample land texture.
