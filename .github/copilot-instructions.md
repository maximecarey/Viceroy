# Viceroy - Copilot Instructions

A modern C++17 reimplementation of Sid Meier's Colonization (1994). Game logic and internal mechanics are extracted from decompiled original DOS binaries using AI-assisted reverse engineering. This project reverse-engineers the original game's binary asset formats and provides tools to view and run the game with the original assets.

## Architecture Overview

The project consists of three components:

- **`colonize`** (static library) - Core parsing library for all original game asset formats. Zero dependencies, pure C++17.
- **`viceroy`** - The game executable (SDL2). Currently a stub window.
- **`viewer`** - Asset viewer tool (SDL2) for debugging/inspecting parsed assets.

Data flow: Original assets → `MadsPack` decompression → Format-specific parsers → Runtime structs

## Key Binary Formats

All compressed assets use `MadsPack` ("MADSPACK 2.0" header) with FAB compression. Parse order matters:

| Extension | Format | Parser Class | Notes |
|-----------|--------|--------------|-------|
| `.PIK` | Pictures | `Picture` | Full-screen images (320x200 typically) |
| `.SS` | Sprites | `SpriteSheet` | RLE-compressed sprite sheets |
| `.FF` | Fonts | `Font` | 2-bit indexed bitmap fonts |
| `.MP` | Maps | `Map` | 58x72 tile grid with terrain flags |
| `.SAV` | Save Games | `SaveGame` | Fixed binary layout, starts with "COLONIZE" |
| `.TXT` | Text/Data | `TextParser` | Formatted text with `@ENTRY` markers |

### MadsPack Structure

```cpp
// Entry 0: Header/metadata (format-specific)
// Entry 1: Sprite info / glyph offsets (if applicable)  
// Entry 2: Palette data (RGB 6-bit, may be empty)
// Entry 3+: Pixel data
MadsPack pack("CURSOR.SS");
pack[0]._data;  // Header bytes
pack[2]._data;  // Palette (768 bytes for 256 colors × 3)
```

### Terrain Encoding (Map.h)

Terrain bytes combine base type (bits 0-2) and features (flags):
```cpp
// TerrainFeature namespace constants
0x08 = Light Forest, 0x10 = Heavy Forest, 0x18 = Sea
0x20 = Hills, 0x40 = River, 0x80 = Mountain, 0xC0 = Major River
```

## Build & Run

```bash
# Configure and build (CMake + SDL2 required)
cmake -B build && cmake --build build

# Run asset viewer (pass path to any original game asset)
./build/bin/viewer CURSOR.SS    # Sprites
./build/bin/viewer COLONY.PIK   # Picture
./build/bin/viewer AMER2.MP     # Map
./build/bin/viewer COLONY01.SAV # Save game
```

**Assets**: Original game files required. The game is available for purchase on [GOG.com](https://www.gog.com/).

## Code Conventions

- **Namespace**: All library code in `Colonize::` namespace
- **Include paths**: Public headers at `include/colonize/*.h`, use `#include "colonize/MadsPack.h"`
- **Binary reads**: Use `ReadLE<T>()` template from `utils.h` for little-endian safety
- **Ownership**: Parsers take `const MadsPack&` (caller manages lifetime)
- **Palette handling**: Many assets embed palettes; use `hasPalette()` before `getPalette()`
- **Index 0 transparency**: Sprite pixel value 0 is typically transparent, 206/206/206 gray also used

## Adding New Format Support

1. Add struct definitions to `include/colonize/NewFormat.h`
2. Implement parser in `src/NewFormat.cpp`, taking `const MadsPack&`
3. Add to `CMakeLists.txt` source list
4. Add viewer support in `SDLViewer::viewNewFormat()` and `AssetViewer::detectAssetType()`

## Text File Format (GAME.TXT, NAMES.TXT, etc.)

```
@ENTRY_NAME
@width=190
@smallfont
Text content with {emphasis} and ~hotkeys
@options
Option 1
Option 2
```

Special markers: `^` center, `^^` paragraph, `%STRING0` placeholder, `{}` emphasis

## Key Files Reference

- [SaveGame.h](src/colonize/include/colonize/SaveGame.h) - Complete save file structure with all game constants
- [Map.h](src/colonize/include/colonize/Map.h) - Terrain format documentation
- [GameData.h](src/colonize/include/colonize/GameData.h) - Parsed NAMES.TXT data structures
- [SDLViewer.cpp](src/viewer/src/SDLViewer.cpp) - Rendering examples for all asset types

## Sprite File Mappings

### Founding Fathers (CC-*.SS)

The `CC-00.SS` through `CC-24.SS` files contain portrait sprites for each Founding Father, indexed to match the `@FATHERS` section in `NAMES.TXT`:

| File | Founding Father | Type |
|------|-----------------|------|
| `CC-00.SS` | Adam Smith | Trade |
| `CC-01.SS` | Jakob Fugger | Trade |
| `CC-02.SS` | Peter Minuit | Trade |
| `CC-03.SS` | Peter Stuyvesant | Trade |
| `CC-04.SS` | Jan de Witt | Trade |
| `CC-05.SS` | Ferdinand Magellan | Exploration |
| `CC-06.SS` | Francisco Coronado | Exploration |
| `CC-07.SS` | Hernando de Soto | Exploration |
| `CC-08.SS` | Henry Hudson | Exploration |
| `CC-09.SS` | Sieur De La Salle | Exploration |
| `CC-10.SS` | Hernan Cortes | Military |
| `CC-11.SS` | George Washington | Military |
| `CC-12.SS` | Paul Revere | Military |
| `CC-13.SS` | Francis Drake | Military |
| `CC-14.SS` | John Paul Jones | Military |
| `CC-15.SS` | Thomas Jefferson | Political |
| `CC-16.SS` | Pocahontas | Political |
| `CC-17.SS` | Thomas Paine | Political |
| `CC-18.SS` | Simon Bolivar | Political |
| `CC-19.SS` | Benjamin Franklin | Political |
| `CC-20.SS` | William Brewster | Religious |
| `CC-21.SS` | William Penn | Religious |
| `CC-22.SS` | Jean de Brebeuf | Religious |
| `CC-23.SS` | Juan de Sepulveda | Religious |
| `CC-24.SS` | Bartolme de las Casas | Religious |

### National Flags (*1.SS, *2.SS)

Large flag sprites for overlay on backgrounds, indexed to match `@COUNTRY` order:

| Files | Nation |
|-------|--------|
| `ENGLND1.SS`, `ENGLND2.SS` | England |
| `FRANCE1.SS`, `FRANCE2.SS` | France |
| `SPAIN1.SS`, `SPAIN2.SS` | Spain |
| `DUTCH1.SS`, `DUTCH2.SS` | Netherlands |

### Advisor Sprites (MSS*.SS)

Advisor portrait sprites displayed above message boxes during gameplay:

| File | Advisor |
|------|---------|
| `MSS0.SS` | Naval Advisor |
| `MSS1.SS` | Military Advisor |
| `MSS2.SS` | Economic Advisor |
| `MSS3.SS` | Explorer Advisor |
| `MSS4.SS` | Religious Advisor |
| `MSS5.SS` | Colony Advisor |

### Ambassador Sprites (MYR*.SS)

Ambassador portrait sprites displayed above message boxes during diplomacy, indexed to match `@COUNTRY` order:

| File | Nation |
|------|--------|
| `MYR0.SS` | English |
| `MYR1.SS` | French |
| `MYR2.SS` | Spanish |
| `MYR3.SS` | Dutch |

### Indian Tribe Sprites (IND*A*.SS)

Indian portrait sprites displayed above message boxes during diplomacy, indexed by tribe and aggression level:

Pattern: `IND{tribe}A{aggression}.SS`
- Tribe (0-7): Matches `@TRIBES` order (Incas, Aztecs, Arawaks, Iroquois, Cherokee, Apache, Sioux, Tupi)
- Aggression (0-3): 0=happy, 1=neutral, 2=cautious, 3=hostile

| Files | Tribe |
|-------|-------|
| `IND0A0.SS` - `IND0A3.SS` | Incas |
| `IND1A0.SS` - `IND1A3.SS` | Aztecs |
| `IND2A0.SS` - `IND2A3.SS` | Arawaks |
| `IND3A0.SS` - `IND3A3.SS` | Iroquois |
| `IND4A0.SS` - `IND4A3.SS` | Cherokee |
| `IND5A0.SS` - `IND5A3.SS` | Apache |
| `IND6A0.SS` - `IND6A3.SS` | Sioux |
| `IND7A0.SS` - `IND7A3.SS` | Tupi |

### King Sprites (KING*.SS)

Sprites for the King audience sequence:

| File | Purpose |
|------|---------|
| `KING.SS` | Full-screen king sprite for audience/discussion |
| `KING1.SS`, `KING2.SS` | Animation frames |
| `KINGWIN.SS` | Victory sequence |
| `KINGLOSE.SS` | Defeat sequence |

### Woodcut Sprites (WDCUT*.SS)

Woodcut illustration sprites displayed in the center of a wood panel during event announcements. The `WOODFRAM.SS` sprite provides the wooden frame with a bright pink center region where the woodcut is composited. Titles are rendered using `FONT-NP.FF`.

Files are indexed to match `@WOODCUT` section in `WOODCUT.TXT` (offset by 1, index 0 has no sprite):

| File | Event |
|------|-------|
| `WDCUT01.SS` | Discovery of the New World |
| `WDCUT02.SS` | Building a Colony |
| `WDCUT03.SS` | Meeting the Natives |
| `WDCUT04.SS` | The Aztec Empire |
| `WDCUT05.SS` | The Inca Nation |
| `WDCUT06.SS` | Discovery of the Pacific Ocean |
| `WDCUT07.SS` | Entering Indian Village |
| `WDCUT08.SS` | The Fountain of Youth |
| `WDCUT09.SS` | Cargo from the New World |
| `WDCUT10.SS` | Meeting Fellow Europeans |
| `WDCUT11.SS` | Colony Burning |
| `WDCUT12.SS` | Colony Destroyed |
| `WDCUT13.SS` | Indian Raid |

### Opening Credits (OPENCRD*.SS)

Opening credits sprites displayed during the game intro sequence:

- `OPENCRD1.SS`, `OPENCRD2.SS`, `OPENCRD3.SS` - Credit text/graphics

### Opening Sequence Animations (OPEN*.SS)

The opening sequence uses `OPENBORD.SS` as a static background frame, with small animated sprites overlaid:

| File | Animation |
|------|-----------|
| `OPENBORD.SS` | Static background frame |
| `OPENSUN.SS` | Sun animation |
| `OPENFISH.SS` | Fish animation |
| `OPENSHIP.SS` | Ship animation |
| `OPENGUY.SS` | Character animation |
| `OPENMON1.SS`, `OPENMON2.SS`, `OPENMON3.SS` | Monster/creature animations |
| `OPENWND1.SS`, `OPENWND2.SS` | Wind/wave animations |
| `OPENBONK.SS` | Bonk animation |
| `OPENLOGO.SS` | Main game logo (reused in main menu, deep blue = transparent) |
| `OPENTILE.SS` | Tile elements |
| `MPSLOGO.SS` | MPS Labs animated logo |
| `MPSNAME.SS` | MPS Labs name animation |

### Closing Sequence (CLOS-*.SS)

The closing/ending animation uses `CLOS-BKG.PIK` as the static background, with animated sprite layers:

| File | Animation |
|------|-----------|
| `CLOS-BKG.PIK` | Static background |
| `CLOS-BEL.SS` | Bell animation |
| `CLOS-FWK.SS` | Firework animation |
| `CLOS-HAT.SS` | Hat animation |
| `CLOS-LDY.SS` | Lady animation |
| `CLOS-MAN.SS` | Man animation |
| `CLOS-MIL.SS` | Military animation |
| `CLOS-ROC.SS` | Rock/rocket animation |

### UI Elements

| File | Purpose |
|------|---------|
| `NAMEPLAT.SS` | Name plate sprites: [0] left end, [1] center (repeatable), [2] right end |
| `CURSOR.SS` | Mouse cursors: [0] normal arrow, [1] arrow with "TO" (used for trade routes/ship destinations) |
| `PARCH.SS` | Parchment texture used as background for dialogs |
| `TERRAIN.SS`, `PHYS0.SS` | Terrain map tiles |

### Game Icons (ICONS.SS)

The `ICONS.SS` sprite sheet contains all game icons (130+ sprites). Key categories:

**Colony Icons (0-4):** Stockade, Fort, Fortress, Unfortified colony, 1x1 spacer

**Ship/Unit Icons (5-16):** Caravel, Merchantman, Galleon, Wagon Train, Artillery, Semi-nomadic camp, Agrarian village, Advanced city, Civilized city, Privateer, Frigate, Treasure

**Map Overlays (17-21):** Lost city rumor overlay, White rectangles (16x16, 8x8, 4x4, 2x2)

**Cargo Icons (22-37):** Food, Sugar, Tobacco, Cotton, Furs, Lumber, Ore, Silver, Horses, Rum, Cigars, Cloth, Coats, Trade Goods, Tools, Muskets

**Grayed Cargo Icons (38-53):** Same as above but grayed out (unavailable/empty)

**Special Icons (54-67):** Hammers, Red X, Crosses, Fish, Tool-less Pioneer, Gun-less Soldier, Horse-less Scout, Missionary, Liberty Bell, Red rectangle, Red struck-out circle, Demoted artillery, Indian Converts, Production icon, Units present icon

**Unit Icons with Equipment (68-76):** Pioneer (with tools), Soldier (with muskets), Scout (with horses), Dragoon, Missionary, plus spacers

**Profession Icons (77-104):** Expert Farmers, Master Sugar Planters, Master Tobacco Planters, Master Cotton Planters, Expert Fur Trappers, Expert Lumberjacks, Expert Ore Miners, Expert Silver Miners, Expert Fishermen, Master Distillers, Master Tobacconists, Master Weavers, Master Fur Traders, Master Carpenters, Master Blacksmiths, Master Gunsmiths, Firebrand Preachers, Elder Statesmen, Expert Teachers, Free Colonists, Hardy Pioneers, Veteran Soldiers, Seasoned Scouts, Veteran Dragoons, Jesuit Missionaries, Indentured Servants, Petty Criminals

**Indian Icons (105-116):** Totem, Braves, Armed Braves, Mounted Braves, Mounted Warriors, Indian faces (happy, neutral, concerned, unhappy, angry)

**Flag Icons (117-127):** Red flag, Blue flag, Yellow flag, Orange flag, Close button, USA flag, Crown, Regular, Cavalry, Man-O-War, Continental Army, Continental Cavalry, Smaller US flag

Note: Colored flags and smaller US flag are used on units/colonies in map view to indicate nationality. Revolutionary players use the smaller US flag.

### Score Ranking Sprites (SCORE*.SS)

Score ranking images displayed at the end of the game, from worst to best:

- `SCORE01.SS` through `SCORE24.SS` - Rank 1 (worst) to Rank 24 (best)

### Victory Sequence (WIN*.SS)

| File | Purpose |
|------|---------|
| `WIN.SS` | Victory animation frame |
| `WIN-FWRK.SS` | Firework animation overlaid on victory sequence |

### Misc Textures

| File | Purpose |
|------|---------|
| `WOODTILE.SS` | Wood tile pattern for UI/dialog elements |

### Colony View Sprites

| File | Purpose |
|------|---------|
| `BUILDING.SS` | Building sprites for colony view |
| `BDARK.SS` | Building sprites (dark/alternate variant) for colony view |

Building sprite indices in `BUILDING.SS` (48 sprites):

| Index | Building | Notes |
|-------|----------|-------|
| 0 | Stockade | |
| 1 | Fort | |
| 2 | Fortress | |
| 3 | Armory | |
| 4 | Magazine | |
| 5 | Arsenal | |
| 6 | Docks | |
| 7 | Drydock | |
| 8 | Shipyard | |
| 9 | Town Hall | |
| 10-11 | (unused 1x1) | |
| 12 | Schoolhouse | |
| 13 | College | |
| 14 | University | |
| 15 | Warehouse | |
| 16 | Pasture | |
| 17 | (unused 1x1) | |
| 18 | Custom House | |
| 19 | Printing Press | |
| 20 | Newspaper | |
| 21 | Weaver's House | |
| 22 | Weaver's Shop | |
| 23 | Textile Mill | |
| 24 | Tobacconist's House | |
| 25 | Tobacconist's Shop | |
| 26 | Cigar Factory | |
| 27 | Rum Distiller's House | |
| 28 | Rum Distillery | |
| 29 | Rum Factory | |
| 30-31 | (unused 1x1, 2x2) | |
| 32 | Fur Trader's House | |
| 33 | Fur Trading Post | |
| 34 | Fur Factory | |
| 35 | Carpenter's Shop | |
| 36 | Lumber Mill | |
| 37 | Church | |
| 38 | Cathedral | |
| 39 | Blacksmith's House | |
| 40 | Blacksmith's Shop | |
| 41 | Iron Works | |
| 42-44 | Trees (3 variants) | Colony decoration |
| 45 | River Shore | Shown when no dock building |
| 46 | Stable | Standalone |
| 47 | Warehouse + Stable | Combined when both built |

`BDARK.SS` contains 46 sprites (same as above but darker, without indices 46-47).

### Declaration Signature Letters (DEC-*.SS)

Animated letter sprites used for signature animations (e.g., signing the Declaration of Independence):

- `DEC-UPPA.SS` through `DEC-UPPZ.SS` - Uppercase letters A-Z
- `DEC-LOWA.SS` through `DEC-LOWZ.SS` - Lowercase letters a-z
- `DEC-SQIG.SS` - Squiggle/flourish decoration

## Picture Files (.PIK)

### Game Screen Backgrounds

| File | Purpose |
|------|---------|
| `COLONY.PIK` | Colony view bottom background |
| `EUROPE.PIK` | Europe port screen |
| `OPENMENU.PIK` | Main menu background |
| `CUSTOMIZ.PIK` | Customize world dialog background |
| `DIFFICUL.PIK` | Difficulty selection screen |
| `NATIONS.PIK` | Nation selection screen |
| `CCBKGD.PIK` | Continental Congress background |
| `WOODPANL.PIK` | Wood screen background (fullscreen) |
| `WOODPAN2.PIK` | Wood screen background (fullscreen, alternate) |

### Report Screen Backgrounds

| File | Purpose |
|------|---------|
| `REPORT1.PIK` | Indian Advisor report |
| `REPORT2.PIK` | Religious Advisor report |
| `REPORT3.PIK` | Continental Congress report |
| `REPORT4.PIK` | Labor Advisor report |
| `REPORT5.PIK` | Economic Advisor report |
| `REPORT6.PIK` | Colony Advisor report |
| `REPORT7.PIK` | Naval Advisor report |
| `REPORT8.PIK` | Foreign Affairs Advisor report |
| `REPORT9.PIK` | Indian Advisor report (alternate) |

### Opening Sequence Pictures

| File | Purpose |
|------|---------|
| `OPENING.PIK` | Opening animation background (scrolled through) |
| `OPENBORD.PIK` | Opening sequence border frame |
| `LEVN0001.PIK` - `LEVN0010.PIK` | Intro sequence images |

### Declaration & Victory Pictures

| File | Purpose |
|------|---------|
| `DECLARAT.PIK` | Declaration of Independence background |
| `DECOIND.PIK` | Signed Declaration of Independence |
| `KINGLSS1.PIK`, `KINGLSS2.PIK` | King loss (defeat) screens |

### Closing Sequence Pictures

| File | Purpose |
|------|---------|
| `CLOS-BKG.PIK` | Closing sequence static background |

## Game Data Mappings (NAMES.TXT)

The `NAMES.TXT` file contains all game data constants organized by `@SECTION` markers. These indices are used throughout save files, sprites, and game logic.

### Terrain Types

**Unforested Terrain (@UNFORESTED)** - Index 0-7:

| Index | Name | Movement | Defense | Improvement | Value |
|-------|------|----------|---------|-------------|-------|
| 0 | Tundra | 1 | 0 | 4 | 2 |
| 1 | Desert | 1 | 0 | 3 | 2 |
| 2 | Plains | 1 | 0 | 3 | 4 |
| 3 | Prairie | 1 | 0 | 3 | 4 |
| 4 | Grassland | 1 | 0 | 3 | 4 |
| 5 | Savannah | 1 | 0 | 3 | 4 |
| 6 | Marsh | 2 | 1 | 5 | 2 |
| 7 | Swamp | 2 | 1 | 7 | 2 |

**Forested Terrain (@FORESTED)** - Index 8-15:

| Index | Name | Movement | Defense | Improvement | Value |
|-------|------|----------|---------|-------------|-------|
| 8 | Boreal | 2 | 2 | 4 | 3 |
| 9 | Scrub | 1 | 2 | 4 | 1 |
| 10 | Mixed | 2 | 2 | 4 | 3 |
| 11 | Broadleaf | 2 | 2 | 4 | 3 |
| 12 | Conifer | 2 | 2 | 4 | 3 |
| 13 | Tropical | 2 | 2 | 6 | 3 |
| 14 | Wetland | 3 | 2 | 6 | 1 |
| 15 | Rain | 3 | 3 | 7 | 1 |

**Other Terrain (@OTHER)** - Index 16-20:

| Index | Name | Movement | Defense | Improvement | Value |
|-------|------|----------|---------|-------------|-------|
| 16 | Arctic | 2 | 0 | 4 | 0 |
| 17 | Ocean | 1 | 0 | 2 | 3 |
| 18 | Sea Lane | 1 | 0 | 2 | 0 |
| 19 | Mountains | 3 | 6 | 7 | 2 |
| 20 | Hills | 2 | 4 | 4 | 2 |

### Special Resources (@RESOURCE)

| Index | Resource | Value |
|-------|----------|-------|
| 0 | Depleted Mine | 6 |
| 1 | Oasis | 3 |
| 2 | Wheat | 4 |
| 3 | Prime Cotton | 6 |
| 4 | Prime Tobacco | 6 |
| 5 | Prime Sugar | 7 |
| 6 | Minerals | 4 |
| 7 | Fishery | 5 |
| 8 | Beaver | 6 |
| 9 | Game | 6 |
| 10 | Prime Timber | 6 |
| 11 | Prime Timber | 6 |
| 12 | Silver Deposit | 12 |
| 13 | Ore Deposit | 6 |

### Nations (@COUNTRY)

| Index | Nation | Color ID | Home Port | Colony Name | Independent Name |
|-------|--------|----------|-----------|-------------|------------------|
| 0 | England | 12 | London | New England | United States of America |
| 1 | France | 9 | La Rochelle | New France | Republic of Quebec |
| 2 | Spain | 14 | Seville | New Spain | Republic of Mexico |
| 3 | Netherlands | 13 | Amsterdam | New Netherlands | Republic of Surinam |

### Leaders (@LEADERNAME)

| Index | Leader | Nation | Aggressive | Expansionist | Militaristic |
|-------|--------|--------|------------|--------------|--------------|
| 0 | Walter Raleigh | England | +1 | -1 | 0 |
| 1 | Jacques Cartier | France | 0 | +1 | 0 |
| 2 | Christopher Columbus | Spain | +1 | 0 | -1 |
| 3 | Michiel De Ruyter | Netherlands | -1 | 0 | +1 |

### Difficulty Levels (@DIFFICULTY)

| Index | Name |
|-------|------|
| 0 | Discoverer |
| 1 | Explorer |
| 2 | Conquistador |
| 3 | Governor |
| 4 | Viceroy |

### European Classes (@CLASS)

| Index | Class | Transport Cost |
|-------|-------|----------------|
| 0 | Petty Criminals | 300 |
| 1 | Indentured Servants | 400 |
| 2 | Peasant Farmers | 600 |
| 3 | Skilled Craftsmen | 800 |
| 4 | Hardy Pioneers | 1450 |
| 5 | Town Merchants | 1500 |
| 6 | Trained Mercenaries | 1900 |
| 7 | Educated Elite | 2000 |

### Buildings (@BUILDING)

| Index | Building | Cost | Tools×10 | Size | Min Colony | Upkeep |
|-------|----------|------|----------|------|------------|--------|
| 0 | Stockade | 64 | 0 | 3 | 3 | 0 |
| 1 | Fort | 120 | 10 | 3 | 3 | 10 |
| 2 | Fortress | 320 | 20 | 3 | 8 | 15 |
| 3 | Armory | 52 | 0 | 1 | 1 | 5 |
| 4 | Magazine | 120 | 5 | 1 | 8 | 10 |
| 5 | Arsenal | 240 | 10 | 1 | 8 | 15 |
| 6 | Docks | 52 | 0 | 4 | 1 | 5 |
| 7 | Drydock | 80 | 5 | 4 | 4 | 10 |
| 8 | Shipyard | 240 | 10 | 4 | 8 | 15 |
| 9 | Town Hall (Level 1) | 64 | 0 | 2 | 1 | 0 |
| 10 | Town Hall (Level 2) | 64 | 5 | 2 | 4 | 10 |
| 11 | Town Hall (Level 3) | 120 | 10 | 2 | 8 | 15 |
| 12 | Schoolhouse | 64 | 0 | 1 | 4 | 5 |
| 13 | College | 160 | 5 | 1 | 8 | 10 |
| 14 | University | 200 | 10 | 1 | 10 | 15 |
| 15 | Warehouse | 80 | 0 | 1 | 1 | 5 |
| 16 | Warehouse Expansion | 80 | 2 | 1 | 1 | 5 |
| 17 | Stable | 64 | 0 | 0 | 1 | 5 |
| 18 | Custom House | 160 | 5 | 0 | 1 | 15 |
| 19 | Printing Press | 52 | 2 | 0 | 1 | 5 |
| 20 | Newspaper | 120 | 5 | 0 | 4 | 10 |
| 21 | Weaver's House | 64 | 0 | 0 | 1 | 0 |
| 22 | Weaver's Shop | 64 | 2 | 0 | 1 | 5 |
| 23 | Textile Mill | 160 | 10 | 0 | 8 | 15 |
| 24 | Tobacconist's House | 64 | 0 | 0 | 1 | 0 |
| 25 | Tobacconist's Shop | 64 | 2 | 0 | 1 | 5 |
| 26 | Cigar Factory | 160 | 10 | 0 | 8 | 15 |
| 27 | Rum Distiller's House | 64 | 0 | 0 | 1 | 0 |
| 28 | Rum Distillery | 64 | 2 | 0 | 1 | 5 |
| 29 | Rum Factory | 160 | 10 | 0 | 8 | 15 |
| 30 | Capitol | 400 | 10 | 2 | 16 | 20 |
| 31 | Capitol Expansion | 400 | 10 | 2 | 16 | 10 |
| 32 | Fur Trader's House | 56 | 0 | 0 | 1 | 0 |
| 33 | Fur Trading Post | 56 | 2 | 0 | 1 | 5 |
| 34 | Fur Factory | 160 | 10 | 0 | 6 | 15 |
| 35 | Carpenter's Shop | 39 | 0 | 1 | 1 | 0 |
| 36 | Lumber Mill | 52 | 0 | 1 | 3 | 10 |
| 37 | Church | 64 | 0 | 2 | 3 | 5 |
| 38 | Cathedral | 176 | 10 | 2 | 16 | 15 |
| 39 | Blacksmith's House | 64 | 0 | 0 | 1 | 0 |
| 40 | Blacksmith's Shop | 64 | 2 | 0 | 1 | 5 |
| 41 | Iron Works | 240 | 10 | 0 | 8 | 15 |

### Professions (@JOB)

| Index | Job | Expert Title | Level | Europe Cost |
|-------|-----|--------------|-------|-------------|
| 0 | Farmer | Expert Farmers | 1 | 1100 |
| 1 | Sugar Planter | Master Sugar Planters | 2 | -1 |
| 2 | Tobacco Planter | Master Tobacco Planters | 2 | -1 |
| 3 | Cotton Planter | Master Cotton Planters | 2 | -1 |
| 4 | Fur Trapper | Expert Fur Trappers | 1 | -1 |
| 5 | Lumberjack | Expert Lumberjacks | 1 | 700 |
| 6 | Ore Miner | Expert Ore Miners | 1 | 600 |
| 7 | Silver Miner | Expert Silver Miners | 1 | 900 |
| 8 | Fisherman | Expert Fishermen | 1 | 1000 |
| 9 | Distiller | Master Distiller | 2 | 1100 |
| 10 | Tobacconist | Master Tobacconists | 2 | 1200 |
| 11 | Weaver | Master Weavers | 2 | 1300 |
| 12 | Fur Trader | Master Fur Traders | 2 | 950 |
| 13 | Carpenter | Master Carpenters | 1 | 1000 |
| 14 | Blacksmith | Master Blacksmiths | 2 | 1050 |
| 15 | Gunsmith | Master Gunsmiths | 2 | 850 |
| 16 | Preacher | Firebrand Preachers | 3 | 1500 |
| 17 | Statesman | Elder Statesmen | 3 | 1900 |
| 18 | Teacher | Expert Teachers | 4 | -1 |
| 19 | Colonist | Free Colonists | 4 | -1 |
| 20 | Pioneer | Hardy Pioneers | 1 | 1200 |
| 21 | Soldier | Veteran Soldiers | 2 | 2000 |
| 22 | Scout | Seasoned Scouts | 1 | -1 |
| 23 | Dragoon | Veteran Dragoons | 2 | -1 |
| 24 | Missionary | Jesuit Missionaries | 3 | 1400 |
| 25 | Ind. Servant | Indentured Servants | 4 | -1 |
| 26 | Criminal | Petty Criminals | 4 | -1 |
| 27 | Convert | Indian Converts | 4 | -1 |

Note: Level 4 = unlearnable, Cost -1 = not available for purchase

### Cargo Types (@CARGO)

| Index | Cargo | Start Low | Start High | Min | Max |
|-------|-------|-----------|------------|-----|-----|
| 0 | Food | 1 | 3 | 1 | 6 |
| 1 | Sugar | 4 | 7 | 3 | 7 |
| 2 | Tobacco | 3 | 5 | 2 | 5 |
| 3 | Cotton | 2 | 5 | 2 | 5 |
| 4 | Furs | 4 | 6 | 2 | 6 |
| 5 | Lumber | 2 | 2 | 2 | 2 |
| 6 | Ore | 3 | 6 | 2 | 6 |
| 7 | Silver | 20 | 20 | 2 | 20 |
| 8 | Horses | 2 | 3 | 2 | 11 |
| 9 | Rum | 11 | 13 | 1 | 20 |
| 10 | Cigars | 11 | 13 | 1 | 20 |
| 11 | Cloth | 11 | 13 | 1 | 20 |
| 12 | Coats | 11 | 13 | 1 | 20 |
| 13 | Trade Goods | 2 | 3 | 2 | 12 |
| 14 | Tools | 2 | 2 | 2 | 9 |
| 15 | Muskets | 3 | 3 | 2 | 20 |
| 16 | Hammers | - | - | - | - |
| 17 | Crosses | - | - | - | - |
| 18 | Liberty Bells | - | - | - | - |
| 19 | Flags | - | - | - | - |

Note: Indices 16-19 are non-tradeable production goods

### Unit Types (@UNIT)

| Index | Unit | Icon | Move | Attack | Combat | Cargo | Cost |
|-------|------|------|------|--------|--------|-------|------|
| 0 | Colonists | 101 | 1 | 0 | 1 | 0 | 1 |
| 1 | Soldiers | 103 | 1 | 2 | 2 | 0 | 2 |
| 2 | Pioneers | 102 | 1 | 0 | 1 | 0 | 2 |
| 3 | Missionaries | 106 | 2 | 0 | 1 | 0 | 1 |
| 4 | Dragoons | 105 | 4 | 3 | 3 | 0 | 3 |
| 5 | Scouts | 104 | 4 | 1 | 1 | 0 | 2 |
| 6 | Regulars | 126 | 1 | 5 | 5 | 0 | 3 |
| 7 | Cont. Cav. | 130 | 4 | 5 | 5 | 0 | 3 |
| 8 | Cavalry | 127 | 4 | 6 | 6 | 0 | 4 |
| 9 | Cont. Army | 129 | 1 | 4 | 4 | 0 | 3 |
| 10 | Treasure | 17 | 1 | 0 | 0 | 0 | 4 |
| 11 | Artillery | 10 | 1 | 7 | 5 | 0 | 6 |
| 12 | Wagon Train | 9 | 2 | 0 | 1 | 2 | 1 |
| 13 | Caravel | 6 | 4 | 0 | 2 | 2 | 4 |
| 14 | Merchantman | 7 | 5 | 0 | 6 | 4 | 6 |
| 15 | Galleon | 8 | 6 | 0 | 10 | 6 | 10 |
| 16 | Privateer | 15 | 8 | 8 | 8 | 2 | 8 |
| 17 | Frigate | 16 | 6 | 16 | 16 | 4 | 16 |
| 18 | Man-O-War | 128 | 5 | 24 | 24 | 6 | 32 |
| 19 | Braves | 110 | 1 | 1 | 1 | 0 | 1 |
| 20 | Armed Braves | 111 | 1 | 2 | 2 | 0 | 2 |
| 21 | Mtd. Braves | 112 | 4 | 2 | 2 | 0 | 2 |
| 22 | Mtd. Warriors | 113 | 4 | 3 | 3 | 0 | 3 |

### Indian Tribes (@TRIBES)

| Index | Tribe | Adjective | Treasure | Tech Level | Color |
|-------|-------|-----------|----------|------------|-------|
| 0 | Incas | Inca | Jewelled Relics | 3 (Civilized) | 97 |
| 1 | Aztecs | Aztec | Gold Bars | 2 (Advanced) | 149 |
| 2 | Arawaks | Arawak | Bone Jewelry | 1 (Agrarian) | 54 |
| 3 | Iroquois | Iroquois | Wood Carvings | 1 (Agrarian) | 87 |
| 4 | Cherokee | Cherokee | Turquoise | 1 (Agrarian) | 67 |
| 5 | Apache | Apache | Beads | 0 (Semi-Nomadic) | 111 |
| 6 | Sioux | Sioux | Beads | 0 (Semi-Nomadic) | 118 |
| 7 | Tupi | Tupi | Gems | 0 (Semi-Nomadic) | 71 |

### Indian Tech Levels (@LEVELS)

| Level | Name | Settlement | Plural |
|-------|------|------------|--------|
| 0 | Semi-Nomadic | Camp | Camps |
| 1 | Agrarian | Village | Villages |
| 2 | Advanced | City | Cities |
| 3 | Civilized | City | Cities |

### Indian Attitudes (@ATTITUDE)

| Index | Attitude |
|-------|----------|
| 0 | Content |
| 1 | Uneasy |
| 2 | Restless |
| 3 | Angry |
| 4 | War |

### Founding Father Types (@FOUNDING)

| Index | Type |
|-------|------|
| 0 | Trade |
| 1 | Exploration |
| 2 | Military |
| 3 | Political |
| 4 | Religious |
| 5 | Independence |

### Founding Fathers (@FATHERS)

| Index | Name | Type | Weight 1500s | Weight 1600s | Weight 1700s |
|-------|------|------|--------------|--------------|--------------|
| 0 | Adam Smith | Trade | 2 | 8 | 6 |
| 1 | Jakob Fugger | Trade | 0 | 5 | 8 |
| 2 | Peter Minuit | Trade | 9 | 1 | 0 |
| 3 | Peter Stuyvesant | Trade | 2 | 4 | 8 |
| 4 | Jan de Witt | Trade | 2 | 6 | 10 |
| 5 | Ferdinand Magellan | Exploration | 2 | 10 | 10 |
| 6 | Francisco Coronado | Exploration | 3 | 5 | 7 |
| 7 | Hernando de Soto | Exploration | 5 | 10 | 5 |
| 8 | Henry Hudson | Exploration | 10 | 1 | 0 |
| 9 | Sieur De La Salle | Exploration | 7 | 5 | 3 |
| 10 | Hernan Cortes | Military | 6 | 5 | 1 |
| 11 | George Washington | Military | 0 | 4 | 10 |
| 12 | Paul Revere | Military | 10 | 2 | 1 |
| 13 | Francis Drake | Military | 4 | 8 | 6 |
| 14 | John Paul Jones | Military | 0 | 6 | 7 |
| 15 | Thomas Jefferson | Political | 4 | 5 | 6 |
| 16 | Pocahontas | Political | 7 | 5 | 3 |
| 17 | Thomas Paine | Political | 1 | 2 | 8 |
| 18 | Simon Bolivar | Political | 0 | 4 | 6 |
| 19 | Benjamin Franklin | Political | 5 | 5 | 5 |
| 20 | William Brewster | Religious | 7 | 4 | 1 |
| 21 | William Penn | Religious | 8 | 5 | 2 |
| 22 | Jean de Brebeuf | Religious | 6 | 6 | 1 |
| 23 | Juan de Sepulveda | Religious | 3 | 8 | 3 |
| 24 | Bartolme de las Casas | Religious | 0 | 5 | 10 |

### Orders (@ORDERS)

| Index | Order | Key |
|-------|-------|-----|
| 0 | No Orders | - |
| 1 | Sentry | S |
| 2 | Trade Route | T |
| 3 | Go To | G |
| 4 | Live In Village | L |
| 5 | Fortify | F |
| 6 | Fortified | F |
| 7 | Build Colony | B |
| 8 | Clear/Plow | P |
| 9 | Build Road | R |
| 10-12 | (Reserved for AI) | - |

### Trade Values (@VALUES)

| Index | Quality |
|-------|---------|
| 0 | low quality |
| 1 | good |
| 2 | fine |
| 3 | excellent |

### Scenarios (@SCENARIO)

| File | Start X | Start Y | Player Positions |
|------|---------|---------|------------------|
| AMER2 | 34 | 20 | (39,10), (47,61), (50,33) |
| AMERICA | 56 | 27 | (67,12), (66,42), (84,65) |

## Viceroy UI Framework

The `viceroy` executable uses a screen-based UI architecture with SDL2. All UI classes are in the `Viceroy::` namespace.

### Screen System

Screens represent distinct UI states (main menu, game view, colony view). The `ScreenManager` manages a stack of screens.

```cpp
// Creating a custom screen
class MyScreen : public Viceroy::Screen {
public:
    void onEnter() override {
        // Called when screen becomes active - load assets, create dialogs
        auto dialog = getDialogManager()->createDialog("DIALOG_NAME");
    }
    
    void onExit() override {
        // Cleanup when screen is popped
    }
    
    ScreenResult handleEvent(const SDL_Event& event) override {
        // Handle input - return ScreenResult::Continue, Exit, PopScreen, or PushScreen
        if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE) {
            return ScreenResult::PopScreen;
        }
        return ScreenResult::Continue;
    }
    
    void render(SDL_Renderer* renderer) override {
        // Render background using AssetManager
        if (auto* bg = getAssetManager()->loadPicture("BACKGROUND.PIK")) {
            SDL_RenderCopy(renderer, bg->texture, nullptr, nullptr);
        }
        
        // Render dialog using DialogRenderer
        if (_dialog && getDialogRenderer()) {
            getDialogRenderer()->renderDialog(*_dialog);
        }
    }
};
```

**Screen accessors** (available in any Screen subclass):
- `getDialogManager()` - Create dialogs from GAME.TXT entries
- `getDialogRenderer()` - Render Dialog objects to screen
- `getAssetManager()` - Load pictures (.PIK) and sprites (.SS)
- `getFontManager()` - Access game fonts
- `getAssetsPath()` - Path to assets folder

### AssetManager

Centralized asset loading with caching. Assets are converted to SDL textures at load time using the default palette.

```cpp
// Initialize (done once in main)
AssetManager assets;
assets.initialize(renderer, configuredAssetsPath);
assets.setDefaultPalette(palette);  // For assets without embedded palette

// Load and use a picture (.PIK)
const CachedTexture* bg = assets.loadPicture("OPENMENU.PIK");
if (bg && bg->texture) {
    SDL_RenderCopy(renderer, bg->texture, nullptr, nullptr);
    // bg->width, bg->height available
}

// Load and use a sprite sheet (.SS)
const CachedSpriteSheet* sprites = assets.loadSpriteSheet("ICONS.SS");
if (sprites) {
    SDL_Texture* icon = sprites->getSprite(22);  // Cargo icon index 22 = Food
    size_t count = sprites->getSpriteCount();
}

// Get previously loaded assets (no reload)
const CachedTexture* cached = assets.getPicture("OPENMENU.PIK");
const CachedSpriteSheet* cachedSprites = assets.getSpriteSheet("ICONS.SS");

// Memory management
assets.unloadPicture("OPENMENU.PIK");
assets.unloadSpriteSheet("ICONS.SS");
assets.clearCache();  // Clear all cached assets

// Path helper
std::string fullPath = assets.getFullPath("CURSOR.SS");
```

### FontManager

Manages game fonts with automatic loading of standard font files.

```cpp
// Initialize
auto fontManager = std::make_shared<FontManager>();
fontManager->setAssetsPath(configuredAssetsPath);
fontManager->loadStandardFonts();  // Loads FONTINTR.FF, FONTSMAL.FF, FONTTINY.FF, etc.

// Get fonts by type
const Colonize::Font* normal = fontManager->getFont(FontType::Normal);   // FONTINTR.FF
const Colonize::Font* small = fontManager->getFont(FontType::Small);     // FONTSMAL.FF
const Colonize::Font* tiny = fontManager->getFont(FontType::Tiny);       // FONTTINY.FF
const Colonize::Font* king = fontManager->getFont(FontType::King);       // FONTKING.FF
const Colonize::Font* noPal = fontManager->getFont(FontType::NoPalette); // FONT-NP.FF

// Convenience accessors
const Colonize::Font* f = fontManager->getNormalFont();
const Colonize::Font* s = fontManager->getSmallFont();
const Colonize::Font* t = fontManager->getTinyFont();

// Load custom font by filename
fontManager->loadFont("FONTKING.FF");
const Colonize::Font* custom = fontManager->getFont("FONTKING.FF");

// Palette for font rendering
fontManager->setPalette(palette);
fontManager->loadDefaultPalette();  // Load from assets

// Check if ready
if (fontManager->isReady()) { /* normal + small fonts loaded */ }
```

**FontType enum:**
| Type | File | Usage |
|------|------|-------|
| `Normal` | FONTINTR.FF | Standard dialog text |
| `Small` | FONTSMAL.FF | Small UI text |
| `Tiny` | FONTTINY.FF | Very small text, `@smallfont` dialogs |
| `King` | FONTKING.FF | King's audience sequences |
| `NoPalette` | FONT-NP.FF | Woodcut titles (no embedded palette) |

### DialogRenderer

Renders Dialog objects (from GAME.TXT) with proper styling, scaling, and word wrapping.

```cpp
// Initialize
DialogRenderer dialogRenderer(renderer, screenWidth, screenHeight);
dialogRenderer.setFontManager(fontManager);
dialogRenderer.setAssetManager(&assetManager);

// Render a dialog
Dialog dialog = dialogManager.createDialog("BEGINMENU");
dialog.setPlaceholder("%STRING0", "1.0.0");  // Replace placeholders
dialogRenderer.renderDialog(dialog);

// Handle window resize
dialogRenderer.setScreenSize(newWidth, newHeight);

// Customize colors
DialogColors colors;
colors.text = {84, 148, 52, 0xFF};       // Green text
colors.emphasis = {204, 148, 52, 0xFF};  // Golden emphasis
colors.hotkey = {204, 148, 52, 0xFF};    // Hotkey color
dialogRenderer.setColors(colors);

// Get scale factors (original 320x200 → current resolution)
float scaleX = dialogRenderer.getScaleX();
float scaleY = dialogRenderer.getScaleY();

// Check if ready
if (dialogRenderer.isReady()) { /* fonts loaded */ }
```

**DialogColors fields:**
- `background` - Dialog box fill (default: transparent)
- `border` - Border color (dark brown)
- `text` - Normal text (green)
- `emphasis` - Text in `{braces}` (golden)
- `hotkey` - Hotkey `~letter` (golden)
- `selected` - Selected option background (dark brown)
- `selectedText` - Selected option text (white)
- `checkbox` / `checkboxFill` - Checkbox styling

**Scaling:** DialogRenderer automatically scales from original 320x200 resolution to current window size. All dialog coordinates and dimensions in GAME.TXT are in original resolution units.

### Complete Screen Example

```cpp
#include "Screen.h"
#include "AssetManager.h"
#include "DialogRenderer.h"

class GameScreen : public Viceroy::Screen {
public:
    void onEnter() override {
        // Create dialog from GAME.TXT
        _dialog = getDialogManager()->createDialog("GAMEMENU");
    }
    
    ScreenResult handleEvent(const SDL_Event& event) override {
        if (event.type == SDL_KEYDOWN) {
            switch (event.key.keysym.sym) {
                case SDLK_UP: _dialog->selectPrevious(); break;
                case SDLK_DOWN: _dialog->selectNext(); break;
                case SDLK_RETURN:
                    return handleSelection(_dialog->getSelectedIndex());
                case SDLK_ESCAPE:
                    return ScreenResult::PopScreen;
                default:
                    // Check hotkey (a-z)
                    if (event.key.keysym.sym >= SDLK_a && event.key.keysym.sym <= SDLK_z) {
                        char c = static_cast<char>(event.key.keysym.sym);
                        if (_dialog->handleHotkey(c)) {
                            return handleSelection(_dialog->getSelectedIndex());
                        }
                    }
            }
        }
        return ScreenResult::Continue;
    }
    
    void render(SDL_Renderer* renderer) override {
        // Background
        if (auto* bg = getAssetManager()->loadPicture("BACKGROUND.PIK")) {
            SDL_RenderCopy(renderer, bg->texture, nullptr, nullptr);
        }
        
        // Sprite overlay
        if (auto* sprites = getAssetManager()->loadSpriteSheet("ICONS.SS")) {
            SDL_Texture* icon = sprites->getSprite(54);  // Hammers icon
            // ... render icon
        }
        
        // Dialog
        if (_dialog) {
            getDialogRenderer()->renderDialog(*_dialog);
        }
    }

private:
    std::unique_ptr<Dialog> _dialog;
};
```

## External References

Other reverse-engineering efforts (useful for inspiration, but not authoritative):

- [ColonizationAssistant](https://github.com/roberthusak/ColonizationAssistant) - C# implementation with save file parsing
- [colsaves](https://github.com/henryjfry/colsaves) - Python save file editor
- [Colonization-SAV-files](https://github.com/nawagers/Colonization-SAV-files) - SAV format documentation
- [MADSPackViewer](https://github.com/TheRealAyCe/MADSPackViewer) - MadsPack format viewer/extractor
- [ScummVM compression.h](https://doxygen.scummvm.org/d1/daf/compression_8h_source.html) - FAB decompression reference
- [CivFanatics SAV Hacking](https://forums.civfanatics.com/threads/sav-hacking.5011/) - Community save file research
- [Allegro Forums](https://www.allegro.cc/forums/thread/451713) - Sprite/graphics format discussion