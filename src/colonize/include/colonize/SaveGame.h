#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error "Colonize::SaveGame requires a little-endian target for packed binary serialization."
#endif

namespace Colonize {

// ============================================================================
// Forward Declarations and Constants
// ============================================================================

// Default classic MS-DOS map dimensions (visible 56x70 + border = 58x72;
// runtime MapData is dynamically sized within [MIN_MAP_*, MAX_MAP_*], with
// MAX_MAP_WIDTH = 227 reserved below Europe/High Seas sentinel X coordinates 228..247).
constexpr int MIN_MAP_WIDTH = 4;
constexpr int MIN_MAP_HEIGHT = 4;
constexpr int MAX_MAP_WIDTH = 227;
constexpr int MAX_MAP_HEIGHT = 255;
constexpr int MAX_VSV_MAP_WIDTH = 4096;
constexpr int MAX_VSV_MAP_HEIGHT = 4096;
constexpr int MAP_WIDTH = 58;
constexpr int MAP_HEIGHT = 72;
constexpr int MAP_VISIBLE_WIDTH = 56;
constexpr int MAP_VISIBLE_HEIGHT = 70;
constexpr int MAP_SIZE = MAP_WIDTH * MAP_HEIGHT;

// Maximum counts
constexpr int MAX_UNITS = 300;
constexpr int MAX_COLONIES = 100;
constexpr int MAX_EXTENDED_SAV_UNITS = 4096;
constexpr int MAX_EXTENDED_SAV_COLONIES = 127; // Fits int8_t homeSettlementIdx in .SAV
constexpr int MAX_VSV_UNITS = 16384;          // Fits int16_t TransportChain indices in .VSV
constexpr int MAX_VSV_COLONIES = 4096;        // Native .VSV colony cap (TRADE_ROUTE_DEST_EUROPE is 0xFFFF)
constexpr int MAX_TRIBES = 100;
constexpr int MAX_VSV_TRIBES = 1024;
constexpr int MAX_TRADE_ROUTES = 12;
constexpr uint16_t TRADE_ROUTE_DEST_EUROPE = 0xFFFF;     // Runtime & .VSV sentinel for Europe stop
constexpr uint16_t DOS_TRADE_ROUTE_DEST_EUROPE = 999;    // 0x03E7 in classic MS-DOS .SAV
constexpr size_t kDosColonyDataSize = 202;
constexpr size_t kDosUnitDataSize = 28;
constexpr size_t kDosNationDataSize = 316;
constexpr size_t kDosTribeDataSize = 18;
constexpr size_t kDosIndianRelationsDataSize = 78;
constexpr uint16_t CUSTOM_HOUSE_DEFAULT_MASK = 0x1ED6; // Sugar, Tobacco, Cotton, Furs, Ore, Silver, Rum, Cigars, Cloth, Coats
constexpr uint8_t kSaveEofMarker = 0x1A;
constexpr uint16_t kSaveVersionDos = 73; // 0x0049 in VICEROY.EXE DS:[0x080a]
constexpr char kSaveExtensionMagic[8] = {'V', 'C', 'R', 'Y', 'E', 'X', 'T', '\0'};
constexpr uint16_t kSaveExtensionVersion = 1;
constexpr char kVsvMagic[8] = {'V', 'C', 'R', 'Y', 'V', 'S', 'V', '\0'};
constexpr uint16_t kVsvVersion = 1;
constexpr uint16_t kVsvFlagClassicSavIncompatible = 0x0001;
constexpr uint8_t kPlayerFlagLostCity = 0x40;
constexpr uint8_t kPlayerFlagLandfall = 0x80;
constexpr uint8_t kColonyAiFlagEarlyGrowth = 0x80;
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
    SeasonedScout = 22,
    VeteranDragoon = 23,
    JesuitMissionary = 24,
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
    Plow = 8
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
static_assert(sizeof(ColonyReportOptions) == 2, "ColonyReportOptions must be 2 bytes");

/**
 * Game options bitfield.
 */
struct GameOptions {
    uint16_t revolutionActive : 1;        // Bit 0 (0x01): Revolution declared (DS:0x533a)
    uint16_t foreignIntervention : 1;     // Bit 1 (0x02): Foreign intervention triggered (DS:0x533a)
    uint16_t interventionConsidered : 1;  // Bit 2 (0x04): Intervention considered warning emitted (DS:0x533a)
    uint16_t dosRevFlag3 : 1;             // Bit 3 (0x08): DOS state flag
    uint16_t revolutionVictory : 1;       // Bit 4 (0x10): War of Independence won (DS:0x533a)
    uint16_t revolutionDefeat : 1;        // Bit 5 (0x20): War of Independence lost (DS:0x533a)
    uint16_t dosRevFlag6 : 1;             // Bit 6 (0x40): DOS state flag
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
static_assert(sizeof(GameOptions) == 2, "GameOptions must be 2 bytes");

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
static_assert(sizeof(EventFlags) == 2, "EventFlags must be 2 bytes");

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
static_assert(sizeof(TutorialFlags1) == 1, "TutorialFlags1 must be 1 byte");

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
static_assert(sizeof(TutorialFlags2) == 1, "TutorialFlags2 must be 1 byte");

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
static_assert(sizeof(TutorialFlags3) == 1, "TutorialFlags3 must be 1 byte");

/**
 * Savegame header section (158 bytes).
 */
struct SaveGameHeader {
    char signature[9];                // "COLONIZE\0"
    uint8_t eofMarker;                // DOS Ctrl-Z EOF marker (0x1A)
    uint16_t saveVersion;             // DOS save format version (73 / 0x0049)
    uint16_t mapSizeX;
    uint16_t mapSizeY;
    TutorialFlags1 tut1;
    uint8_t tut1Reserved;
    GameOptions gameOptions;
    ColonyReportOptions colonyReportOptions;
    TutorialFlags2 tut2;
    TutorialFlags3 tut3;
    int16_t isRandomMap;              // 0 = America map, 1 = generated random New World
    uint16_t year;
    uint16_t autumn;                  // Boolean: true if autumn
    uint16_t turn;
    int16_t viewMode;                 // 0 = Move Pieces, 1 = View Map cursor
    uint16_t activeUnit;
    int16_t currentNation;            // Active nation index (0..3)
    int16_t viewingNation;            // Fog/perspective viewing nation index (0..3)
    int16_t humanNation;              // Human player nation index (0..3)
    uint16_t tribeCount;
    uint16_t unitCount;
    uint16_t colonyCount;
    uint16_t tradeRouteCount;
    int16_t cheatMapRevealed;         // Reveal whole map cheat toggle
    int16_t cheatViewingNation;       // Override viewing nation (-1 = none)
    uint8_t difficulty;               // Difficulty enum
    uint8_t kingWifeOrIndepCentury;   // Pre-Rev: King's wife # (@KINGWIFE); Post-Rev: indepYear / 100
    uint8_t kingWarOrIndepYearMod100; // Pre-Rev: King's European war country (1..8); Post-Rev: indepYear % 100
    int8_t foundingFather[NUM_FOUNDING_FATHERS];  // Nation that has each father (-1 = none)
    uint16_t gameActive;              // Main loop active session flag
    uint16_t endOfTurnPending;        // End-of-turn confirmation state flag
    uint16_t humanTurnFlag;           // Human turn state flag
    int16_t nationRelation[NUM_NATIONS]; // DS:0x5380: -1=unmet/no audience, 0=combat war trigger, >0=turn+16 peace treaty reference
    int16_t rebelSentimentPercent;    // Nation-wide rebel sentiment % (@REBELUP / @REBELUP50)
    int16_t kingRefNation;            // Nation slot assigned to King's REF (-1 = none)
    int16_t interventionAllyNation;   // Foreign intervention ally nation (-1 = none)
    int16_t secondaryForeignNation;   // Secondary foreign diplomatic nation (-1 = none)
    int16_t rebelTierNotified;        // Highest notified rebelSentimentPercent / 10 tier
    uint16_t expeditionaryForce[4];   // Regulars, Cavalry, Man-O-War, Artillery
    uint16_t interventionForce[4];    // Foreign intervention force (Regulars, Cavalry, Man-O-War, Artillery)
    int16_t europeMarketVolume[NUM_CARGO_TYPES]; // European shared commodity market volumes (decayed 25%/turn)
    EventFlags events;
    uint8_t revolutionFlags;          // Bit 0: Revolution, Bit 1: Signed, Bit 2: Intervention considered, Bit 3: Foreign intervention, Bit 4: Victory, Bit 5: Defeat, Bit 6: Time-limit retirement scored
    uint8_t headerReserved;
};
static_assert(sizeof(SaveGameHeader) == 158, "SaveGameHeader must be 158 bytes");
static_assert(offsetof(SaveGameHeader, year) == 26, "SaveGameHeader::year must be at offset 26");
static_assert(offsetof(SaveGameHeader, difficulty) == 54, "SaveGameHeader::difficulty must be at offset 54");
static_assert(offsetof(SaveGameHeader, foundingFather) == 57, "SaveGameHeader::foundingFather must be at offset 57");
static_assert(offsetof(SaveGameHeader, kingRefNation) == 98, "SaveGameHeader::kingRefNation must be at offset 98");
static_assert(offsetof(SaveGameHeader, expeditionaryForce) == 106, "SaveGameHeader::expeditionaryForce must be at offset 106");
static_assert(offsetof(SaveGameHeader, interventionForce) == 114, "SaveGameHeader::interventionForce must be at offset 114");
static_assert(offsetof(SaveGameHeader, europeMarketVolume) == 122, "SaveGameHeader::europeMarketVolume must be at offset 122");
static_assert(offsetof(SaveGameHeader, revolutionFlags) == 156, "SaveGameHeader::revolutionFlags must be at offset 156");

/**
 * Player data (52 bytes).
 */
struct PlayerData {
    char name[24];
    char country[24];
    uint8_t discoveryFlags;           // 0x40=Lost City milestone, 0x80=First New World landfall discovered
    uint8_t control;                  // PlayerControl enum
    uint8_t foundedColonies;          // Used to pick next colony name
    uint8_t diplomacy;
};
static_assert(sizeof(PlayerData) == 52, "PlayerData must be 52 bytes");

/**
 * Saved viewport and zoom level per European power (6 bytes).
 */
struct NationViewport {
    int16_t viewportX;
    int16_t viewportY;
    int16_t zoomLevel;
};
static_assert(sizeof(NationViewport) == 6, "NationViewport must be 6 bytes");

/**
 * "Other" section (24 bytes): saved viewport/zoom per European nation.
 */
struct OtherData {
    NationViewport nationViewport[NUM_NATIONS];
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
static_assert(sizeof(BuildingFlags) == 6, "BuildingFlags must be 6 bytes");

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
static_assert(sizeof(CustomHouseFlags) == 2, "CustomHouseFlags must be 2 bytes");

/**
 * School faculty training slot (4 bytes).
 */
struct SchoolSlotData {
    uint8_t teacherIdx;
    uint8_t studentIdx;
    uint8_t turnsWorked;
    uint8_t turnsRequired;
};
static_assert(sizeof(SchoolSlotData) == 4, "SchoolSlotData must be 4 bytes");

/**
 * Colony data (widened 16-bit map coordinates for runtime & .VSV;
 * classic MS-DOS 202-byte packed layout lives in SaveGame.cpp).
 */
struct ColonyData {
    uint16_t x, y;
    char name[24];
    uint8_t nation;
    uint8_t layoutIndex;              // Visual settlement layout variant (bits 0..1 also cache enemy ship threat within 5 tiles)
    uint8_t statusFlags;              // Bit 7 (0x80): CHANGE flash; Bits 1-2 (0x02/0x04): SoL production bonus overrides
    uint8_t aiColonyFlags;            // Bit 7 (0x80): AI early-growth / <6 pop priority colony
    uint8_t aiGarrisonNeeded;         // AI garrison defenders needed (threat >> 3)
    uint8_t population;
    uint8_t occupation[32];           // Current job of each colonist
    uint8_t profession[32];           // Innate profession of each colonist
    uint8_t colonistSkillProgress[16]; // 32 packed 4-bit nibbles (0..15) tracking training progress
    int8_t tiles[8];                  // Index to citizen working each tile
    SchoolSlotData schoolSlots[3];
    BuildingFlags buildings;
    CustomHouseFlags customHouse;
    uint8_t turnsSinceAIReeval;       // Turns since AI worker reallocation (capped 127)
    int8_t aiPrimaryExportCargo;      // AI primary export commodity (-1 = none)
    uint8_t aiExtraDefendersNeeded;   // Additional AI field defenders needed
    uint8_t turnsSinceShipVisit;      // Turns since AI ship pickup (weighted into pickup priority)
    uint16_t warehouseOverflowMask;   // 16-bit cargo bitmask of overflow commodities
    uint16_t hammers;
    uint8_t buildingInProduction;     // 255 = nothing
    uint8_t warehouseLevel;           // Effective warehouse level stored in saves (0=none, 1=Warehouse, 2=Expansion)
    uint8_t capitolCount;             // Count of Capitol / Capitol Expansion levels built
    uint8_t colonyTickAccum;          // Random per-turn accumulator wrapping modulo 50
    uint16_t rushedOrBonusHammers;    // Rushed hammer delta + forest-clearing +10 bonus hammers
    int16_t stock[16];                // Cargo stockpiles
    uint8_t seenPopulation[NUM_NATIONS]; // Last colony size spotted through fog of war per nation
    uint8_t seenFortLevel[NUM_NATIONS];  // Last fortification tier spotted through fog of war per nation
    uint32_t rebelDividend;
    uint32_t rebelDivisor;

    uint8_t getColonistSkillProgress(int idx) const {
        if (idx < 0 || idx >= 32) return 0;
        uint8_t b = colonistSkillProgress[idx >> 1];
        return (idx & 1) ? static_cast<uint8_t>((b >> 4) & 0x0F)
                         : static_cast<uint8_t>(b & 0x0F);
    }

    void setColonistSkillProgress(int idx, uint8_t val) {
        if (idx < 0 || idx >= 32) return;
        uint8_t clamped = val > 15 ? 15 : val;
        uint8_t& b = colonistSkillProgress[idx >> 1];
        if (idx & 1) {
            b = static_cast<uint8_t>((b & 0x0F) | (clamped << 4));
        } else {
            b = static_cast<uint8_t>((b & 0xF0) | clamped);
        }
    }
};
static_assert(std::is_trivially_copyable_v<ColonyData>, "ColonyData must be trivially copyable");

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
 * Unit data (widened 16-bit coordinates, 16-bit homeSettlementIdx, and explicit
 * europeTransitEncoded for runtime & .VSV; MS-DOS 28-byte wire struct lives in SaveGame.cpp).
 */
struct UnitData {
    uint16_t x, y;
    uint8_t type;                     // UnitType enum
    uint8_t owner : 4;                // Nation or Indian nation
    uint8_t royalFlags : 4;           // Non-zero (0xF): Royal Expeditionary Force / Tory allegiance
    uint8_t statusFlags;              // Bit 7 (0x80): Damaged flag; Bits 4-6: Transit turns counter; Bits 0-3: flags
    uint8_t moves;                    // Accumulated moves
    int16_t homeSettlementIdx;        // Home Colony (Euro) or Village (Native) index (-1 = none)
    char aiRole;                      // ASCII AI mission tag ('X'=unassigned, 'A', 'G', 'E', etc.)
    uint8_t order;                    // UnitOrder enum
    uint16_t gotoX;                   // GoTo target X / High Seas departure X
    uint16_t gotoY;                   // GoTo target Y / High Seas departure Y
    uint8_t europeTransitEncoded;     // 0 = None (on map), 1..5 = static_cast<uint8_t>(EuropeTransitState) + 1
    uint8_t lastMoveDir;              // Last compass movement direction 0..7 (8 = none)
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

    bool isDamaged() const { return (statusFlags & 0x80) != 0; }
    void setDamaged(bool damaged) {
        if (damaged) {
            statusFlags |= 0x80;
        } else {
            statusFlags &= ~0x80;
        }
    }

    bool isGoToEurope() const { return (statusFlags & 0x01) != 0; }
    void setGoToEurope(bool value) {
        if (value) {
            statusFlags |= 0x01;
        } else {
            statusFlags &= static_cast<uint8_t>(~0x01);
        }
    }

    bool isInEuropeOrTransit() const { return europeTransitEncoded >= 1 && europeTransitEncoded <= 5; }

    EuropeTransitState getEuropeTransitState() const {
        if (europeTransitEncoded >= 1 && europeTransitEncoded <= 5) {
            return static_cast<EuropeTransitState>(europeTransitEncoded - 1);
        }
        return EuropeTransitState::None;
    }

    void setEuropeTransitState(EuropeTransitState state, uint8_t nation) {
        if (state == EuropeTransitState::None) {
            europeTransitEncoded = 0;
            return;
        }
        const uint8_t s = static_cast<uint8_t>(state);
        if (s > 4) {
            europeTransitEncoded = 0;
            return;
        }
        europeTransitEncoded = static_cast<uint8_t>(s + 1);
        const uint16_t coord = static_cast<uint16_t>(228 + s * 4 + (nation & 3));
        x = coord;
        y = coord;
    }

    void setMapPosition(uint16_t mx, uint16_t my) {
        x = mx;
        y = my;
        europeTransitEncoded = 0;
    }

    int getTransitTurns() const {
        return (statusFlags >> 4) & 0x07;
    }

    void setTransitTurns(int turns) {
        statusFlags = static_cast<uint8_t>((statusFlags & 0x8F) | ((turns & 0x07) << 4));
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

    uint16_t getGotoX() const { return gotoX; }
    uint16_t getGotoY() const { return gotoY; }
    void setGotoTarget(uint16_t gx, uint16_t gy) {
        gotoX = gx;
        gotoY = gy;
        if (gx == 0 && gy == 0) {
            setGoToEurope(false);
        }
    }

    uint8_t getTradeRouteIndex() const { return profession & 0x0F; }
    void setTradeRouteIndex(uint8_t routeIdx) {
        profession = static_cast<uint8_t>((profession & 0xF0) | (routeIdx & 0x0F));
    }
    uint8_t getTradeRouteStopIndex() const { return (profession >> 4) & 0x0F; }
    void setTradeRouteStopIndex(uint8_t stopIdx) {
        profession = static_cast<uint8_t>((profession & 0x0F) | ((stopIdx & 0x0F) << 4));
    }

    static constexpr bool isTransportUnitType(uint8_t t) {
        return t >= 12 && t <= 18;
    }

    static constexpr int getDefaultCargoCapacity(uint8_t t) {
        switch (t) {
            case 12: return 2; // WagonTrain
            case 13: return 2; // Caravel
            case 14: return 4; // Merchantman
            case 15: return 6; // Galleon
            case 16: return 2; // Privateer
            case 17: return 4; // Frigate
            case 18: return 6; // ManOWar
            default: return 0;
        }
    }

    int getActiveCommodityHoldCount() const {
        if (!isTransportUnitType(type)) return 0;
        return std::min<int>(static_cast<int>(holdsOccupied), getDefaultCargoCapacity(type));
    }

    uint8_t getActiveCargoAmount(int slot) const {
        return (slot >= 0 && slot < getActiveCommodityHoldCount()) ? cargoHold[slot] : 0;
    }

    uint8_t getActiveCargoItem(int slot) const {
        return (slot >= 0 && slot < getActiveCommodityHoldCount()) ? getCargoItem(slot) : 0;
    }

    bool removeCommodityHoldSlot(int slot) {
        const int count = getActiveCommodityHoldCount();
        if (slot < 0 || slot >= count) return false;
        for (int s = slot; s + 1 < count; ++s) {
            cargoHold[s] = cargoHold[s + 1];
            setCargoItem(s, getCargoItem(s + 1));
        }
        cargoHold[count - 1] = 0;
        setCargoItem(count - 1, 0);
        holdsOccupied = static_cast<uint8_t>(count - 1);
        return true;
    }

    uint8_t getPioneerTools() const { return cargoHold[5]; }
    void setPioneerTools(uint8_t tools) { cargoHold[5] = tools; }

    uint16_t getNativeTurnStamp() const {
        return static_cast<uint16_t>(cargoHold[2]) |
               (static_cast<uint16_t>(cargoHold[3]) << 8);
    }
    void setNativeTurnStamp(uint16_t turn) {
        cargoHold[2] = static_cast<uint8_t>(turn & 0xFF);
        cargoHold[3] = static_cast<uint8_t>((turn >> 8) & 0xFF);
    }

    uint8_t getWagonStateFlag() const { return cargoHold[4]; }
    void setWagonStateFlag(uint8_t flag) { cargoHold[4] = flag; }

    static void initDosDefaults(UnitData& u, uint16_t currentTurn) {
        if (u.owner < NUM_NATIONS) {
            if (getDefaultCargoCapacity(u.type) <= 2) {
                u.cargoHold[2] = 0xFF;
            }
            if (u.type == 12) { // WagonTrain
                u.setWagonStateFlag(0);
            }
            if (u.type == 2) { // Pioneer
                u.setPioneerTools(100);
            }
        } else {
            u.setNativeTurnStamp(currentTurn);
        }
    }
};
static_assert(std::is_trivially_copyable_v<UnitData>, "UnitData must be trivially copyable");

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
static_assert(sizeof(TradeData) == 240, "TradeData must be 240 bytes");

constexpr uint8_t kNationFlagIndependent = 0x04;
constexpr uint8_t kEuroRelBrokenTreaty = 0x01;   // Peace treaty broken or expired (OVL15 / 0x52ea5)
constexpr uint8_t kEuroRelHostile = 0x02;        // Active hostility / grudge / aggression
constexpr uint8_t kEuroRelWarIntent = 0x08;      // Temporary war intent / provocation flag
constexpr uint8_t kEuroRelKingsWar = 0x10;       // King's European War forced hostilities (0x35f56)
constexpr uint8_t kEuroRelMet = 0x20;            // Diplomatic first contact established (0x59ecc)
constexpr uint8_t kEuroRelPeaceTreaty = 0x40;    // Active Peace Treaty / At Peace (0x58e47)
constexpr uint8_t kEuroRelPiracy = 0x80;         // Privateer piracy suspicion (0x3ee51; cleared on @PIRACY)

/**
 * Nation data (316 bytes).
 */
struct NationData {
    uint8_t nationFlags;              // Bit 2 (0x04): Independent Republic declared
    uint8_t taxRate;
    uint8_t recruit[3];               // 3 colonists available for recruitment
    uint8_t taxIncreaseCount;         // Number of @KINGTAX events (scales kiss-the-ring bribe)
    uint8_t recruitCount;             // Penalty: 120 + (count * 20), max 180
    uint8_t foundingFatherBitmap[5];  // 40-bit fast bitmask mirror of SaveGameHeader::foundingFather[25]
    uint16_t libertyBellsTotal;
    uint16_t libertyBellsLastTurn;
    uint8_t unk3[2];                  // Unverified offsets 16..17
    int16_t nextFoundingFather;       // -1 if none
    uint16_t foundingFatherCount;
    uint16_t ffcReserved;             // Zeroed on Declaration of Independence
    uint8_t villagesBurned;
    uint8_t rebelPercent;             // Nation-wide Sons of Liberty percentage (0..100)
    uint8_t unk4Reserved[4];
    uint16_t artilleryCount;          // Penalty: 500 + (count * 100)
    uint16_t boycottBitmap;           // Bit flags for boycotted goods
    int32_t kingRefTaxPool;           // Cumulative royal tax revenue (triggers REF buy at >= 1800)
    int32_t netTradeRevenue;          // Cumulative net European trade / treasure gold earned
    uint32_t gold;
    uint16_t crosses;
    int16_t crossesNeeded;            // Crosses required for next immigrant in Europe
    uint16_t lastSeaLaneX;            // Last High Seas departure X (widened for .VSV; uint8_t in DOS .SAV)
    uint16_t lastSeaLaneY;            // Last High Seas departure Y (widened for .VSV; uint8_t in DOS .SAV)
    uint8_t euroRelation[4];          // offset 52..55: bilateral diplomatic flags vs powers 0..3 (0x20=met, 0x40=peace, 0x01=broken, 0x02=hostile, 0x10=kingWar, 0x80=piracy)
    uint8_t indianRelation[8];        // IndianRelation enum for each tribe
    uint8_t treatyCooldown[NUM_NATIONS]; // Bilateral diplomatic treaty cooldown turns vs powers 0..3
    uint8_t fatherOfferState;         // PRNG/LFSR state for Founding Father candidate offer
    uint8_t fatherOfferOffset;        // Per-nation permutation offset (0..31) for Father offers
    int16_t lastColonyActionTurn;     // Last major colonial/AI milestone turn
    uint8_t aiFreeBuyCredits;         // AI free-buy credits waiving Europe unit purchase cost
    uint8_t aiEuropeMusketsReserve;   // AI Europe arsenal 50-musket batch reserve
    uint16_t aiEuropeHorsesReserve;   // AI Europe stable horse head reserve
    TradeData trade;

    bool hasFoundingFatherBit(int id) const {
        if (id < 0 || id >= 40) return false;
        return (foundingFatherBitmap[id >> 3] & (1u << (id & 7))) != 0;
    }

    void setFoundingFatherBit(int id, bool owned) {
        if (id < 0 || id >= 40) return;
        if (owned) {
            foundingFatherBitmap[id >> 3] |= static_cast<uint8_t>(1u << (id & 7));
        } else {
            foundingFatherBitmap[id >> 3] &= static_cast<uint8_t>(~(1u << (id & 7)));
        }
    }
};
static_assert(std::is_trivially_copyable_v<NationData>, "NationData must be trivially copyable");

/**
 * Tribe state flags.
 */
struct TribeState {
    uint8_t needsBrave : 1;           // Bit 0 (0x01): Village lacks a living brave and may spawn 1 replacement (OVL12:155B, 15FE)
    uint8_t learned : 1;              // Visited and learned skill
    uint8_t capital : 1;              // Is tribal capital
    uint8_t scouted : 1;              // Visited by scout
    uint8_t unused : 4;
};

/**
 * Indian tribe/village data (18 bytes).
 */
struct TribeData {
    uint16_t x, y;
    uint8_t nation;                   // IndianNation enum
    TribeState state;
    uint8_t population;
    int8_t mission;                   // -1 if none, 0-3 = nation index
    uint8_t growthProgress;           // Population growth accumulator (+population/turn; >=20 grows/spawns Brave)
    int8_t refusedTradeCargo;         // Haggle/trade rejection state (-1=none, -2=angry/refused, 0..15=cargo rejected)
    int8_t lastCargoBought;           // -1 if none
    int8_t lastCargoSold;             // -1 if none
    int16_t alarm[NUM_NATIONS];       // Per-European-nation village alarm level (tier = alarm >> 5)

    int16_t getAlarm(int nationIdx) const {
        if (nationIdx < 0 || nationIdx >= NUM_NATIONS) return 0;
        return alarm[nationIdx];
    }

    void setAlarm(int nationIdx, int16_t value) {
        if (nationIdx < 0 || nationIdx >= NUM_NATIONS) return;
        alarm[nationIdx] = value < 0 ? 0 : value;
    }

    bool hasAnyAlarm() const {
        for (int i = 0; i < NUM_NATIONS; ++i) {
            if (alarm[i] > 0) return true;
        }
        return false;
    }
};
static_assert(std::is_trivially_copyable_v<TribeData>, "TribeData must be trivially copyable");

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

constexpr uint8_t kIndianAiFlagJoinedTories = 0x20;
constexpr uint8_t kIndianAiFlagGrudge = 0x40;
constexpr uint8_t kIndianAiFlagExtinct = 0x80;

/**
 * Indian relations data with one Indian nation (78 bytes).
 */
struct IndianRelationsData {
    uint16_t capitalX;                // Tribal homeland/capital X placed at map gen
    uint16_t capitalY;                // Tribal homeland/capital Y placed at map gen
    uint8_t level;                    // Civilization level
    uint8_t aiFlags;                  // 0x20=joined Tories, 0x40=war grudge vs human, 0x80=extinct notified
    uint8_t unk2Reserved0;
    uint8_t landEncroachmentCount;    // Number of land purchases/encroachments (scales tribal tension)
    uint8_t unk2Reserved2;
    uint8_t armedBraves;              // +2 per 100 muskets sold
    uint8_t horseHerds;
    uint8_t unk3Reserved;
    int16_t horsePool;                // Tribal horse pool (25 horses mount 1 Brave)
    int16_t tribalGoldTreasury;       // Tribal wealth pool divided across villages on trade
    int16_t stock[16];                // Trading stock (can be negative)
    int16_t turnContactState[NUM_NATIONS]; // Per-nation turn interaction (0=none, 1=friendly, 2=hostile)
    int8_t tensionAccumulator[NUM_NATIONS]; // Signed per-nation accumulator (±8 shifts aggr by ∓1)
    MeetingStatus meeting[4];         // Meeting status with each European nation
    uint8_t unk5Reserved[8];
    AggressionLevel aggr[4];          // Aggression toward each European nation
};
static_assert(std::is_trivially_copyable_v<IndianRelationsData>, "IndianRelationsData must be trivially copyable");

/**
 * Stuff section (727 bytes).
 */
struct StuffData {
    uint8_t leaderTraits[4][3];             // 0x000: @LEADERNAME traits for 4 European nations
    uint8_t nationUnitCount[4];             // 0x00C: Total active units per nation
    uint8_t nationColonyCount[4];           // 0x010: Total colonies per nation
    uint8_t nationColonistUnitCount[4];     // 0x014: Field colonist units per nation
    uint8_t nationTotalColonyPop[4];        // 0x018: Sum of colony populations per nation
    uint8_t nationTotalPopulation[4];       // 0x01C: Total colonial + field population per nation
    uint8_t nationLandPower[4];             // 0x020: Military land combat rating per nation
    uint8_t nationNavalCargoCap[4];         // 0x024: Total naval cargo holds per nation
    uint8_t nationShipCount[4];             // 0x028: Naval vessel count per nation
    uint16_t nationDefensePower[4];         // 0x02C: Defensive power total per nation
    uint8_t nationWarshipCount[4];          // 0x034: Warship count per nation
    uint8_t nationVeteranWeight[4];         // 0x038: Veteran strength weight per nation
    uint8_t nationMobilePower[4];           // 0x03C: Non-garrison mobile land strength per nation
    uint8_t nationUnitTypeCount[4][19];     // 0x040: Counts of European UnitType 0..18 per nation
    uint8_t continentVillageCount[16];      // 0x08C: Native villages per continent
    uint8_t continentPresenceFlags[16];     // 0x09C: Continent bitflags (0x02=foreign unit, 0x04=foreign colony, 0x08=fortified unit)
    uint8_t nationContinentUnits[4][16];    // 0x0AC: Units per nation & continent
    uint8_t nationContinentColonies[4][16]; // 0x0EC: Colonies per nation & continent
    uint8_t nationContinentMobilePower[4][16]; // 0x12C: Mobile power per nation & continent
    uint8_t nationContinentPop[4][16];      // 0x16C: Colony pop per nation & continent
    uint8_t nationContinentLandPower[4][16];// 0x1AC: Land power per nation & continent
    uint8_t nationContinentDefensePower[4][16]; // 0x1EC: Defense power per nation & continent
    uint16_t nationTotalColonyPop16[4];     // 0x22C: 16-bit total colony population per nation
    uint8_t uiTextColor;                    // 0x234: Active UI palette/text color state
    uint8_t tribeMilitaryPower[8];          // 0x235: Armed military power per Indian nation
    uint8_t tribeTotalPopulation[8];        // 0x23D: Sum of village populations per Indian nation
    uint8_t tribeVillageCount[8];           // 0x245: Living village count per Indian nation
    uint8_t tribeContinentPower[8][16];     // 0x24D: Tribal power per Indian nation & continent
    uint16_t x;                             // 0x2CD: Active unit / cursor X
    uint16_t y;                             // 0x2CF: Active unit / cursor Y
    uint16_t zoomLevel;                     // 0x2D1: Map zoom level (0=15x12, 1=30x24, 2=60x48, 3=120x96)
    uint16_t viewportX;                     // 0x2D3: Viewport top-left X
    uint16_t viewportY;                     // 0x2D5: Viewport top-left Y
};
static_assert(sizeof(StuffData) == 727, "StuffData must be 727 bytes");
static_assert(offsetof(StuffData, nationUnitTypeCount) == 0x040, "StuffData::nationUnitTypeCount must be at 0x040");
static_assert(offsetof(StuffData, nationContinentUnits) == 0x0AC, "StuffData::nationContinentUnits must be at 0x0AC");
static_assert(offsetof(StuffData, uiTextColor) == 0x234, "StuffData::uiTextColor must be at 0x234");
static_assert(offsetof(StuffData, tribeContinentPower) == 0x24D, "StuffData::tribeContinentPower must be at 0x24D");
static_assert(offsetof(StuffData, x) == 0x2CD, "StuffData::x must be at 0x2CD");
static_assert(offsetof(StuffData, zoomLevel) == 0x2D1, "StuffData::zoomLevel must be at 0x2D1");
static_assert(offsetof(StuffData, viewportX) == 0x2D3, "StuffData::viewportX must be at 0x2D3");

/**
 * Map tile data.
 */
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable: 4201)
#endif
union MapTile {
#if defined(__GNUC__) || defined(__clang__)
    __extension__
#endif
    struct {
        uint8_t tile : 3;
        uint8_t forest : 1;
        uint8_t water : 1;
        uint8_t phys : 3;
    };
    uint8_t full;
};
#ifdef _MSC_VER
#pragma warning(pop)
#endif
static_assert(sizeof(MapTile) == 1, "MapTile must be 1 byte");

/**
 * Tail section (614 bytes).
 * Located immediately after MapData (16,704 bytes) and before optional TradeRouteData.
 * In original MS-DOS VICEROY.EXE, loaded/saved as 7 discrete DGROUP globals.
 */
struct TailData {
    uint8_t seaCoarseConnectivity[15][18];  // 0x000..0x10D: 4x4 coarse sea navigation direction masks (DS:0x869C)
    uint8_t landCoarseConnectivity[15][18]; // 0x10E..0x21B: 4x4 coarse land navigation direction masks (DS:0x858E)
    uint8_t continentFertileTiles[16];      // 0x21C..0x22B: Plains/Prairie/Grassland/Savannah counts per continent (DS:0x93D8)
    uint8_t continentStatsExtra[16];        // 0x22C..0x23B: Companion continent terrain metrics (DS:0x93E8)
    uint16_t continentTotalTiles[16];       // 0x23C..0x25B: Total land tiles per continent (DS:0x856E)
    uint32_t prngState;                     // 0x25C..0x25F: 32-bit master PRNG state
    uint32_t colonyLayoutSeed;              // 0x260..0x263: Master PRNG seed for procedural colony lot layout (DS:0x8D26)
    uint16_t mapFeatureSeed;                // 0x264..0x265: Natural resource (bits 0..3) & Lost City Rumor (bits 4..7) seed (DS:0x0186)

    // Convenience accessors
    uint8_t getPrimeResourceOffset() const {
        return static_cast<uint8_t>(mapFeatureSeed & 0x0F);
    }
    uint8_t getLostCityRumorOffset() const {
        return static_cast<uint8_t>((mapFeatureSeed >> 4) & 0x0F);
    }
    uint8_t getMapFeatureSeed() const {
        return static_cast<uint8_t>(mapFeatureSeed & 0xFF);
    }
    uint8_t getRawByte(size_t index) const {
        return (index < sizeof(TailData)) ? reinterpret_cast<const uint8_t*>(this)[index] : 0;
    }
    uint8_t operator[](size_t index) const {
        return getRawByte(index);
    }
};
static_assert(sizeof(TailData) == 614, "TailData must be 614 bytes");
static_assert(offsetof(TailData, seaCoarseConnectivity) == 0x000, "seaCoarseConnectivity offset must be 0x000");
static_assert(offsetof(TailData, landCoarseConnectivity) == 0x10E, "landCoarseConnectivity offset must be 0x10E");
static_assert(offsetof(TailData, continentFertileTiles) == 0x21C, "continentFertileTiles offset must be 0x21C");
static_assert(offsetof(TailData, continentStatsExtra) == 0x22C, "continentStatsExtra offset must be 0x22C");
static_assert(offsetof(TailData, continentTotalTiles) == 0x23C, "continentTotalTiles offset must be 0x23C");
static_assert(offsetof(TailData, prngState) == 0x25C, "prngState offset must be 0x25C");
static_assert(offsetof(TailData, colonyLayoutSeed) == 0x260, "colonyLayoutSeed offset must be 0x260");
static_assert(offsetof(TailData, mapFeatureSeed) == 0x264, "mapFeatureSeed offset must be 0x264");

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

/**
 * Dynamic map grid (4 layers of width x height tiles; default classic size 58 x 72).
 */
struct MapData {
    int width = MAP_WIDTH;
    int height = MAP_HEIGHT;
    std::array<std::vector<MapTile>, 4> layer;

    MapData() { resize(MAP_WIDTH, MAP_HEIGHT); }
    MapData(int w, int h) { resize(w, h); }

    void resize(int w, int h) {
        width = std::max(1, w);
        height = std::max(1, h);
        const size_t n = static_cast<size_t>(width) * static_cast<size_t>(height);
        for (auto& l : layer) {
            l.assign(n, MapTile{});
        }
    }

    int tileCount() const { return width * height; }

    bool inBounds(int x, int y) const {
        return x >= 0 && x < width && y >= 0 && y < height;
    }

    MapTile get(int l, int x, int y) const {
        if (l < 0 || l >= 4 || !inBounds(x, y)) return MapTile{};
        const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x);
        return idx < layer[l].size() ? layer[l][idx] : MapTile{};
    }

    void set(int l, int x, int y, MapTile tile) {
        if (l < 0 || l >= 4 || !inBounds(x, y)) return;
        const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x);
        if (idx < layer[l].size()) layer[l][idx] = tile;
    }
};

// ============================================================================
// Magic-Tagged Post-TradeRoute Extension Container (Story 14.2)
// ============================================================================

/**
 * Per-campaign Viceroy extension settings stored in an optional magic-tagged
 * trailer ("VCRYEXT\0") appended after TradeRouteData[12] in .SAV files.
 *
 * Vanilla MS-DOS .SAV files omit this trailer and load cleanly with defaults.
 * When isDefault() is true, SaveGame::save() writes zero trailer bytes so
 * vanilla .SAV files remain byte-for-byte identical.
 */
struct SaveExtensions {
    bool hasExtensionBlock = false;
    bool classicSavIncompatible = false;
    bool enforceClassicLimits = true;
    uint32_t maxUnits = static_cast<uint32_t>(MAX_UNITS);
    uint32_t maxColonies = static_cast<uint32_t>(MAX_COLONIES);
    bool allowRiverNavigation = false;
    std::map<std::string, bool> customBoolOptions;
    std::map<std::string, int32_t> customIntOptions;

    bool isDefault() const {
        return !classicSavIncompatible &&
               enforceClassicLimits &&
               maxUnits == static_cast<uint32_t>(MAX_UNITS) &&
               maxColonies == static_cast<uint32_t>(MAX_COLONIES) &&
               !allowRiverNavigation &&
               customBoolOptions.empty() &&
               customIntOptions.empty();
    }
};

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
     * Load a savegame from an already-open binary stream positioned at offset 0.
     * @param file Input stream positioned at start of save data.
     * @param fileSize Total byte length of the stream payload.
     * @return True if loading succeeded.
     */
    bool loadFromStream(std::istream& file, std::streamoff fileSize);
    
    /**
     * Save the savegame to a file (.VSV if path ends with .vsv, else classic .SAV).
     * @param path Path to the .SAV or .VSV file.
     * @return True if saving succeeded.
     */
    bool save(const std::string& path) const;

    /**
     * Save the savegame explicitly in classic MS-DOS .SAV format (with optional "VCRYEXT\0" trailer).
     */
    bool saveSav(const std::string& path) const;

    /**
     * Save the savegame in native Viceroy .VSV container format ("VCRYVSV\0").
     */
    bool saveVsv(const std::string& path) const;

    /**
     * Check whether this SaveGame was loaded from a native .VSV container.
     */
    bool isVsvFormat() const { return loadedFromVsv_; }

    /**
     * Case-insensitive check for whether a file path uses the .vsv extension.
     */
    static bool isVsvPath(const std::string& path);

    /**
     * Validate a .VSV stream's magic, version, and CRC32 and extract its summary header and players.
     */
    static bool parseVsvSummaryFromStream(
        std::istream& file,
        std::streamoff fileSize,
        SaveGameHeader& outHeader,
        std::array<PlayerData, NUM_NATIONS>& outPlayers);
    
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

    // Magic-tagged extension block access
    const SaveExtensions& getExtensions() const { return extensions_; }
    SaveExtensions& getExtensions() { return extensions_; }
    void setExtensions(const SaveExtensions& extensions) { extensions_ = extensions; }
    bool hasExtensionBlock() const { return extensions_.hasExtensionBlock; }
    static bool parseExtensionsTrailer(const std::vector<uint8_t>& trailing, SaveExtensions& outExt);
    
    // Convenience methods
    int getYear() const { return header_.year; }
    bool isAutumn() const { return header_.autumn != 0; }
    int getTurn() const { return header_.turn; }
    int getMapWidth() const { return map_.width; }
    int getMapHeight() const { return map_.height; }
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
    bool loadSavFromStream(std::istream& file, std::streamoff fileSize, const char first8[8]);
    bool loadVsvFromStream(std::istream& file, std::streamoff fileSize, const char first8[8]);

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
    SaveExtensions extensions_{};
    bool loadedFromVsv_ = false;
};

} // namespace Colonize
