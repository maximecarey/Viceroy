#pragma once

#include <cstdint>

namespace Viceroy {
namespace PaletteIndex {

// Standard DOS Colonization VGA UI Palette Indices (from VICEROY.PAL)

constexpr uint8_t Black = 0;             // RGB(0, 0, 0) - Outer borders, font shadow, canvas clear
constexpr uint8_t LightGray = 7;         // RGB(170, 170, 170) - Muted secondary requirements text
constexpr uint8_t White = 15;            // RGB(255, 255, 255) - White text on active selections
constexpr uint8_t TextGreen = 68;        // RGB(85, 149, 52) - Default UI body text & labels
constexpr uint8_t TextDarkGreen = 69;    // RGB(52, 130, 32) - Darker green UI labels & transit headers
constexpr uint8_t TextDisabled = 78;     // RGB(93, 101, 52) - Muted/disabled menu and option text
constexpr uint8_t GoldEmphasis = 80;     // RGB(206, 149, 52) - Gold text emphasis and hotkeys
constexpr uint8_t PediaGold = 149;       // RGB(198, 161, 32) - Terrain / Colonizopedia gold headers & title text
constexpr uint8_t TopBarMessageGold = 149; // DOS 0x95 - Europe / colony top-bar buy/sell status message
constexpr uint8_t TopBarMessageRed = 12;   // DOS 0x0C - Europe / colony top-bar error status message
constexpr uint8_t GoldHighlight = 145;   // RGB(255, 255, 141) - Map selection box
constexpr uint8_t LightBeige = 144;      // RGB(255, 255, 190) - Title & Founding Fathers names on reports
constexpr uint8_t BrightYellow = 146;    // RGB(255, 242, 93) - Bright yellow section headers & prompts on reports
constexpr uint8_t BrownHighlight = 128;  // RGB(121, 72, 52) - Inner bevel highlight & font highlight for green/accent text
constexpr uint8_t BrownBevelLight = 134; // RGB(88, 52, 36) - Mini-map / dialog inner bevel frame
constexpr uint8_t BrownBorder = 136;     // RGB(80, 44, 32) - Dialog mid-brown border ring
constexpr uint8_t BrownSelection = 138;  // RGB(60, 32, 24) - Dialog & menu selection bar, inner bevel shadow
constexpr uint8_t TransparentMask = 255; // RGB(206, 206, 206) - Upper layer sprite transparency mask

// UI elements in ColonyScreen & Views (from VICEROY.PAL)
constexpr uint8_t SelectionGreen = 10;   // RGB(85, 255, 85) - Worked tile & colonist selection border
constexpr uint8_t SelectionGreenDark = 2; // RGB(0, 170, 0) - Dark green village exclamation indicator
constexpr uint8_t ExclamCyanDark = 3;    // RGB(0, 170, 170) - Dark cyan village exclamation indicator
constexpr uint8_t ExclamCyanBright = 11; // RGB(85, 255, 255) - Bright cyan village exclamation indicator (Uneasy)
constexpr uint8_t ExclamYellowDark = 6;  // RGB(170, 85, 0) - Dark yellow/brown village exclamation indicator
constexpr uint8_t ExclamYellowBright = 14; // RGB(255, 255, 85) - Bright yellow village exclamation indicator (Restless)
constexpr uint8_t LightBlue = 56;        // RGB(76, 101, 174) - "No Ships In Port" harbor text
constexpr uint8_t StockBlue = 61;        // RGB(24, 28, 125) - Warehouse stock count (<100)
constexpr uint8_t StockYellow = 147;     // RGB(255, 226, 44) - Warehouse stock hundred digit (>=100)
constexpr uint8_t DeficitRed = 112;       // RGB(242, 0, 0) - Production deficit badge number & red X
constexpr uint8_t DarkRed = 117;         // RGB(161, 0, 0) - Stock overcapacity
constexpr uint8_t InactiveBorder = 57;   // RGB(64, 88, 164) - Authentic DOS inactive button border (Index 57)
constexpr uint8_t ButtonHighlight = 48;  // RGB(216, 236, 252) - Europe action button bottom/right highlight
constexpr uint8_t CoinGold = 148;        // RGB(226, 194, 40) - Gold coin fill
constexpr uint8_t CoinShadow = 150;      // RGB(165, 125, 28) - Gold coin shadow
constexpr uint8_t TradeRouteBg = 34;     // RGB(112, 112, 112) - Edit Trade Route screen background
constexpr uint8_t PrivateerDark = 44;    // RGB(36, 36, 36) - Dark gray badge for foreign Privateers
constexpr uint8_t DarkSlateGray = 45;    // RGB(28, 28, 28) - Dark panel background
constexpr uint8_t DeepCharcoal = 46;     // RGB(20, 20, 20) - Deep canvas card background

// Mini-Map Widget Palette Indices
constexpr uint8_t MiniMapBorder = 6;        // RGB(170, 85, 0) #aa5500 - Classic Brown Mini-Map border
constexpr uint8_t MiniMapViewport = 15;     // RGB(255, 255, 255) #ffffff - Viewport rectangle indicator
constexpr uint8_t MiniMapArctic = 18;       // RGB(234, 234, 234) - Mini-map polar ice
constexpr uint8_t MiniMapSeaLane = 59;      // RGB(40, 56, 145) - Mini-map sea lane blue
constexpr uint8_t MiniMapOcean = 58;        // RGB(52, 72, 157) - Mini-map deep ocean blue
constexpr uint8_t MiniMapMountain = 90;     // RGB(170, 145, 109) - Mini-map mountain brown/gray
constexpr uint8_t MiniMapHills = 91;        // RGB(153, 129, 93) - Mini-map hill tan
constexpr uint8_t MiniMapForest = 71;       // RGB(4, 93, 4) - Mini-map forest green
constexpr uint8_t MiniMapRiver = 56;        // RGB(76, 101, 174) - Mini-map river blue
constexpr uint8_t MiniMapTundra = 21;       // RGB(210, 210, 210) - Mini-map tundra pale gray
constexpr uint8_t MiniMapDesert = 111;      // RGB(194, 174, 133) - Mini-map desert sand
constexpr uint8_t MiniMapPlains = 74;       // RGB(153, 157, 64) - Mini-map plains olive earth
constexpr uint8_t MiniMapPrairie = 72;      // RGB(186, 186, 64) - Mini-map prairie yellow-green
constexpr uint8_t MiniMapGrassland = 70;    // RGB(28, 109, 16) - Mini-map grassland rich green
constexpr uint8_t MiniMapSavannah = 69;     // RGB(52, 129, 32) - Mini-map savannah medium green
constexpr uint8_t MiniMapMarsh = 79;        // RGB(80, 89, 48) - Mini-map marsh murky green
constexpr uint8_t MiniMapSwamp = 70;        // RGB(28, 109, 16) - Mini-map swamp dark green

// European Nation Palette Indices (from NAMES.TXT @COUNTRY)
constexpr uint8_t NationEngland = 12;     // Red
constexpr uint8_t NationFrance = 9;       // Blue
constexpr uint8_t NationSpain = 14;       // Yellow
constexpr uint8_t NationNetherlands = 13; // Orange

// European Nation Dark Tone Palette Indices (Sentry & Fortified Unit Order Glyphs)
constexpr uint8_t NationFranceDark = 1;      // Dark Blue (VGA Index 1: RGB 0, 0, 168)
constexpr uint8_t NationEnglandDark = 4;     // Dark Red (VGA Index 4: RGB 168, 0, 0)
constexpr uint8_t NationNetherlandsDark = 5; // Dark Orange / Brown (VGA Index 5: RGB 168, 72, 0)
constexpr uint8_t NationSpainDark = 6;       // Dark Yellow / Brown (VGA Index 6: RGB 168, 84, 0)

// Native Tribe Palette Indices (from NAMES.TXT @TRIBES)
constexpr uint8_t TribeInca = 97;
constexpr uint8_t TribeAztec = 149;
constexpr uint8_t TribeArawak = 54;
constexpr uint8_t TribeIroquois = 87;
constexpr uint8_t TribeCherokee = 67;
constexpr uint8_t TribeApache = 111;
constexpr uint8_t TribeSioux = 118;
constexpr uint8_t TribeTupi = 71;

// Native Tribe Dark Tone Palette Indices (from VICEROY.PAL, legible over Tribe* colors)
constexpr uint8_t TribeIncaDark = 92;      // Dark olive-tan over pale cream (97)
constexpr uint8_t TribeAztecDark = 151;    // Dark gold/ochre over gold (149)
constexpr uint8_t TribeArawakDark = 61;    // Deep navy blue over sky blue (54)
constexpr uint8_t TribeIroquoisDark = 138; // Deep dark brown over chestnut (87)
constexpr uint8_t TribeCherokeeDark = 71;  // Dark forest green over light green (67)
constexpr uint8_t TribeApacheDark = 94;    // Dark earth brown over sand (111)
constexpr uint8_t TribeSiouxDark = 0;      // Black over dark crimson (118)
constexpr uint8_t TribeTupiDark = 0;       // Black over dark forest green (71)

} // namespace PaletteIndex
} // namespace Viceroy
