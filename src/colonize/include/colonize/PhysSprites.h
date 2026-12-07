#pragma once

#include <cstdint>

namespace Colonize {

// ============================================================================
// PHYS0.SS Sprite Indices
// ============================================================================
//
// The PHYS0.SS sprite sheet contains 154 sprites for physical terrain features,
// resources, shorelines, and map overlays.
//
// Terrain features (rivers, mountains, hills, forests) use a consistent 4-bit
// encoding for adjacency connections to neighboring tiles:
//
//   Bit 0 (0x01) = East connection
//   Bit 1 (0x02) = West connection
//   Bit 2 (0x04) = South connection
//   Bit 3 (0x08) = North connection
//
// This gives 16 possible combinations (0-15) for each feature type.

namespace PhysConnection {
    constexpr uint8_t None      = 0x00;
    constexpr uint8_t East      = 0x01;
    constexpr uint8_t West      = 0x02;
    constexpr uint8_t South     = 0x04;
    constexpr uint8_t North     = 0x08;
    
    // Common combinations
    constexpr uint8_t EastWest      = East | West;           // 0x03
    constexpr uint8_t NorthSouth    = North | South;         // 0x0C
    constexpr uint8_t SouthEast     = South | East;          // 0x05
    constexpr uint8_t SouthWest     = South | West;          // 0x06
    constexpr uint8_t NorthEast     = North | East;          // 0x09
    constexpr uint8_t NorthWest     = North | West;          // 0x0A
    constexpr uint8_t All           = North | East | South | West;  // 0x0F
}

// ============================================================================
// Base Indices for Feature Categories
// ============================================================================

namespace PhysBase {
    constexpr int MajorRiver    = 0;    // 0-15: Major rivers (16 connection patterns)
    constexpr int SmallRiver    = 16;   // 16-31: Small rivers (16 connection patterns)
    constexpr int Mountain      = 32;   // 32-47: Mountains (16 connection patterns)
    constexpr int Hill          = 48;   // 48-63: Hills (16 connection patterns)
    constexpr int Forest        = 64;   // 64-79: Forests (16 connection patterns)
    constexpr int Road          = 80;   // 80-88: Roads (9 sprites)
    constexpr int Resource      = 89;   // 89-102: Resources
    constexpr int Special       = 103;  // 103-111: Special tiles
    constexpr int Shoreline     = 112;  // 112-139: Shorelines
    constexpr int RiverMouth    = 140;  // 140-147: River mouths
    constexpr int Misc          = 148;  // 148-153: Miscellaneous
}

// ============================================================================
// Major Rivers (0-15)
// ============================================================================

namespace PhysMajorRiver {
    constexpr int Separator         = 0;   // Unused
    constexpr int FlowingEast       = 1;   // River beginning flowing east
    constexpr int FlowingWest       = 2;   // River beginning flowing west
    constexpr int EastWest          = 3;   // River flowing east-west
    constexpr int FlowingSouth      = 4;   // River beginning flowing south
    constexpr int SouthToEast       = 5;   // River flowing south to east, 90 degree
    constexpr int SouthToWest       = 6;   // River flowing south to west, 90 degree
    constexpr int T_EastSouthWest   = 7;   // River T, west, south, east
    constexpr int FlowingNorth      = 8;   // River beginning flowing north
    constexpr int NorthToEast       = 9;   // River flowing north to east, 90 degree
    constexpr int NorthToWest       = 10;  // River flowing north to west, 90 degree
    constexpr int T_EastNorthWest   = 11;  // River T, west, north, east
    constexpr int NorthSouth        = 12;  // River flowing north-south
    constexpr int T_NorthEastSouth  = 13;  // River T, north, east, south
    constexpr int T_NorthWestSouth  = 14;  // River T, north, west, south
    constexpr int Cross             = 15;  // River cross, north, east, south, west
}

// ============================================================================
// Small Rivers (16-31)
// ============================================================================

namespace PhysSmallRiver {
    constexpr int Separator         = 16;  // Unused
    constexpr int FlowingEast       = 17;  // Small river beginning flowing east
    constexpr int FlowingWest       = 18;  // Small river beginning flowing west
    constexpr int EastWest          = 19;  // Small river flowing east-west
    constexpr int FlowingSouth      = 20;  // Small river beginning flowing south
    constexpr int EastSouth         = 21;  // Small river flowing east-south, 90 degree
    constexpr int WestSouth         = 22;  // Small river flowing west-south, 90 degree
    constexpr int T_EastSouthWest   = 23;  // Small river T, flowing east, south, west
    constexpr int FlowingNorth      = 24;  // Small river beginning flowing north
    constexpr int NorthEast         = 25;  // Small river flowing north-east, 90 degree
    constexpr int NorthWest         = 26;  // Small river flowing north-west, 90 degree
    constexpr int T_EastNorthWest   = 27;  // Small river T, flowing east, north, west
    constexpr int NorthSouth        = 28;  // Small river flowing north-south
    constexpr int T_NorthEastSouth  = 29;  // Small river T, flowing north, east, south
    constexpr int T_NorthWestSouth  = 30;  // Small river T, flowing north, west, south
    constexpr int Cross             = 31;  // Small river cross, north, east, south, west
}

// ============================================================================
// Mountains (32-47)
// ============================================================================

namespace PhysMountain {
    constexpr int Isolated          = 32;  // Isolated mountain
    constexpr int HeadingEast       = 33;  // Mountain start heading east
    constexpr int HeadingWest       = 34;  // Mountain start heading west
    constexpr int EastWest          = 35;  // Mountain chain connecting from east to west
    constexpr int HeadingSouth      = 36;  // Mountain start heading south
    constexpr int EastToSouth       = 37;  // Mountain chain connecting from east to south
    constexpr int WestToSouth       = 38;  // Mountain chain connecting from west to south
    constexpr int T_EastSouthWest   = 39;  // Mountain chain T connecting east, south, west
    constexpr int HeadingNorth      = 40;  // Mountain chain start heading north
    constexpr int NorthToEast       = 41;  // Mountain chain connecting north to east (N|E)
    constexpr int NorthToWest       = 42;  // Mountain chain connecting north to west
    constexpr int T_EastNorthWest   = 43;  // Mountain chain T connecting east, north, west
    constexpr int NorthSouth        = 44;  // Mountain chain connecting north to south
    constexpr int T_NorthEastSouth2 = 45;  // Mountain chain T connecting north, east, south
    constexpr int T_NorthWestSouth  = 46;  // Mountain chain T connecting north, west, south
    constexpr int Cross             = 47;  // Mountain chain cross, north, east, south, west
}

// ============================================================================
// Hills (48-63)
// ============================================================================

namespace PhysHill {
    constexpr int Isolated          = 48;  // Isolated hill
    constexpr int ConnectingEast    = 49;  // Hill start connecting east
    constexpr int ConnectingWest    = 50;  // Hill start connecting west
    constexpr int EastWest          = 51;  // Hill connecting east to west
    constexpr int ConnectingSouth   = 52;  // Hill start connecting south
    constexpr int EastToSouth       = 53;  // Hill connecting east to south, 90 degree
    constexpr int WestToSouth       = 54;  // Hill connecting west to south, 90 degree
    constexpr int T_EastSouthWest   = 55;  // Hill T connecting east, south, west (S|W|E)
    constexpr int ConnectingNorth   = 56;  // Hill start connecting north
    constexpr int NorthToEast       = 57;  // Hill connecting north to east (N|E)
    constexpr int NorthToWest       = 58;  // Hill connecting north to west
    constexpr int T_EastNorthWest   = 59;  // Hill T connecting east, north, west
    constexpr int NorthSouth        = 60;  // Hill connecting south to north
    constexpr int T_NorthEastSouth2 = 61;  // Hill T connecting north, east, south
    constexpr int T_NorthWestSouth  = 62;  // Hill T connecting north, west, south
    constexpr int Cross             = 63;  // Hill cross, north, east, south, west
}

// ============================================================================
// Forests (64-79)
// ============================================================================

namespace PhysForest {
    constexpr int Isolated          = 64;  // Isolated forest
    constexpr int HeadingEast       = 65;  // Forest start heading east
    constexpr int HeadingWest       = 66;  // Forest start heading west
    constexpr int EastWest          = 67;  // Forest connecting east-west
    constexpr int HeadingSouth      = 68;  // Forest start heading south
    constexpr int EastSouth         = 69;  // Forest connecting east-south
    constexpr int WestSouth         = 70;  // Forest connecting west-south
    constexpr int T_EastSouthWest   = 71;  // Forest T connecting east-south-west
    constexpr int HeadingNorth      = 72;  // Forest start heading north
    constexpr int NorthEast         = 73;  // Forest connecting north-east
    constexpr int NorthWest         = 74;  // Forest connecting north-west
    constexpr int T_NorthEastWest   = 75;  // Forest T connecting north-east-west
    constexpr int NorthSouth        = 76;  // Forest connecting north-south
    constexpr int T_NorthEastSouth  = 77;  // Forest T connecting north-east-south
    constexpr int T_NorthWestSouth  = 78;  // Forest T connecting north-west-south
    constexpr int Cross             = 79;  // Forest cross, north-east-south-west
}

// ============================================================================
// Roads (80-88)
// ============================================================================

namespace PhysRoad {
    constexpr int Isolated          = 80;  // Isolated road
    constexpr int North             = 81;  // Road start heading north
    constexpr int NorthEast         = 82;  // Road start heading north-east
    constexpr int East              = 83;  // Road start heading east
    constexpr int SouthEast         = 84;  // Road start heading south-east
    constexpr int South             = 85;  // Road start heading south
    constexpr int SouthWest         = 86;  // Road start heading south-west
    constexpr int West              = 87;  // Road start heading west
    constexpr int NorthWest         = 88;  // Road start heading north-west
}

// ============================================================================
// Resources (89-102)
// ============================================================================

namespace PhysResource {
    constexpr int SmallSilver       = 89;   // Small silver patch
    constexpr int Oasis             = 90;   // Oasis
    constexpr int Corn              = 91;   // Cornfield
    constexpr int Cotton            = 92;   // Cotton
    constexpr int Tobacco           = 93;   // Tobacco
    constexpr int SugarCane         = 94;   // Sugar cane
    constexpr int IronOre           = 95;   // Iron ore
    constexpr int Fishery           = 96;   // Fishery
    constexpr int Fur               = 97;   // Fur
    constexpr int Deer              = 98;   // Deer
    constexpr int Pine              = 99;   // Pine
    constexpr int Separator         = 100;  // Unused
    constexpr int BigSilver         = 101;  // Big silver patch
    constexpr int Wheat             = 102;  // Wheat field
}

// ============================================================================
// Special Tiles (103-111)
// ============================================================================

namespace PhysSpecial {
    constexpr int LostCityRumour    = 103;  // Lost city rumour
    constexpr int BlendNorth        = 104;  // Blending pattern, north tile
    constexpr int BlendEast         = 105;  // Blending pattern, east tile
    constexpr int BlendSouth        = 106;  // Blending pattern, south tile
    constexpr int BlendWest         = 107;  // Blending pattern, west tile
    constexpr int Empty1            = 108;  // Empty 8x8 black tile
    constexpr int Empty2            = 109;  // Empty 8x8 black tile
    constexpr int Empty3            = 110;  // Empty 8x8 black tile
    constexpr int Empty4            = 111;  // Empty 8x8 black tile
}

// ============================================================================
// Shorelines (112-139)
// ============================================================================

namespace PhysShoreline {
    // Peninsulas (land extending into sea)
    constexpr int ExtendEast        = 112;  // Shoreline extending to the sea (east)
    constexpr int ExtendSouth       = 113;  // Shoreline extending to the sea (south)
    constexpr int ExtendWest        = 114;  // Shoreline extending to the sea (west)
    constexpr int ExtendNorth       = 115;  // Shoreline extending to the sea (north)
    
    // Outer corners (land corners)
    constexpr int CornerSE          = 116;  // Shoreline corner south-east
    constexpr int CornerSW          = 117;  // Shoreline corner south-west
    constexpr int CornerNW          = 118;  // Shoreline corner north-west
    constexpr int CornerNE          = 119;  // Shoreline corner north-east
    
    // Straight shorelines (set 1)
    constexpr int NS_SeaEast        = 120;  // Shoreline running north-south, sea to the east
    constexpr int EW_SeaSouth       = 121;  // Shoreline running east-west, sea to the south
    constexpr int NS_SeaWest        = 122;  // Shoreline running north-south, sea to the west
    constexpr int EW_SeaNorth       = 123;  // Shoreline running east-west, sea to the north
    
    // Straight shorelines (set 2)
    constexpr int EW_SeaSouth2      = 124;  // Shoreline running east-west, sea to the south
    constexpr int NS_SeaWest2       = 125;  // Shoreline running north-south, sea to the west
    constexpr int EW_SeaNorth2      = 126;  // Shoreline running east-west, sea to the north
    constexpr int NS_SeaEast2       = 127;  // Shoreline running north-south, sea to the east
    
    // Inner corners (sea corners)
    constexpr int InnerSE           = 128;  // Shoreline corner, sea to the south-east
    constexpr int InnerSW           = 129;  // Shoreline corner, sea to the south-west
    constexpr int InnerNW           = 130;  // Shoreline corner, sea to the north-west
    constexpr int InnerNE           = 131;  // Shoreline corner, sea to the north-east
    
    // Bent shorelines
    constexpr int EW_SeaSouth3      = 132;  // Shoreline running east-west, sea to the south
    constexpr int NS_SeaWestBend    = 133;  // Shoreline running north-south, sea to the west, bending inward
    constexpr int EW_SeaNorth3      = 134;  // Shoreline running east-west, sea to the north
    constexpr int NS_SeaEast3       = 135;  // Shoreline running north-south, sea to the east
    
    // More corners
    constexpr int Corner2SE         = 136;  // Shoreline corner sea to the south-east
    constexpr int Corner2SW         = 137;  // Shoreline corner sea to the south-west
    constexpr int Corner2NW         = 138;  // Shoreline corner sea to the north-west
    constexpr int Corner2NE         = 139;  // Shoreline corner sea to the north-east
}

// ============================================================================
// River Mouths (140-147)
// ============================================================================

namespace PhysRiverMouth {
    constexpr int BigNorth          = 140;  // Big river starting heading north
    constexpr int BigEast           = 141;  // Big river starting heading east
    constexpr int BigSouth          = 142;  // Big river starting heading south
    constexpr int BigWest           = 143;  // Big river starting heading west
    constexpr int SmallNorth        = 144;  // Small river starting heading north
    constexpr int SmallEast         = 145;  // Small river starting heading east
    constexpr int SmallSouth        = 146;  // Small river starting heading south
    constexpr int SmallWest         = 147;  // Small river starting heading west
}

// ============================================================================
// Miscellaneous (148-153)
// ============================================================================

namespace PhysMisc {
    constexpr int Ocean             = 148;  // Ocean (1-indexed 149)
    constexpr int FogOfWar          = 148;  // Fog of War shroud (1-indexed 149)
    constexpr int PlowedField       = 149;  // Plowed field
    
    // 16x16 shoreline cove tiles - water pocket surrounded by land on 3 sides
    // Gray pixels = land texture mask, water already rendered (no transparency)
    constexpr int CoveSE            = 150;  // Water pocket in SE (land on N, NW, W)
    constexpr int CoveSW            = 151;  // Water pocket in SW (land on N, NE, E)
    constexpr int CoveNE            = 152;  // Water pocket in NE (land on S, SW, W)
    constexpr int CoveNW            = 153;  // Water pocket in NW (land on S, SE, E)
}

// ============================================================================
// Helper Functions
// ============================================================================

/**
 * Get the sprite index for a terrain feature based on neighbor connections.
 * 
 * @param base The base index for the feature type (e.g., PhysBase::Mountain)
 * @param connections A bitmask of PhysConnection flags indicating which neighbors have the same feature
 * @return The sprite index to use
 */
constexpr int getPhysSpriteIndex(int base, uint8_t connections) {
    return base + connections;
}

/**
 * Get sprite index for a connected terrain feature.
 * 
 * @param base Base index (PhysBase::Mountain, PhysBase::Hill, etc.)
 * @param hasNorth True if neighbor to north has same feature
 * @param hasEast True if neighbor to east has same feature
 * @param hasSouth True if neighbor to south has same feature
 * @param hasWest True if neighbor to west has same feature
 * @return The appropriate sprite index
 */
constexpr int getConnectedSprite(int base, bool hasNorth, bool hasEast, bool hasSouth, bool hasWest) {
    uint8_t connections = 0;
    if (hasEast)  connections |= PhysConnection::East;
    if (hasWest)  connections |= PhysConnection::West;
    if (hasSouth) connections |= PhysConnection::South;
    if (hasNorth) connections |= PhysConnection::North;
    return base + connections;
}

} // namespace Colonize
