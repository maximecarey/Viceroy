#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <array>
#include <optional>

namespace Colonize {

// ============================================================================
// Forward Declarations and Constants
// ============================================================================

// Map dimensions (visible 56x70 + border = 58x72)
constexpr int MAP_WIDTH = 58;
constexpr int MAP_HEIGHT = 72;
constexpr int MAP_VISIBLE_WIDTH = 56;
constexpr int MAP_VISIBLE_HEIGHT = 70;
constexpr int MAP_SIZE = MAP_WIDTH * MAP_HEIGHT;

// Maximum counts
constexpr int MAX_UNITS = 300;
constexpr int MAX_COLONIES = 100;
constexpr int MAX_TRIBES = 100;
constexpr int MAX_TRADE_ROUTES = 12;
constexpr uint16_t TRADE_ROUTE_DEST_EUROPE = 999; // 0x03E7
constexpr uint16_t CUSTOM_HOUSE_DEFAULT_MASK = 0x1ED6; // Sugar, Tobacco, Cotton, Furs, Ore, Silver, Rum, Cigars, Cloth, Coats
constexpr int NUM_NATIONS = 4;
constexpr int NUM_INDIAN_NATIONS = 8;
constexpr int NUM_FOUNDING_FATHERS = 25;
constexpr int NUM_CARGO_TYPES = 16;

/**
 * Symbolic IDs for all 25 Founding Fathers as sequenced in SaveGameHeader::foundingFather[25]
 * and NAMES.TXT @FATHERS.
 */
enum class FoundingFatherId : uint8_t {
    // Trade / Economic (0..4)
    AdamSmith = 0,
    JakobFugger = 1,
    PeterMinuit = 2,
    PeterStuyvesant = 3,
    JanDeWitt = 4,

    // Exploration (5..9)
    FerdinandMagellan = 5,
    FranciscoCoronado = 6,
    HernandoDeSoto = 7,
    HenryHudson = 8,
    SieurDeLaSalle = 9,

    // Military (10..14)
    HernanCortes = 10,
    GeorgeWashington = 11,
    PaulRevere = 12,
    FrancisDrake = 13,
    JohnPaulJones = 14,

    // Political (15..19)
    ThomasJefferson = 15,
    Pocahontas = 16,
    ThomasPaine = 17,
    SimonBolivar = 18,
    BenjaminFranklin = 19,

    // Religious (20..24)
    WilliamBrewster = 20,
    WilliamPenn = 21,
    JeanDeBrebeuf = 22,
    JuanDeSepulveda = 23,
    BartolomeDeLasCasas = 24
};

// ============================================================================
// Enumerations
// ============================================================================

/**
 * Difficulty levels.
 */
enum class Difficulty : uint8_t {
    Discoverer = 0,
    Explorer = 1,
    Conquistador = 2,
    Governor = 3,
    Viceroy = 4
};

/**
 * Nation identifiers for European powers.
 */
enum class Nation : uint8_t {
    English = 0,
    French = 1,
    Spanish = 2,
    Dutch = 3
};

/**
 * Indian nation identifiers.
 */
enum class IndianNation : uint8_t {
    Inca = 0,
    Aztec = 1,
    Arawak = 2,
    Iroquois = 3,
    Cherokee = 4,
    Apache = 5,
    Sioux = 6,
    Tupi = 7
};

/**
 * Player control type.
 */
enum class PlayerControl : uint8_t {
    Human = 0,
    AI = 1,
    Withdrawn = 2
};

/**
 * Indian relation status.
 */
enum class IndianRelation : uint8_t {
    NotMet = 0x00,
    War = 0x20,
    Peace = 0x60
};

/**
 * Unit types.
 */
enum class UnitType : uint8_t {
    Colonist = 0,
    Soldier = 1,
    Pioneer = 2,
    Missionary = 3,
    Dragoon = 4,
    Scout = 5,
    ToryRegular = 6,
    ContinentalCavalry = 7,
    ToryCavalry = 8,
    ContinentalArmy = 9,
    Treasure = 10,
    Artillery = 11,
    WagonTrain = 12,
    Caravel = 13,
    Merchantman = 14,
    Galleon = 15,
    Privateer = 16,
    Frigate = 17,
    ManOWar = 18,
    Brave = 19,
    ArmedBrave = 20,
    MountedBrave = 21,
    MountedWarrior = 22
};

/**
 * Profession types.
 */
enum class Profession : uint8_t {
    ExpertFarmer = 0,
    MasterSugarPlanter = 1,
    MasterTobaccoPlanter = 2,
    MasterCottonPlanter = 3,
    ExpertFurTrapper = 4,
    ExpertLumberjack = 5,
    ExpertOreMiner = 6,
    ExpertSilverMiner = 7,
    ExpertFisherman = 8,
    MasterDistiller = 9,
    MasterTobacconist = 10,
    MasterWeaver = 11,
    MasterFurTrader = 12,
    MasterCarpenter = 13,
    MasterBlacksmith = 14,
    MasterGunsmith = 15,
    FirebrandPreacher = 16,
    ElderStatesman = 17,
    Student = 18,
    FreeColonist = 19,
    HardyPioneer = 20,
    VeteranSoldier = 21,
    JesuitMissionary = 22,
    SeasonsedScout = 23,
    VeteranDragoon = 24,
    ServantPettyNobility = 25,  // "Servant" / Petty Criminal -> "Indentured Servant"
    IndenturedServant = 25,
    PettyCriminal = 26,
    IndianConvert = 27,
    // Additional professions
    Count = 28
};

/**
 * Cargo types.
 */
enum class CargoType : uint8_t {
    Food = 0,
    Sugar = 1,
    Tobacco = 2,
    Cotton = 3,
    Furs = 4,
    Lumber = 5,
    Ore = 6,
    Silver = 7,
    Horses = 8,
    Rum = 9,
    Cigars = 10,
    Cloth = 11,
    Coats = 12,
    TradeGoods = 13,
    Tools = 14,
    Muskets = 15
};

/**
 * Unit orders.
 */
enum class UnitOrder : uint8_t {
    None = 0,
    Sentry = 1,
    TradeRoute = 2,
    Plow = 9
};

/**
 * Terrain tile types.
 */
enum class TerrainTile : uint8_t {
    Tundra = 0,
    Desert = 1,
    Plains = 2,
    Prairie = 3,
    Grassland = 4,
    Savannah = 5,
    Marsh = 6,
    Swamp = 7,
    // Water types start at 9 (tile + 9 when water flag is set)
    Arctic = 9,      // Actually ocean with arctic terrain
    Ocean = 10,
    SeaLane = 11
};

// ============================================================================
// Packed Structures (matching binary format)
// ============================================================================

#pragma pack(push, 1)

/**
 * Colony report options bitfield.
 */
struct ColonyReportOptions {
    uint16_t labelsOnCargoAndTerrain : 1;
    uint16_t labelsOnBuildings : 1;
    uint16_t reportNewCargosAvailable : 1;
    uint16_t reportInefficientGovernment : 1;
    uint16_t reportToolsNeededForProduction : 1;
    uint16_t reportRawMaterialsShortages : 1;
    uint16_t reportFoodShortages : 1;
    uint16_t reportWhenColonistsTrained : 1;
    uint16_t reportSonsOfLibertyMembership : 1;
    uint16_t reportRebelMajorities : 1;
    uint16_t unused : 6;
};

/**
 * Game options bitfield.
 */
struct GameOptions {
    uint16_t unknown7 : 7;
    uint16_t tutorialHints : 1;
    uint16_t waterColorCycling : 1;       // Inverted in DOS (VICEROY.EXE:0x22f1b/0x22fb6/0x75a00): 0 = enabled, 1 = disabled
    uint16_t combatAnalysis : 1;
    uint16_t autosave : 1;
    uint16_t endOfTurn : 1;
    uint16_t fastPieceSlide : 1;
    uint16_t cheat : 1;
    uint16_t showForeignMoves : 1;
    uint16_t showIndianMoves : 1;
};

/**
 * Woodcut event flags.
 */
struct EventFlags {
    uint16_t discoveryOfTheNewWorld : 1;
    uint16_t buildingAColony : 1;
    uint16_t meetingTheNatives : 1;
    uint16_t theAztecEmpire : 1;
    uint16_t theIncaNation : 1;
    uint16_t discoveryOfThePacificOcean : 1;
    uint16_t enteringIndianVillage : 1;
    uint16_t theFountainOfYouth : 1;
    uint16_t cargoFromTheNewWorld : 1;
    uint16_t meetingFellowEuropeans : 1;
    uint16_t colonyBurning : 1;
    uint16_t colonyDestroyed : 1;
    uint16_t indianRaid : 1;
    uint16_t woodcut14 : 1;
    uint16_t woodcut15 : 1;
    uint16_t woodcut16 : 1;
};

/**
 * Tutorial hint flags (group 1).
 */
struct TutorialFlags1 {
    uint8_t nr13 : 1;
    uint8_t nr14 : 1;
    uint8_t unk3 : 1;
    uint8_t nr15 : 1;
    uint8_t nr16 : 1;
    uint8_t nr17 : 1;
    uint8_t unk7 : 1;
    uint8_t nr19 : 1;
};

/**
 * Tutorial hint flags (group 2) and sound options.
 */
struct TutorialFlags2 {
    uint8_t howToWin : 1;
    uint8_t backgroundMusic : 1;
    uint8_t eventMusic : 1;
    uint8_t soundEffects : 1;
    uint8_t nr1 : 1;
    uint8_t nr2 : 1;
    uint8_t nr3 : 1;
    uint8_t nr4 : 1;
};

/**
 * Tutorial hint flags (group 3).
 */
struct TutorialFlags3 {
    uint8_t nr5 : 1;
    uint8_t nr6 : 1;
    uint8_t nr7 : 1;
    uint8_t nr8 : 1;
    uint8_t nr9 : 1;
    uint8_t nr10 : 1;
    uint8_t nr11 : 1;
    uint8_t nr12 : 1;
};

/**
 * Savegame header section (158 bytes).
 */
struct SaveGameHeader {
    char signature[9];                // "COLONIZE\0"
    uint8_t unk0[3];
    uint16_t mapSizeX;
    uint16_t mapSizeY;
    TutorialFlags1 tut1;
    uint8_t unk1[1];
    GameOptions gameOptions;
    ColonyReportOptions colonyReportOptions;
    TutorialFlags2 tut2;
    TutorialFlags3 tut3;
    int16_t numbers00;
    uint16_t year;
    uint16_t autumn;                  // Boolean: true if autumn
    uint16_t turn;
    int16_t numbers01;
    uint16_t activeUnit;
    int16_t numbers02[3];
    uint16_t tribeCount;
    uint16_t unitCount;
    uint16_t colonyCount;
    uint16_t tradeRouteCount;
    int16_t numbers03[2];
    uint8_t difficulty;               // Difficulty enum
    int16_t numbers04;
    int8_t foundingFather[NUM_FOUNDING_FATHERS];  // Nation that has each father (-1 = none)
    uint16_t numbers05[3];
    int16_t nationRelation[NUM_NATIONS];
    int16_t numbers06[5];
    uint16_t expeditionaryForce[4];   // Regulars, Cavalry, Man-O-War, Artillery
    uint16_t numbers07[4];            // Backup force after bell production
    uint16_t countdown[16];
    EventFlags events;
    uint8_t unkb[2];
};
static_assert(sizeof(SaveGameHeader) == 158, "SaveGameHeader must be 158 bytes");

/**
 * Player data (52 bytes).
 */
struct PlayerData {
    char name[24];
    char country[24];
    uint8_t unk00;
    uint8_t control;                  // PlayerControl enum
    uint8_t foundedColonies;          // Used to pick next colony name
    uint8_t diplomacy;
};
static_assert(sizeof(PlayerData) == 52, "PlayerData must be 52 bytes");

/**
 * "Other" section (24 bytes).
 */
struct OtherData {
    uint8_t unknown[24];
};
static_assert(sizeof(OtherData) == 24, "OtherData must be 24 bytes");

/**
 * Building flags for a colony.
 */
struct BuildingFlags {
    uint32_t stockade : 3;
    uint32_t armory : 3;
    uint32_t docks : 3;
    uint32_t townHall : 3;
    uint32_t schoolhouse : 3;
    uint32_t warehouse : 2;
    uint32_t stables : 1;
    uint32_t customHouse : 1;
    uint32_t printingPress : 2;
    uint32_t weaversHouse : 3;
    uint32_t tobacconistsHouse : 3;
    uint32_t rumDistillersHouse : 3;
    uint32_t capitol : 2;
    
    uint16_t furTradersHouse : 3;
    uint16_t carpentersShop : 2;
    uint16_t church : 2;
    uint16_t blacksmithsHouse : 3;
    uint16_t unused : 6;
};

/**
 * Custom house export settings.
 */
struct CustomHouseFlags {
    uint16_t food : 1;
    uint16_t sugar : 1;
    uint16_t tobacco : 1;
    uint16_t cotton : 1;
    uint16_t furs : 1;
    uint16_t lumber : 1;
    uint16_t ore : 1;
    uint16_t silver : 1;
    uint16_t horses : 1;
    uint16_t rum : 1;
    uint16_t cigars : 1;
    uint16_t cloth : 1;
    uint16_t coats : 1;
    uint16_t tradeGoods : 1;
    uint16_t tools : 1;
    uint16_t muskets : 1;
};

/**
 * Colony data (202 bytes).
 */
struct ColonyData {
    uint8_t x, y;
    char name[24];
    uint8_t nation;
    uint8_t unk0[4];
    uint8_t population;
    uint8_t occupation[32];           // Current job of each colonist
    uint8_t profession[32];           // Innate profession of each colonist
    uint8_t unk6[16];
    int8_t tiles[8];                  // Index to citizen working each tile
    uint8_t unk8[12];
    BuildingFlags buildings;
    CustomHouseFlags customHouse;
    uint8_t unka[6];
    uint16_t hammers;
    uint8_t buildingInProduction;     // 255 = nothing
    uint8_t unkb[5];
    int16_t stock[16];                // Cargo stockpiles
    uint8_t unkd[8];
    uint32_t rebelDividend;
    uint32_t rebelDivisor;
};
static_assert(sizeof(ColonyData) == 202, "ColonyData must be 202 bytes");

/**
 * Transport chain for units in ships/wagons.
 */
struct TransportChain {
    int16_t nextUnitIdx = -1;
    int16_t prevUnitIdx = -1;
};

/**
 * Transatlantic voyage and European location states.
 * Encoded in unit coordinates (x == y == 228 + 4 * state + nation).
 */
enum class EuropeTransitState : uint8_t {
    ExpectedSoonInAmerica = 0,   // x = 228 + nation (-28 + n): 1 turn from America ("Bound For <New World>")
    BoundForAmerica = 1,         // x = 232 + nation (-24 + n): 2+ turns from America ("Bound For <New World>")
    InEurope = 2,                // x = 236 + nation (-20 + n): In European Home Port (ships = Harbor, non-naval = Docks)
    InPort = 2,                  // Alias for InEurope (ships docked in European harbor basin)
    Docks = 2,                   // Alias for InEurope (non-naval units waiting on European docks)
    ExpectedSoonInEurope = 3,    // x = 240 + nation (-16 + n): 1 turn from Europe ("Expected Soon")
    BoundForEurope = 4,          // x = 244 + nation (-12 + n): 2+ turns from Europe ("Expected Soon")
    None = 255
};

/**
 * Unit data (28 bytes).
 */
struct UnitData {
    uint8_t x, y;
    uint8_t type;                     // UnitType enum
    uint8_t owner : 4;                // Nation or Indian nation
    uint8_t unk04 : 4;
    uint8_t unk05;                    // Bit 7 (0x80): Damaged flag; Bits 4-6: Transit turns counter; Bits 0-3: flags
    uint8_t moves;                    // Accumulated moves
    uint8_t unk06;
    uint8_t unk07;
    uint8_t order;                    // UnitOrder enum
    uint8_t unk08[3];
    uint8_t holdsOccupied;            // Number of cargo holds used (0-6)
    uint8_t cargoItem0 : 4;
    uint8_t cargoItem1 : 4;
    uint8_t cargoItem2 : 4;
    uint8_t cargoItem3 : 4;
    uint8_t cargoItem4 : 4;
    uint8_t cargoItem5 : 4;
    uint8_t cargoHold[6];             // Amount in each hold
    uint8_t turnsWorked;
    uint8_t profession;               // Profession enum (or treasure amount * 100)
    TransportChain transportChain;

    bool isDamaged() const { return (unk05 & 0x80) != 0; }
    void setDamaged(bool damaged) {
        if (damaged) {
            unk05 |= 0x80;
        } else {
            unk05 &= ~0x80;
        }
    }

    bool isInEuropeOrTransit() const { return x >= 228; }

    EuropeTransitState getEuropeTransitState() const {
        if (x < 228) return EuropeTransitState::None;
        int s = (x - 228) / 4;
        if (s >= 0 && s <= 4) return static_cast<EuropeTransitState>(s);
        return EuropeTransitState::None;
    }

    void setEuropeTransitState(EuropeTransitState state, uint8_t nation) {
        if (state == EuropeTransitState::None) return;
        uint8_t coord = static_cast<uint8_t>(228 + static_cast<uint8_t>(state) * 4 + (nation & 3));
        x = coord;
        y = coord;
    }

    int getTransitTurns() const {
        return (unk05 >> 4) & 0x07;
    }

    void setTransitTurns(int turns) {
        unk05 = static_cast<uint8_t>((unk05 & 0x8F) | ((turns & 0x07) << 4));
    }

    uint8_t getCargoItem(int slot) const {
        switch (slot) {
            case 0: return cargoItem0;
            case 1: return cargoItem1;
            case 2: return cargoItem2;
            case 3: return cargoItem3;
            case 4: return cargoItem4;
            case 5: return cargoItem5;
            default: return 0;
        }
    }

    void setCargoItem(int slot, uint8_t item) {
        switch (slot) {
            case 0: cargoItem0 = item & 0x0F; break;
            case 1: cargoItem1 = item & 0x0F; break;
            case 2: cargoItem2 = item & 0x0F; break;
            case 3: cargoItem3 = item & 0x0F; break;
            case 4: cargoItem4 = item & 0x0F; break;
            case 5: cargoItem5 = item & 0x0F; break;
        }
    }

    uint8_t getGotoX() const { return unk08[0]; }
    uint8_t getGotoY() const { return unk08[1]; }
    void setGotoTarget(uint8_t gx, uint8_t gy) {
        unk08[0] = gx;
        unk08[1] = gy;
    }

    uint8_t getTradeRouteIndex() const { return profession & 0x0F; }
    void setTradeRouteIndex(uint8_t routeIdx) {
        profession = static_cast<uint8_t>((profession & 0xF0) | (routeIdx & 0x0F));
    }
    uint8_t getTradeRouteStopIndex() const { return (profession >> 4) & 0x0F; }
    void setTradeRouteStopIndex(uint8_t stopIdx) {
        profession = static_cast<uint8_t>((profession & 0x0F) | ((stopIdx & 0x0F) << 4));
    }
};
static_assert(sizeof(UnitData) == 28, "UnitData must be 28 bytes");

/**
 * Trade statistics for one nation.
 */
struct TradeData {
    uint8_t euroPrice[16];            // European prices
    int16_t nr[16];
    int32_t gold[16];
    int32_t tons[16];
    int32_t tons2[16];
};

/**
 * Nation data (316 bytes).
 */
struct NationData {
    uint8_t unk0;
    uint8_t taxRate;
    uint8_t recruit[3];               // 3 colonists available for recruitment
    uint8_t unk1;
    uint8_t recruitCount;             // Penalty: 120 + (count * 20), max 180
    uint8_t unk2[5];
    uint16_t libertyBellsTotal;
    uint16_t libertyBellsLastTurn;
    uint8_t unk3[2];
    int16_t nextFoundingFather;       // -1 if none
    uint16_t foundingFatherCount;
    uint16_t ffcHigh;                 // Suspect 32-bit founding_father_count
    uint8_t villagesBurned;
    uint8_t unk4[5];
    uint16_t artilleryCount;          // Penalty: 500 + (count * 100)
    uint16_t boycottBitmap;           // Bit flags for boycotted goods
    uint8_t unk5[8];
    uint32_t gold;
    uint16_t crosses;
    int16_t unk6_0;                   // offset 48..49
    uint8_t lastSeaLaneX;             // offset 50: last High Seas departure X (VICEROY.EXE [bx-0x7820])
    uint8_t lastSeaLaneY;             // offset 51: last High Seas departure Y (VICEROY.EXE [bx-0x781f])
    uint8_t unk6_tail[4];             // offset 52..55
    uint8_t indianRelation[8];        // IndianRelation enum for each tribe
    uint8_t unk7[12];
    TradeData trade;
};
static_assert(sizeof(NationData) == 316, "NationData must be 316 bytes");

/**
 * Tribe state flags.
 */
struct TribeState {
    uint8_t artillery : 1;            // Artillery has been nearby
    uint8_t learned : 1;              // Visited and learned skill
    uint8_t capital : 1;              // Is tribal capital
    uint8_t scouted : 1;              // Visited by scout
    uint8_t unk5 : 1;
    uint8_t unk6 : 1;
    uint8_t unk7 : 1;
    uint8_t unk8 : 1;
};

/**
 * Indian tribe/village data (18 bytes).
 */
struct TribeData {
    uint8_t x, y;
    uint8_t nation;                   // IndianNation enum
    TribeState state;
    uint8_t population;
    int8_t mission;                   // -1 if none, 0-3 = nation index
    uint8_t unk1;
    int8_t flag0;
    int8_t lastCargoBought;           // -1 if none
    int8_t lastCargoSold;             // -1 if none
    uint8_t panic;
    uint8_t unk2[6];
    uint8_t populationLoss;           // Due to attacks this turn
};
static_assert(sizeof(TribeData) == 18, "TribeData must be 18 bytes");

/**
 * Meeting status with European nations.
 */
struct MeetingStatus {
    uint8_t met;
};

/**
 * Aggression level.
 */
struct AggressionLevel {
    uint8_t aggr;
    uint8_t aggrHigh;
};

/**
 * Indian relations data with one Indian nation (variable size, but consistent per nation).
 */
struct IndianRelationsData {
    uint8_t unk0;
    uint8_t unk1;
    uint8_t level;                    // Civilization level
    uint8_t unk2[4];
    uint8_t armedBraves;              // +2 per 100 muskets sold
    uint8_t horseHerds;
    uint8_t unk3[5];
    int16_t stock[16];                // Trading stock (can be negative)
    uint8_t unk4[12];
    MeetingStatus meeting[4];         // Meeting status with each European nation
    uint8_t unk5[8];
    AggressionLevel aggr[4];          // Aggression toward each European nation
};

/**
 * Stuff section (727 bytes).
 */
struct StuffData {
    uint8_t unk15[15];
    uint16_t counterDecreasingOnNewColony;
    uint16_t unkShort;
    uint16_t counterIncreasingOnNewColony;
    uint8_t unkBig[696];
    uint16_t x;                       // Active unit X
    uint16_t y;                       // Active unit Y
    uint8_t zoomLevel;                // 0=15x12, 1=30x24, 2=60x48, 3=120x96
    uint8_t unk7;
    uint16_t viewportX;
    uint16_t viewportY;
};
static_assert(sizeof(StuffData) == 727, "StuffData must be 727 bytes");

/**
 * Map tile data.
 */
union MapTile {
    struct {
        uint8_t tile : 3;
        uint8_t forest : 1;
        uint8_t water : 1;
        uint8_t phys : 3;
    };
    uint8_t full;
};

/**
 * Map data (58 * 72 * 4 = 16704 bytes).
 */
struct MapData {
    MapTile layer[4][MAP_SIZE];       // 4 layers of map data
};
static_assert(sizeof(MapData) == MAP_WIDTH * MAP_HEIGHT * 4, "MapData must be 16704 bytes");

/**
 * Tail section (614 bytes).
 * Located immediately after MapData (16,704 bytes) and before optional TradeRouteData.
 * In original MS-DOS VICEROY.EXE, loaded into DGROUP at 0x8AC6..0x8D2B.
 */
struct TailData {
    uint8_t mapTileBitmask[522];             // 0x000..0x209: Global 58x72 map tile bitmask (4176 bits, 1 bit per tile)
    uint8_t reservedPadding[19];            // 0x20A..0x21C: Reserved / alignment padding (all zeroes)
    uint8_t sessionCounters[9];             // 0x21D..0x225: Exploration and game session state counters
    uint16_t tribeTrackers[12];             // 0x226..0x23D: Native relations, treaty status, and alarm trackers
    uint16_t commodityTradeAccumulators[15]; // 0x23E..0x25B: European trade volume / market price drift accumulators
    uint8_t engineFlags[4];                 // 0x25C..0x25F: Engine state and rules configuration flags
    uint32_t seedBase;                      // 0x260..0x263: Master PRNG seed for procedural colony building lot layout
    uint8_t mapFeatureSeed;                 // 0x264: Natural resource (low nibble) and Lost City Rumor (high nibble) seed
    uint8_t checksum;                       // 0x265: Trailing checksum / state byte

    // Convenience accessors
    uint8_t getPrimeResourceOffset() const {
        return (mapFeatureSeed != 0) ? (mapFeatureSeed & 0x0F) : (mapTileBitmask[0x6C] & 0x0F);
    }
    uint8_t getLostCityRumorOffset() const {
        return (mapFeatureSeed != 0) ? ((mapFeatureSeed >> 4) & 0x0F) : ((mapTileBitmask[0x6C] >> 4) & 0x0F);
    }
    uint8_t getMapFeatureSeed() const {
        return (mapFeatureSeed != 0) ? mapFeatureSeed : mapTileBitmask[0x6C];
    }
    uint8_t getRawByte(size_t index) const {
        return (index < 614) ? reinterpret_cast<const uint8_t*>(this)[index] : 0;
    }
    uint8_t operator[](size_t index) const {
        return getRawByte(index);
    }
};
static_assert(sizeof(TailData) == 614, "TailData must be 614 bytes");
static_assert(offsetof(TailData, mapTileBitmask) == 0x000, "mapTileBitmask offset must be 0x000");
static_assert(offsetof(TailData, reservedPadding) == 0x20A, "reservedPadding offset must be 0x20A");
static_assert(offsetof(TailData, sessionCounters) == 0x21D, "sessionCounters offset must be 0x21D");
static_assert(offsetof(TailData, tribeTrackers) == 0x226, "tribeTrackers offset must be 0x226");
static_assert(offsetof(TailData, commodityTradeAccumulators) == 0x23E, "commodityTradeAccumulators offset must be 0x23E");
static_assert(offsetof(TailData, engineFlags) == 0x25C, "engineFlags offset must be 0x25C");
static_assert(offsetof(TailData, seedBase) == 0x260, "seedBase offset must be 0x260");
static_assert(offsetof(TailData, mapFeatureSeed) == 0x264, "mapFeatureSeed offset must be 0x264");
static_assert(offsetof(TailData, checksum) == 0x265, "checksum offset must be 0x265");

/**
 * Trade route cargo selection (3 bytes for 6 items, 4 bits each).
 */
struct TradeRouteCargo {
    uint8_t item0 : 4;
    uint8_t item1 : 4;
    uint8_t item2 : 4;
    uint8_t item3 : 4;
    uint8_t item4 : 4;
    uint8_t item5 : 4;

    uint8_t getItem(int slot) const {
        switch (slot) {
            case 0: return item0;
            case 1: return item1;
            case 2: return item2;
            case 3: return item3;
            case 4: return item4;
            case 5: return item5;
            default: return 0;
        }
    }

    void setItem(int slot, uint8_t cargo) {
        uint8_t v = cargo & 0x0F;
        switch (slot) {
            case 0: item0 = v; break;
            case 1: item1 = v; break;
            case 2: item2 = v; break;
            case 3: item3 = v; break;
            case 4: item4 = v; break;
            case 5: item5 = v; break;
            default: break;
        }
    }
};

/**
 * Trade route entry (destination and what to load/unload).
 * Size: 2 + 1 + 6 + 1 = 10 bytes per entry
 */
struct TradeRouteEntry {
    uint16_t destination;             // Colony index or TRADE_ROUTE_DEST_EUROPE (999)
    uint8_t unloadingSize : 4;
    uint8_t loadingSize : 4;
    TradeRouteCargo cargo[2];         // 0 for loading, 1 for unloading
    uint8_t padding;

    uint8_t getLoadCargo(int slot) const { return cargo[0].getItem(slot); }
    void setLoadCargo(int slot, uint8_t c) { cargo[0].setItem(slot, c); }
    uint8_t getUnloadCargo(int slot) const { return cargo[1].getItem(slot); }
    void setUnloadCargo(int slot, uint8_t c) { cargo[1].setItem(slot, c); }
};

/**
 * Trade route data (74 bytes).
 * Size: 32 + 1 + 1 + (4 * 10) = 74 bytes
 */
struct TradeRouteData {
    char name[32];
    uint8_t type;                     // 0 = land, 1 = sea
    uint8_t entries;                  // Number of stops
    TradeRouteEntry entry[4];         // Up to 4 stops
};
static_assert(sizeof(TradeRouteData) == 74, "TradeRouteData must be 74 bytes");

#pragma pack(pop)

// ============================================================================
// High-Level SaveGame Class
// ============================================================================

/**
 * Represents a complete Colonization savegame.
 */
class SaveGame {
public:
    SaveGame() = default;
    
    /**
     * Load a savegame from a file.
     * @param path Path to the .SAV file.
     * @return True if loading succeeded.
     */
    bool load(const std::string& path);
    
    /**
     * Save the savegame to a file.
     * @param path Path to the .SAV file.
     * @return True if saving succeeded.
     */
    bool save(const std::string& path) const;
    
    /**
     * Check if this is a valid savegame.
     */
    bool isValid() const;
    
    // Header access
    const SaveGameHeader& getHeader() const { return header_; }
    void setHeader(const SaveGameHeader& header) { header_ = header; }
    
    // Player access
    const std::array<PlayerData, NUM_NATIONS>& getPlayers() const { return players_; }
    void setPlayers(const std::array<PlayerData, NUM_NATIONS>& players) { players_ = players; }
    const PlayerData& getPlayer(int index) const { return players_[index]; }
    PlayerData& getPlayer(int index) { return players_[index]; }
    
    // Other section
    const OtherData& getOther() const { return other_; }
    void setOther(const OtherData& other) { other_ = other; }
    
    // Colony access
    const std::vector<ColonyData>& getColonies() const { return colonies_; }
    void setColonies(const std::vector<ColonyData>& colonies) { colonies_ = colonies; }
    
    // Unit access
    const std::vector<UnitData>& getUnits() const { return units_; }
    void setUnits(const std::vector<UnitData>& units) { units_ = units; }
    
    // Nation access
    const std::array<NationData, NUM_NATIONS>& getNations() const { return nations_; }
    void setNations(const std::array<NationData, NUM_NATIONS>& nations) { nations_ = nations; }
    
    // Tribe access
    const std::vector<TribeData>& getTribes() const { return tribes_; }
    void setTribes(const std::vector<TribeData>& tribes) { tribes_ = tribes; }
    
    // Indian relations access
    const std::array<IndianRelationsData, NUM_INDIAN_NATIONS>& getIndianRelations() const { return indianRelations_; }
    void setIndianRelations(const std::array<IndianRelationsData, NUM_INDIAN_NATIONS>& indianRelations) { indianRelations_ = indianRelations; }
    
    // Stuff section access
    const StuffData& getStuff() const { return stuff_; }
    void setStuff(const StuffData& stuff) { stuff_ = stuff; }
    
    // Map access
    const MapData& getMap() const { return map_; }
    void setMap(const MapData& map) { map_ = map; }
    
    // Tail section access
    const TailData& getTail() const { return tail_; }
    void setTail(const TailData& tail) { tail_ = tail; }
    
    // Trade routes access
    const std::array<TradeRouteData, MAX_TRADE_ROUTES>& getTradeRoutes() const { return tradeRoutes_; }
    void setTradeRoutes(const std::array<TradeRouteData, MAX_TRADE_ROUTES>& tradeRoutes) { tradeRoutes_ = tradeRoutes; }
    
    // Convenience methods
    int getYear() const { return header_.year; }
    bool isAutumn() const { return header_.autumn != 0; }
    int getTurn() const { return header_.turn; }
    Difficulty getDifficulty() const { return static_cast<Difficulty>(header_.difficulty); }
    
    /**
     * Find the human player's nation index.
     * @return Nation index (0-3) or -1 if none.
     */
    int findHumanPlayer() const;
    
    /**
     * Get a colony by index.
     */
    const ColonyData* getColony(int index) const;
    ColonyData* getColony(int index);
    
    /**
     * Get a unit by index.
     */
    const UnitData* getUnit(int index) const;
    UnitData* getUnit(int index);
    
    /**
     * Get map tile at coordinates.
     * @param layer Map layer (0-3)
     * @param x X coordinate
     * @param y Y coordinate
     */
    MapTile getTile(int layer, int x, int y) const;
    void setTile(int layer, int x, int y, MapTile tile);
    
private:
    SaveGameHeader header_{};
    std::array<PlayerData, NUM_NATIONS> players_{};
    OtherData other_{};
    std::vector<ColonyData> colonies_;
    std::vector<UnitData> units_;
    std::array<NationData, NUM_NATIONS> nations_{};
    std::vector<TribeData> tribes_;
    std::array<IndianRelationsData, NUM_INDIAN_NATIONS> indianRelations_{};
    StuffData stuff_{};
    MapData map_{};
    TailData tail_{};
    std::array<TradeRouteData, MAX_TRADE_ROUTES> tradeRoutes_{};
};

} // namespace Colonize
