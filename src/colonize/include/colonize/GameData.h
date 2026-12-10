#pragma once

#include "TextParser.h"
#include "SaveGame.h"
#include <string>
#include <vector>
#include <array>
#include <optional>
#include <map>
#include <utility>

namespace Colonize {

// ============================================================================
// Terrain Data Structures
// ============================================================================

/**
 * Yields for different professions working on terrain.
 */
struct TerrainYield {
    int farmer = 0;
    int sugarPlanter = 0;
    int tobaccoPlanter = 0;
    int cottonPlanter = 0;
    int furTrapper = 0;
    int lumberjack = 0;
    int oreMiner = 0;
    int silverMiner = 0;
    int fisherman = 0;
};

/**
 * Terrain type definition from NAMES.TXT.
 */
struct TerrainType {
    std::string name;
    int movementCost = 1;
    int defensiveBonus = 0;
    int improvementCost = 0;  // Cost to improve (clear/plow)
    int value = 0;            // Base land value
    TerrainYield yield;
    bool forested = false;    // Is this a forest terrain type
};

/**
 * Special resource that can appear on terrain.
 */
struct ResourceType {
    std::string name;
    int bonusValue = 0;
};

/**
 * Generic named entry for simple list-based sections.
 */
struct NamedEntry {
    std::string name;
};

// ============================================================================
// Nation/Country Data Structures
// ============================================================================

/**
 * Country/Nation definition.
 */
struct Country {
    std::string name;
    std::string nationality;     // e.g., "English"
    std::string abbreviation;    // e.g., "Eng."
    std::string homePort;        // e.g., "London"
    std::string colonyName;      // e.g., "New England"
    std::string independentName; // e.g., "United States of America"
    std::string missionPrefix;   // e.g., "Church of"
    int colorIndex = 0;
};

/**
 * Leader personality traits and info.
 */
struct Leader {
    std::string name;
    int aggressive = 0;      // aggressive/friendly (-1 to 1)
    int expansionist = 0;    // expansionist/perfectionist (-1 to 1)
    int militaristic = 0;    // civilize/militaristic (-1 to 1)
};

// ============================================================================
// Building Data Structures
// ============================================================================

/**
 * Building definition from NAMES.TXT.
 */
struct BuildingType {
    std::string name;
    int cost = 0;           // Hammer cost
    int toolsRequired = 0;  // Tools needed (*10 in file)
    int size = 0;           // Building size category
    int minColonyPop = 0;   // Minimum colony population required
    int upkeep = 0;         // Gold upkeep per turn
};

// ============================================================================
// Profession/Job Data Structures
// ============================================================================

/**
 * Colonist profession definition.
 */
struct ProfessionInfo {
    std::string name;           // e.g., "Farmer"
    std::string expertTitle;    // e.g., "Expert Farmers"
    int studentLevel = 0;       // Education level required (1-4, 4 = unlearnable)
    int europeCost = -1;        // Cost to recruit in Europe (-1 = unavailable)
};

// ============================================================================
// Cargo/Trade Data Structures
// ============================================================================

/**
 * Cargo type with economic model parameters.
 */
struct CargoTypeInfo {
    std::string name;
    int startPriceLow = 0;      // Starting cargo price (lowest)
    int startPriceHigh = 0;     // Starting cargo price (highest)
    int priceLow = 0;           // Lowest possible drift
    int priceHigh = 0;          // Highest possible drift
    int burden = 0;             // Extra difference between ask & bid
    int rise = 0;               // Price rises at this traffic indicator
    int fall = 0;               // Price falls at this traffic indicator
    int attrition = 0;          // Amount added to traffic volume each turn
    int volatility = 0;         // Shift value for traffic volume
    bool tradeable = true;      // Can be traded (false for Hammers, etc.)
};

// ============================================================================
// Unit Data Structures
// ============================================================================

/**
 * Unit type definition.
 */
struct UnitTypeInfo {
    std::string name;
    int iconIndex = 0;
    int movement = 1;
    int attack = 0;
    int combat = 0;
    int cargo = 0;          // Cargo capacity (99 = wagon/ship)
    int size = 1;           // Unit size
    int cost = 1;           // Production cost
    int toolsRequired = 0;
    int gunsRequired = 0;
    int hullStrength = 0;   // For ships
    
    // AI role flags (binary)
    bool canInvade = false;
    bool canSettle = false;
    bool canExplore = false;
    bool canAttack = false;
    bool canDefend = false;
    bool canEscort = false;
    bool canTransport = false;
    bool isNaval = false;
};

/**
 * Unit order definition.
 */
struct UnitOrderInfo {
    std::string name;
    char shortcut = '-';
};

// ============================================================================
// Indian Tribe Data Structures
// ============================================================================

/**
 * Indian tribe definition.
 */
struct TribeType {
    std::string pluralName;     // e.g., "Incas"
    std::string singularName;   // e.g., "Inca"
    std::string treasureType;   // e.g., "Jewelled Relics"
    int techLevel = 0;          // 0-3
    int colorIndex = 0;
};

/**
 * Civilization level for Indian settlements.
 */
struct CivLevel {
    std::string name;           // e.g., "Semi-Nomadic"
    std::string settlementName; // e.g., "Camp"
    std::string settlementPlural; // e.g., "Camps"
};

// ============================================================================
// Founding Father Data Structures
// ============================================================================

/**
 * Founding Father category.
 */
enum class FoundingFatherCategory {
    Trade = 0,
    Exploration = 1,
    Military = 2,
    Political = 3,
    Religious = 4,
    Independence = 5
};

/**
 * Founding Father definition.
 */
struct FoundingFather {
    std::string name;
    FoundingFatherCategory category = FoundingFatherCategory::Trade;
    int weight1500 = 0;  // Weight for 1500-1600
    int weight1600 = 0;  // Weight for 1600-1700
    int weight1700 = 0;  // Weight for 1700+
    
    // Encyclopedia entry (from PEDIA.TXT)
    std::string description;
    std::string effect;
};

// ============================================================================
// European Class Data Structures
// ============================================================================

/**
 * European immigrant class.
 */
struct EuropeanClass {
    std::string name;
    int transportCost = 0;
};

// ============================================================================
// Difficulty Level Data Structures
// ============================================================================

/**
 * Difficulty level name.
 */
struct DifficultyLevel {
    std::string name;
};

/**
 * Text/UI colors defined in NAMES.TXT @COLORS.
 */
struct TextColors {
    int basic = 0;
    int highlight = 0;
    int grey = 0;
    int enhance = 0;
    int shadow = 0;
    int selected = 0;
    int border0 = 0;
    int border1 = 0;
    int border2 = 0;
};

// ============================================================================
// Scenario Data Structures
// ============================================================================

/**
 * Scenario map definition.
 */
struct Scenario {
    std::string mapFile;
    int startX = 0;
    int startY = 0;
    // Starting positions for each nation
    std::array<std::pair<int, int>, 4> nationPositions;
};

// ============================================================================
// Game Data Manager
// ============================================================================

/**
 * Options controlling layered *.EXT overlay discovery during GameData::load().
 * Precedence (lowest -> highest):
 *   1. Mandatory base *.TXT files in assetsPath
 *   2. builtinOverlayDirs/<FILE>.EXT (in listed order)
 *   3. <assetsPath>/<FILE>.EXT (when loadCompanionExt == true)
 *   4. userOverlayDirs/<FILE>.EXT (in listed order)
 */
struct ExtensionLoadOptions {
    std::vector<std::string> builtinOverlayDirs;
    bool loadCompanionExt = true;
    std::vector<std::string> userOverlayDirs;
};

/**
 * Manages all game data loaded from text files.
 * This class loads and provides access to all the structured game data
 * defined in NAMES.TXT, GAME.TXT, PEDIA.TXT, etc.
 */
class GameData {
public:
    GameData() = default;
    
    /**
     * Load all game data from the assets directory (with companion *.EXT overlays).
     * @param assetsPath Path to the assets directory.
     * @return True if loading succeeded.
     */
    bool load(const std::string& assetsPath);

    /**
     * Load all game data with explicit layered overlay directories.
     */
    bool load(const std::string& assetsPath, const ExtensionLoadOptions& options);
    
    /**
     * Load specific data files (automatically merging companion .EXT unless disabled).
     */
    bool loadNames(const std::string& path,
                   const std::vector<std::string>& overlayPaths = {},
                   bool loadCompanionExt = true);
    bool loadGameText(const std::string& path,
                      const std::vector<std::string>& overlayPaths = {},
                      bool loadCompanionExt = true);
    bool loadPedia(const std::string& path,
                   const std::vector<std::string>& overlayPaths = {},
                   bool loadCompanionExt = true);
    bool loadLabels(const std::string& path,
                    const std::vector<std::string>& overlayPaths = {},
                    bool loadCompanionExt = true);
    bool loadMenu(const std::string& path,
                  const std::vector<std::string>& overlayPaths = {},
                  bool loadCompanionExt = true);
    bool loadColonyText(const std::string& path,
                        const std::vector<std::string>& overlayPaths = {},
                        bool loadCompanionExt = true);
    bool loadWoodcutText(const std::string& path,
                         const std::vector<std::string>& overlayPaths = {},
                         bool loadCompanionExt = true);
    
    // Terrain data
    const std::vector<TerrainType>& getUnforestedTerrain() const { return unforestedTerrain_; }
    const std::vector<TerrainType>& getForestedTerrain() const { return forestedTerrain_; }
    const std::vector<TerrainType>& getOtherTerrain() const { return otherTerrain_; }
    const std::vector<std::string>& getOtherTerrainNames() const { return otherTerrainNames_; }
    const TerrainType* getTerrain(const std::string& name) const;

    // Season data
    const std::vector<std::string>& getSeasons() const { return seasons_; }
    
    // Resource data
    const std::vector<ResourceType>& getResources() const { return resources_; }
    
    // Country data
    const std::vector<Country>& getCountries() const { return countries_; }
    const Country* getCountryByIndex(int index) const;
    const Country* getCountry(const std::string& name) const;
    const Country* getCountryByNationality(const std::string& nationality) const;
    
    // Leader data
    const std::vector<Leader>& getLeaders() const { return leaders_; }
    
    // Building data
    const std::vector<BuildingType>& getBuildings() const { return buildings_; }
    const BuildingType* getBuilding(const std::string& name) const;
    
    // Profession data
    const std::vector<ProfessionInfo>& getProfessions() const { return professions_; }
    const ProfessionInfo* getProfessionByIndex(int index) const;
    const ProfessionInfo* getProfession(const std::string& name) const;
    
    // Cargo data
    const std::vector<CargoTypeInfo>& getCargos() const { return cargos_; }
    const CargoTypeInfo* getCargoByIndex(int index) const;
    const CargoTypeInfo* getCargo(const std::string& name) const;
    
    // Unit data
    const std::vector<UnitTypeInfo>& getUnits() const { return units_; }
    const UnitTypeInfo* getUnitByIndex(int index) const;
    const UnitTypeInfo* getUnit(const std::string& name) const;
    const std::vector<UnitOrderInfo>& getOrders() const { return orders_; }
    const std::vector<NamedEntry>& getActions() const { return actions_; }
    
    // Tribe data
    const std::vector<TribeType>& getTribes() const { return tribes_; }
    const TribeType* getTribeByIndex(int index) const;
    const std::vector<CivLevel>& getCivLevels() const { return civLevels_; }
    bool loadTribeDispersal(const std::string& path,
                            const std::vector<std::string>& overlayPaths = {},
                            bool loadCompanionExt = true);
    const std::vector<std::pair<int, int>>& getTribeDispersal(int tribeIndex) const;
    
    // Founding Father data
    const std::vector<FoundingFather>& getFoundingFathers() const { return foundingFathers_; }
    const std::vector<std::string>& getFoundingFatherCategories() const { return fatherCategories_; }
    
    // European class data
    const std::vector<EuropeanClass>& getEuropeanClasses() const { return europeanClasses_; }
    
    // Difficulty levels
    const std::vector<DifficultyLevel>& getDifficultyLevels() const { return difficultyLevels_; }
    const DifficultyLevel* getDifficultyLevel(int index) const;

    // Simple text categories
    const std::vector<NamedEntry>& getValues() const { return values_; }
    const std::vector<NamedEntry>& getAttitudes() const { return attitudes_; }
    const std::vector<NamedEntry>& getAttitudinals() const { return attitudinals_; }

    // UI colors
    const std::optional<TextColors>& getTextColors() const { return textColors_; }
    
    // Scenarios
    const std::vector<Scenario>& getScenarios() const { return scenarios_; }
    
    // Text entries (messages, dialogs, etc.)
    const TextFile& getGameText() const { return gameText_; }
    const TextFile& getLabels() const { return labels_; }
    const TextFile& getMenu() const { return menu_; }
    const TextFile& getPedia() const { return pedia_; }
    const TextFile& getColonyText() const { return colonyText_; }
    const TextFile& getWoodcutText() const { return woodcutText_; }

    const TextEntry* getGameEntry(const std::string& name) const;
    const TextEntry* getLabelEntry(const std::string& name) const;
    bool hasGameEntry(const std::string& name) const;
    bool hasLabelSection(const std::string& name) const;
    std::vector<std::string> getLabelSectionLines(const std::string& name) const;
    
    // Predefined colony names loaded from COLONY.TXT in order
    std::vector<std::string> getColonyNames(Nation nation) const;
    std::string getSuggestedColonyName(const std::vector<std::string>& existingColonyNames, Nation nation) const;
    
    // Utility functions
    std::string getSeasonName(int season) const;
    
private:
    // Terrain data
    std::vector<TerrainType> unforestedTerrain_;
    std::vector<TerrainType> forestedTerrain_;
    std::vector<TerrainType> otherTerrain_;
    std::vector<std::string> otherTerrainNames_;
    
    // Resources
    std::vector<ResourceType> resources_;
    
    // Countries
    std::vector<Country> countries_;
    std::vector<Leader> leaders_;
    
    // Buildings
    std::vector<BuildingType> buildings_;
    
    // Professions
    std::vector<ProfessionInfo> professions_;
    
    // Cargo
    std::vector<CargoTypeInfo> cargos_;
    
    // Units
    std::vector<UnitTypeInfo> units_;
    std::vector<UnitOrderInfo> orders_;
    std::vector<NamedEntry> actions_;
    
    // Tribes
    std::vector<TribeType> tribes_;
    std::vector<CivLevel> civLevels_;
    std::array<std::vector<std::pair<int, int>>, NUM_INDIAN_NATIONS> tribeDispersal_{};
    
    // Founding Fathers
    std::vector<FoundingFather> foundingFathers_;
    std::vector<std::string> fatherCategories_;
    
    // European classes
    std::vector<EuropeanClass> europeanClasses_;
    
    // Difficulty
    std::vector<DifficultyLevel> difficultyLevels_;
    std::vector<NamedEntry> values_;
    std::vector<NamedEntry> attitudes_;
    std::vector<NamedEntry> attitudinals_;
    std::optional<TextColors> textColors_;
    
    // Scenarios
    std::vector<Scenario> scenarios_;
    
    // Seasons
    std::vector<std::string> seasons_;
    
    // Text files
    TextFile gameText_;
    TextFile labels_;
    TextFile menu_;
    TextFile pedia_;
    TextFile colonyText_;
    TextFile woodcutText_;
    std::map<Nation, std::vector<std::string>> colonyNamesByNation_;
    
    // Parsing helpers
    void parseTerrainEntry(const TextEntry& entry, std::vector<TerrainType>& terrains, bool forested);
    void parseBuildingEntry(const TextEntry& entry);
    void parseJobEntry(const TextEntry& entry);
    void parseCargoEntry(const TextEntry& entry);
    void parseUnitEntry(const TextEntry& entry);
    void parseOrderEntry(const TextEntry& entry);
    void parseTribeEntry(const TextEntry& entry);
    void parseFatherEntry(const TextEntry& entry);
    void parseCountryEntries(const TextFile& file);
    void parseClassEntry(const TextEntry& entry);
    void parseDifficultyEntry(const TextEntry& entry);
    void parseScenarioEntry(const TextEntry& entry);
    void parseResourceEntry(const TextEntry& entry);
    void parseLevelsEntry(const TextEntry& entry);
    void parseFathersListEntry(const TextEntry& entry);
    void parseFoundingCategoryEntry(const TextEntry& entry);
    void parseNamedEntry(const TextEntry& entry, std::vector<NamedEntry>& entries);
    void parseColorsEntry(const TextEntry& entry);
};

} // namespace Colonize
