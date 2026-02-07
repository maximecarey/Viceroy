#pragma once

#include <cstdint>

namespace Colonize {

/**
 * Sprite indices for ICONS.SS
 * 
 * This file documents the layout of sprites in ICONS.SS and provides
 * helper functions to map game data indices to sprite indices.
 * 
 * All enums use `enum class` for type safety. Use static_cast<int>() or
 * the provided helper functions to get the underlying sprite index.
 */
namespace Icons {

// ============================================================================
// Colony Map Icons (0-3)
// ============================================================================
enum class Colony : int {
    Stockade = 0,
    Fort = 1,
    Fortress = 2,
    Basic = 3       // Unfortified colony
};

// ============================================================================
// Unit Icons - All units that can appear on the map
// Includes ships, vehicles, land units, professions, badges, Indian units
// ============================================================================
enum class Unit : int {
    // Ships (5-7, 14-15, 127)
    Caravel = 5,
    Merchantman = 6,
    Galleon = 7,
    Privateer = 14,
    Frigate = 15,
    ManOWar = 127,
    
    // Vehicles (8-9, 16, 65)
    WagonTrain = 8,
    Artillery = 9,
    Treasure = 16,
    DamagedArtillery = 65,
    
    // Unequipped unit variants (58-61, 66)
    PioneerWithoutTools = 58,
    SoldierWithoutMuskets = 59,
    ScoutWithoutHorses = 60,
    MissionaryWithoutCross = 61,
    IndianConvert = 66,
    
    // Map unit icons (73-77)
    Pioneer = 73,
    Soldier = 74,
    Scout = 75,
    Dragoon = 76,
    Missionary = 77,
    
    // Profession icons (81-107) - match @JOB order in NAMES.TXT
    ExpertFarmer = 81,
    MasterSugarPlanter = 82,
    MasterTobaccoPlanter = 83,
    MasterCottonPlanter = 84,
    ExpertFurTrapper = 85,
    ExpertLumberjack = 86,
    ExpertOreMiner = 87,
    ExpertSilverMiner = 88,
    ExpertFisherman = 89,
    MasterDistiller = 90,
    MasterTobacconist = 91,
    MasterWeaver = 92,
    MasterFurTrader = 93,
    MasterCarpenter = 94,
    MasterBlacksmith = 95,
    MasterGunsmith = 96,
    FirebrandPreacher = 97,
    ElderStatesman = 98,
    ExpertTeacher = 99,
    FreeColonist = 100,
    HardyPioneer = 101,
    VeteranSoldier = 102,
    SeasonedScout = 103,
    VeteranDragoon = 104,
    JesuitMissionary = 105,
    IndenturedServant = 106,
    PettyCriminal = 107,
    
    // Indian units (108-112)
    IndianTotem = 108,
    Brave = 109,
    ArmedBrave = 110,
    MountedBrave = 111,
    MountedWarrior = 112,
    
    // Royal/Revolutionary units (125-126, 128-129)
    Regular = 125,              // King's Regular soldier
    Cavalry = 126,              // King's Cavalry
    ContinentalArmy = 128,
    ContinentalCavalry = 129
};

// ============================================================================
// Indian Village Icons (10-13, 17)
// ============================================================================
enum class Village : int {
    Tipi = 10,      // Semi-nomadic (Apache, Sioux, Tupi)
    House = 11,     // Agrarian (Arawak, Iroquois, Cherokee)
    Aztec = 12,     // Advanced (Aztec)
    Inca = 13,      // Civilized (Inca)
    Capital = 17    // Capital marker overlay
};

// ============================================================================
// Selection Borders (18-21, 63)
// ============================================================================
enum class Border : int {
    Active16 = 18,  // 16x16 active tile border (white)
    Active8 = 19,   // 8x8 medium active tile border
    Active4 = 20,   // 4x4 small active tile border
    Active2 = 21,   // 2x2 very small active tile border
    Red16 = 63      // 16x16 red selection border
};

// ============================================================================
// Cargo Icons (22-37) - Enabled state
// Values match CargoType enum order (0-15), offset by 22
// ============================================================================
enum class Cargo : int {
    Food = 22,
    Sugar = 23,
    Tobacco = 24,
    Cotton = 25,
    Furs = 26,
    Lumber = 27,
    Ore = 28,
    Silver = 29,
    Horses = 30,
    Rum = 31,
    Cigars = 32,
    Cloth = 33,
    Coats = 34,
    TradeGoods = 35,
    Tools = 36,
    Muskets = 37
};

// ============================================================================
// Cargo Icons (38-53) - Disabled/Boycotted state
// Same order as Cargo, offset by 16
// ============================================================================
enum class CargoDisabled : int {
    Food = 38,
    Sugar = 39,
    Tobacco = 40,
    Cotton = 41,
    Furs = 42,
    Lumber = 43,
    Ore = 44,
    Silver = 45,
    Horses = 46,
    Rum = 47,
    Cigars = 48,
    Cloth = 49,
    Coats = 50,
    TradeGoods = 51,
    Tools = 52,
    Muskets = 53
};

// ============================================================================
// Colony Production Icons (54-57, 62)
// ============================================================================
enum class Production : int {
    Hammer = 54,
    Cross = 56,
    Fish = 57,
    Bell = 62
};

// ============================================================================
// UI Elements (55, 64, 67-69, 122-124)
// ============================================================================
enum class UI : int {
    BigRedX = 55,           // Cancel/error indicator
    DisallowedSign = 64,    // Cannot place here
    ToggleHouse = 67,       // Building toggle
    ToggleMuskets = 68,     // Muskets production toggle
    ToggleTools = 69,       // Tools production toggle
    ButtonClose = 122,      // Close/X button
    AmericaFlag = 123,      // Large American flag (UI/declaration)
    Crown = 124             // Royal crown icon
};

// ============================================================================
// Indian Mood/Face Icons (113-117)
// ============================================================================
enum class IndianFace : int {
    Happy = 113,            // Content
    Neutral = 114,          // Uneasy
    Concerned = 115,        // Restless
    Angry = 116,            // Angry
    Hostile = 117           // War
};

// ============================================================================
// Nation Flags - Map View (118-121, 130)
// Small flags shown on colonies/units on the main map
// ============================================================================
enum class Flag : int {
    England = 118,          // Red - English colonies
    France = 119,           // Blue - French colonies
    Spain = 120,            // Yellow - Spanish colonies
    Netherlands = 121,      // Orange - Dutch colonies
    America = 130           // American flag (independent)
};

// ============================================================================
// Spacer indices (not used, listed for documentation)
// ============================================================================
// Index 4, 70, 71, 72, 78, 79, 80 are 1x1 pixel spacers

// ============================================================================
// Helper Functions
// ============================================================================

/**
 * Convert any Icons enum to its underlying int value.
 */
template<typename E>
constexpr int toInt(E e) {
    return static_cast<int>(e);
}

/**
 * Get cargo icon from CargoType index (0-15).
 * @param cargoType CargoType enum value (0-15)
 * @param disabled If true, returns the disabled/boycotted version
 * @return Sprite index in ICONS.SS
 */
inline constexpr int getCargoIcon(int cargoType, bool disabled = false) {
    if (cargoType < 0 || cargoType > 15) return -1;
    return disabled ? (toInt(CargoDisabled::Food) + cargoType) 
                    : (toInt(Cargo::Food) + cargoType);
}

/**
 * Get profession icon from profession index (0-26, matching @JOB order).
 * @param professionIndex Index in the professions vector
 * @return Sprite index in ICONS.SS, or -1 if invalid
 */
inline constexpr int getProfessionIcon(int professionIndex) {
    if (professionIndex < 0 || professionIndex > 26) return -1;
    return toInt(Unit::ExpertFarmer) + professionIndex;
}

/**
 * Get colony flag icon for a nation.
 * @param nationIndex Nation index (0=England, 1=France, 2=Spain, 3=Netherlands)
 * @param independent If true, returns American flag (only valid after independence)
 * @return Sprite index in ICONS.SS
 */
inline constexpr int getColonyFlag(int nationIndex, bool independent = false) {
    if (independent) return toInt(Flag::America);
    if (nationIndex < 0 || nationIndex > 3) return -1;
    return toInt(Flag::England) + nationIndex;
}

/**
 * Get Indian village icon based on civilization level.
 * @param civLevel Civilization level (0=Semi-nomadic, 1=Agrarian, 2=Advanced, 3=Civilized)
 * @return Sprite index in ICONS.SS
 */
inline constexpr int getVillageIcon(int civLevel) {
    switch (civLevel) {
        case 0: return toInt(Village::Tipi);
        case 1: return toInt(Village::House);
        case 2: return toInt(Village::Aztec);
        case 3: return toInt(Village::Inca);
        default: return toInt(Village::Tipi);
    }
}

/**
 * Get colony icon based on fortification level.
 * @param fortLevel Fortification level (0=none, 1=stockade, 2=fort, 3=fortress)
 * @return Sprite index in ICONS.SS
 */
inline constexpr int getColonyIcon(int fortLevel) {
    switch (fortLevel) {
        case 0: return toInt(Colony::Basic);
        case 1: return toInt(Colony::Stockade);
        case 2: return toInt(Colony::Fort);
        case 3: return toInt(Colony::Fortress);
        default: return toInt(Colony::Basic);
    }
}

/**
 * Get Indian face icon based on attitude.
 * @param attitude Attitude value (0=Content, 1=Uneasy, 2=Restless, 3=Angry, 4=War)
 * @return Sprite index in ICONS.SS
 */
inline constexpr int getIndianFaceIcon(int attitude) {
    switch (attitude) {
        case 0: return toInt(IndianFace::Happy);
        case 1: return toInt(IndianFace::Neutral);
        case 2: return toInt(IndianFace::Concerned);
        case 3: return toInt(IndianFace::Angry);
        case 4: return toInt(IndianFace::Hostile);
        default: return toInt(IndianFace::Neutral);
    }
}

/**
 * Get unit map icon index from the iconIndex field in NAMES.TXT @UNIT.
 * 
 * IMPORTANT: The iconIndex values in NAMES.TXT are 1-based!
 * To get the actual ICONS.SS sprite index, subtract 1.
 * 
 * @param iconIndex The iconIndex value from NAMES.TXT @UNIT entry
 * @return Sprite index in ICONS.SS (0-based)
 */
inline constexpr int getUnitIcon(int iconIndex) {
    return iconIndex - 1;  // NAMES.TXT uses 1-based indices
}

} // namespace Icons

} // namespace Colonize
