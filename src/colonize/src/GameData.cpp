#include "colonize/GameData.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>

namespace Colonize {

namespace {

// Helper to parse an integer from a string, with default value
int parseInt(const std::string& str, int defaultValue = 0) {
    if (str.empty()) return defaultValue;
    try {
        return std::stoi(str);
    } catch (...) {
        return defaultValue;
    }
}

// Helper to parse binary role flags
void parseRoleFlags(const std::string& binary, UnitTypeInfo& unit) {
    if (binary.length() >= 8) {
        unit.canInvade = binary[0] == '1';
        unit.canSettle = binary[1] == '1';
        unit.canExplore = binary[2] == '1';
        unit.canAttack = binary[3] == '1';
        unit.canDefend = binary[4] == '1';
        unit.canEscort = binary[5] == '1';
        unit.canTransport = binary[6] == '1';
        unit.isNaval = binary[7] == '1';
    }
}

// Helper to trim comments from the end of a string
std::string trimComment(const std::string& str) {
    size_t pos = str.find(';');
    if (pos != std::string::npos) {
        // Trim the comment and trailing whitespace
        std::string result = str.substr(0, pos);
        while (!result.empty() && (result.back() == ' ' || result.back() == '\t')) {
            result.pop_back();
        }
        return result;
    }
    return str;
}

std::string toUpperAscii(std::string_view input) {
    std::string out(input);
    for (char& ch : out) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return out;
}

std::string toLowerAscii(std::string_view input) {
    std::string out(input);
    for (char& ch : out) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

std::string canonicalOrNormalizedPath(const std::filesystem::path& p) {
    std::error_code ec;
    auto can = std::filesystem::weakly_canonical(p, ec);
    if (!ec) {
        return can.string();
    }
    return p.lexically_normal().string();
}

void appendUniqueOverlayPath(std::vector<std::string>& out,
                             std::vector<std::string>& seenKeys,
                             const std::string& candidate) {
    if (candidate.empty()) {
        return;
    }
    const std::string key = canonicalOrNormalizedPath(std::filesystem::path(candidate));
    if (std::find(seenKeys.begin(), seenKeys.end(), key) != seenKeys.end()) {
        return;
    }
    seenKeys.push_back(key);
    out.push_back(candidate);
}

std::vector<std::string> resolveOverlayPaths(const std::string& basePath,
                                             const std::vector<std::string>& explicitOverlays,
                                             bool loadCompanionExt) {
    std::vector<std::string> resolved;
    std::vector<std::string> seenKeys;
    if (loadCompanionExt) {
        appendUniqueOverlayPath(resolved, seenKeys, TextParser::companionExtPath(basePath));
    }
    for (const auto& p : explicitOverlays) {
        appendUniqueOverlayPath(resolved, seenKeys, p);
    }
    return resolved;
}

std::vector<std::string> collectOverlayPaths(const std::filesystem::path& baseFile,
                                             const std::string& filename,
                                             const ExtensionLoadOptions& options) {
    std::vector<std::string> resolved;
    std::vector<std::string> seenKeys;
    const std::string extFilename = filename + ".EXT";

    for (const auto& dir : options.builtinOverlayDirs) {
        if (!dir.empty()) {
            appendUniqueOverlayPath(resolved, seenKeys, (std::filesystem::path(dir) / extFilename).string());
        }
    }
    if (options.loadCompanionExt) {
        appendUniqueOverlayPath(resolved, seenKeys, TextParser::companionExtPath(baseFile.string()));
    }
    for (const auto& dir : options.userOverlayDirs) {
        if (!dir.empty()) {
            appendUniqueOverlayPath(resolved, seenKeys, (std::filesystem::path(dir) / extFilename).string());
        }
    }
    return resolved;
}

std::optional<Nation> parseColonyNationTag(const std::string& upperTag) {
    if (upperTag == "ENGLISH") return Nation::English;
    if (upperTag == "FRENCH") return Nation::French;
    if (upperTag == "SPANISH") return Nation::Spanish;
    if (upperTag == "DUTCH") return Nation::Dutch;
    return std::nullopt;
}

std::string stripColonyYear(const std::string& line) {
    std::string trimmed = TextParser::trim(line);
    size_t comma = trimmed.find(',');
    if (comma != std::string::npos) {
        trimmed = TextParser::trim(trimmed.substr(0, comma));
    }
    return trimmed;
}

std::optional<size_t> findColonyNameTarget(const std::vector<std::string>& names,
                                           const std::string& target) {
    bool digits = !target.empty();
    for (char ch : target) {
        if (!std::isdigit(static_cast<unsigned char>(ch))) {
            digits = false;
            break;
        }
    }
    if (digits) {
        try {
            const size_t idx = std::stoul(target);
            if (idx < names.size()) {
                return idx;
            }
        } catch (...) {
        }
    }
    const std::string targetLower = toLowerAscii(TextParser::trim(target));
    for (size_t i = 0; i < names.size(); ++i) {
        if (toLowerAscii(names[i]) == targetLower) {
            return i;
        }
    }
    return std::nullopt;
}

} // anonymous namespace

// ============================================================================
// GameData Implementation
// ============================================================================

bool GameData::load(const std::string& assetsPath) {
    return load(assetsPath, ExtensionLoadOptions{});
}

bool GameData::load(const std::string& assetsPath, const ExtensionLoadOptions& options) {
    namespace fs = std::filesystem;
    
    fs::path base(assetsPath);
    
    bool success = true;

    auto loadFileWithLayers = [&](const std::string& filename, auto loader) {
        const fs::path baseFile = base / filename;
        const auto overlays = collectOverlayPaths(baseFile, filename, options);
        return (this->*loader)(baseFile.string(), overlays, false);
    };
    
    // Load NAMES.TXT first (contains most game data)
    success &= loadFileWithLayers("NAMES.TXT", &GameData::loadNames);
    
    // Load text files
    success &= loadFileWithLayers("GAME.TXT", &GameData::loadGameText);
    success &= loadFileWithLayers("LABELS.TXT", &GameData::loadLabels);
    success &= loadFileWithLayers("MENU.TXT", &GameData::loadMenu);
    success &= loadFileWithLayers("PEDIA.TXT", &GameData::loadPedia);
    success &= loadFileWithLayers("COLONY.TXT", &GameData::loadColonyText);
    success &= loadFileWithLayers("TRIBE.TXT", &GameData::loadTribeDispersal);
    success &= loadFileWithLayers("WOODCUT.TXT", &GameData::loadWoodcutText);
    
    return success;
}

bool GameData::loadNames(const std::string& path,
                         const std::vector<std::string>& overlayPaths,
                         bool loadCompanionExt) {
    TextParser parser;
    const auto overlays = resolveOverlayPaths(path, overlayPaths, loadCompanionExt);
    TextFile file = parser.parseFileWithOverlays(path, overlays);
    
    if (file.getEntries().empty()) {
        return false;
    }

    seasons_.clear();
    unforestedTerrain_.clear();
    forestedTerrain_.clear();
    otherTerrain_.clear();
    otherTerrainNames_.clear();
    resources_.clear();
    countries_.clear();
    leaders_.clear();
    buildings_.clear();
    professions_.clear();
    cargos_.clear();
    units_.clear();
    orders_.clear();
    actions_.clear();
    tribes_.clear();
    civLevels_.clear();
    foundingFathers_.clear();
    fatherCategories_.clear();
    europeanClasses_.clear();
    difficultyLevels_.clear();
    values_.clear();
    attitudes_.clear();
    attitudinals_.clear();
    scenarios_.clear();
    textColors_.reset();
    
    // Parse seasons
    if (auto* entry = file.getEntry("SEASONS")) {
        for (const auto& line : entry->lines) {
            std::string text = line.getPlainText();
            if (!text.empty()) {
                seasons_.push_back(text);
            }
        }
    }
    
    // Parse terrain types
    if (auto* entry = file.getEntry("UNFORESTED")) {
        parseTerrainEntry(*entry, unforestedTerrain_, false);
    }
    if (auto* entry = file.getEntry("FORESTED")) {
        parseTerrainEntry(*entry, forestedTerrain_, true);
    }
    if (auto* entry = file.getEntry("OTHER")) {
        parseTerrainEntry(*entry, otherTerrain_, false);
    }
    if (auto* entry = file.getEntry("OTHER_NAMES")) {
        for (const auto& line : entry->lines) {
            std::string text = line.getPlainText();
            if (!text.empty()) {
                otherTerrainNames_.push_back(text);
            }
        }
    }
    
    // Parse resources
    if (auto* entry = file.getEntry("RESOURCE")) {
        parseResourceEntry(*entry);
    }
    
    // Parse country-related entries
    parseCountryEntries(file);
    
    // Parse leaders
    if (auto* entry = file.getEntry("LEADERNAME")) {
        for (const auto& row : entry->tableRows) {
            if (row.size() >= 4) {
                Leader leader;
                leader.name = row[0];
                leader.aggressive = parseInt(row[1]);
                leader.expansionist = parseInt(row[2]);
                leader.militaristic = parseInt(row[3]);
                leaders_.push_back(leader);
            }
        }
    }
    
    // Parse difficulty levels
    if (auto* entry = file.getEntry("DIFFICULTY")) {
        parseDifficultyEntry(*entry);
    }
    
    // Parse European classes
    if (auto* entry = file.getEntry("CLASS")) {
        parseClassEntry(*entry);
    }
    
    // Parse buildings
    if (auto* entry = file.getEntry("BUILDING")) {
        parseBuildingEntry(*entry);
    }
    
    // Parse scenarios
    if (auto* entry = file.getEntry("SCENARIO")) {
        parseScenarioEntry(*entry);
    }
    
    // Parse jobs/professions
    if (auto* entry = file.getEntry("JOB")) {
        parseJobEntry(*entry);
    }
    
    // Parse cargo types
    if (auto* entry = file.getEntry("CARGO")) {
        parseCargoEntry(*entry);
    }
    
    // Parse unit types
    if (auto* entry = file.getEntry("UNIT")) {
        parseUnitEntry(*entry);
    }
    
    // Parse orders
    if (auto* entry = file.getEntry("ORDERS")) {
        parseOrderEntry(*entry);
    }

    // Parse actions
    if (auto* entry = file.getEntry("ACTIONS")) {
        parseNamedEntry(*entry, actions_);
    }

    // Parse value quality descriptors
    if (auto* entry = file.getEntry("VALUES")) {
        parseNamedEntry(*entry, values_);
    }

    // Parse attitude names
    if (auto* entry = file.getEntry("ATTITUDE")) {
        parseNamedEntry(*entry, attitudes_);
    }

    // Parse attitudinal modifiers
    if (auto* entry = file.getEntry("ATTITUDINAL")) {
        parseNamedEntry(*entry, attitudinals_);
    }
    
    // Parse civilization levels
    if (auto* entry = file.getEntry("LEVELS")) {
        parseLevelsEntry(*entry);
    }
    
    // Parse tribes
    if (auto* entry = file.getEntry("TRIBES")) {
        parseTribeEntry(*entry);
    }
    
    // Parse founding father categories
    if (auto* entry = file.getEntry("FOUNDING")) {
        parseFoundingCategoryEntry(*entry);
    }
    
    // Parse founding fathers list
    if (auto* entry = file.getEntry("FATHERS")) {
        parseFathersListEntry(*entry);
    }

    // Parse text/UI colors
    if (auto* entry = file.getEntry("COLORS")) {
        parseColorsEntry(*entry);
    }
    
    return true;
}

const Country* GameData::getCountryByIndex(int index) const {
    if (index < 0 || index >= static_cast<int>(countries_.size())) {
        return nullptr;
    }
    return &countries_[index];
}

const ProfessionInfo* GameData::getProfessionByIndex(int index) const {
    if (index < 0 || index >= static_cast<int>(professions_.size())) {
        return nullptr;
    }
    return &professions_[index];
}

const CargoTypeInfo* GameData::getCargoByIndex(int index) const {
    if (index < 0 || index >= static_cast<int>(cargos_.size())) {
        return nullptr;
    }
    return &cargos_[index];
}

const UnitTypeInfo* GameData::getUnitByIndex(int index) const {
    if (index < 0 || index >= static_cast<int>(units_.size())) {
        return nullptr;
    }
    return &units_[index];
}

const TribeType* GameData::getTribeByIndex(int index) const {
    if (index < 0 || index >= static_cast<int>(tribes_.size())) {
        return nullptr;
    }
    return &tribes_[index];
}

const DifficultyLevel* GameData::getDifficultyLevel(int index) const {
    if (index < 0 || index >= static_cast<int>(difficultyLevels_.size())) {
        return nullptr;
    }
    return &difficultyLevels_[index];
}

bool GameData::loadGameText(const std::string& path,
                            const std::vector<std::string>& overlayPaths,
                            bool loadCompanionExt) {
    TextParser parser;
    const auto overlays = resolveOverlayPaths(path, overlayPaths, loadCompanionExt);
    gameText_ = parser.parseFileWithOverlays(path, overlays);
    return !gameText_.getEntries().empty();
}

bool GameData::loadPedia(const std::string& path,
                         const std::vector<std::string>& overlayPaths,
                         bool loadCompanionExt) {
    TextParser parser;
    const auto overlays = resolveOverlayPaths(path, overlayPaths, loadCompanionExt);
    pedia_ = parser.parseFileWithOverlays(path, overlays);
    
    // Load founding father descriptions from PEDIA
    for (size_t i = 0; i < foundingFathers_.size(); ++i) {
        foundingFathers_[i].description.clear();
        foundingFathers_[i].effect.clear();
        std::string entryName = "FATHER" + std::to_string(i);
        if (auto* entry = pedia_.getEntry(entryName)) {
            bool inEffect = false;
            
            for (size_t lineIdx = 0; lineIdx < entry->lines.size(); ++lineIdx) {
                const auto& line = entry->lines[lineIdx];
                std::string text = line.getPlainText();
                if (text.empty()) {
                    continue;
                }
                if (lineIdx > 0) {
                    for (const auto& span : line.spans) {
                        if (span.emphasized) {
                            inEffect = true;
                            break;
                        }
                    }
                }
                if (inEffect) {
                    foundingFathers_[i].effect += text + " ";
                } else {
                    foundingFathers_[i].description += text + " ";
                }
            }
        }
    }
    
    return !pedia_.getEntries().empty();
}

bool GameData::loadLabels(const std::string& path,
                          const std::vector<std::string>& overlayPaths,
                          bool loadCompanionExt) {
    TextParser parser;
    const auto overlays = resolveOverlayPaths(path, overlayPaths, loadCompanionExt);
    labels_ = parser.parseFileWithOverlays(path, overlays);
    return !labels_.getEntries().empty();
}

bool GameData::loadMenu(const std::string& path,
                        const std::vector<std::string>& overlayPaths,
                        bool loadCompanionExt) {
    TextParser parser;
    const auto overlays = resolveOverlayPaths(path, overlayPaths, loadCompanionExt);
    menu_ = parser.parseFileWithOverlays(path, overlays);
    return !menu_.getEntries().empty();
}

void GameData::parseTerrainEntry(const TextEntry& entry, std::vector<TerrainType>& terrains, bool forested) {
    for (const auto& row : entry.tableRows) {
        if (row.size() >= 14) {
            TerrainType terrain;
            terrain.name = row[0];
            terrain.movementCost = parseInt(row[1]);
            terrain.defensiveBonus = parseInt(row[2]);
            terrain.improvementCost = parseInt(row[3]);
            terrain.value = parseInt(row[4]);
            terrain.forested = forested;
            
            terrain.yield.farmer = parseInt(row[5]);
            terrain.yield.sugarPlanter = parseInt(row[6]);
            terrain.yield.tobaccoPlanter = parseInt(row[7]);
            terrain.yield.cottonPlanter = parseInt(row[8]);
            terrain.yield.furTrapper = parseInt(row[9]);
            terrain.yield.lumberjack = parseInt(row[10]);
            terrain.yield.oreMiner = parseInt(row[11]);
            terrain.yield.silverMiner = parseInt(row[12]);
            terrain.yield.fisherman = parseInt(row[13]);
            
            terrains.push_back(terrain);
        }
    }
}

void GameData::parseResourceEntry(const TextEntry& entry) {
    for (const auto& row : entry.tableRows) {
        if (row.size() >= 2) {
            ResourceType resource;
            resource.name = row[0];
            resource.bonusValue = parseInt(row[1]);
            resources_.push_back(resource);
        }
    }
}

void GameData::parseCountryEntries(const TextFile& file) {
    // Get country names and colors
    std::vector<std::pair<std::string, int>> countryData;
    if (auto* entry = file.getEntry("COUNTRY")) {
        for (const auto& row : entry->tableRows) {
            if (row.size() >= 2) {
                countryData.push_back({row[0], parseInt(row[1])});
            }
        }
    }
    
    // Get nationalities
    std::vector<std::string> nationalities;
    if (auto* entry = file.getEntry("NATIONALITY")) {
        for (const auto& line : entry->lines) {
            std::string text = line.getPlainText();
            if (!text.empty()) {
                nationalities.push_back(text);
            }
        }
    }
    
    // Get abbreviations
    std::vector<std::string> abbrevs;
    if (auto* entry = file.getEntry("NATIONABBREV")) {
        for (const auto& line : entry->lines) {
            std::string text = line.getPlainText();
            if (!text.empty()) {
                abbrevs.push_back(text);
            }
        }
    }
    
    // Get home ports
    std::vector<std::string> ports;
    if (auto* entry = file.getEntry("HOMEPORT")) {
        for (const auto& line : entry->lines) {
            std::string text = line.getPlainText();
            if (!text.empty()) {
                ports.push_back(text);
            }
        }
    }
    
    // Get colony names
    std::vector<std::string> colonyNames;
    if (auto* entry = file.getEntry("COLONYNAME")) {
        for (const auto& line : entry->lines) {
            std::string text = line.getPlainText();
            if (!text.empty()) {
                colonyNames.push_back(text);
            }
        }
    }
    
    // Get independent names
    std::vector<std::string> independentNames;
    if (auto* entry = file.getEntry("INDEPENDENT")) {
        for (const auto& line : entry->lines) {
            std::string text = line.getPlainText();
            if (!text.empty()) {
                independentNames.push_back(text);
            }
        }
    }
    
    // Get mission prefixes
    std::vector<std::string> missions;
    if (auto* entry = file.getEntry("MISSION")) {
        for (const auto& line : entry->lines) {
            std::string text = line.getPlainText();
            if (!text.empty()) {
                missions.push_back(text);
            }
        }
    }
    
    // Combine all data
    for (size_t i = 0; i < countryData.size(); ++i) {
        Country country;
        country.name = countryData[i].first;
        country.colorIndex = countryData[i].second;
        
        if (i < nationalities.size()) country.nationality = nationalities[i];
        if (i < abbrevs.size()) country.abbreviation = abbrevs[i];
        if (i < ports.size()) country.homePort = ports[i];
        if (i < colonyNames.size()) country.colonyName = colonyNames[i];
        if (i < independentNames.size()) country.independentName = independentNames[i];
        if (i < missions.size()) country.missionPrefix = missions[i];
        
        countries_.push_back(country);
    }
}

void GameData::parseBuildingEntry(const TextEntry& entry) {
    for (const auto& row : entry.tableRows) {
        if (row.size() >= 6) {
            BuildingType building;
            building.name = row[0];
            building.cost = parseInt(row[1]);
            building.toolsRequired = parseInt(row[2]) * 10;  // File stores *10
            building.size = parseInt(row[3]);
            building.minColonyPop = parseInt(row[4]);
            building.upkeep = parseInt(row[5]);
            buildings_.push_back(building);
        }
    }
}

void GameData::parseJobEntry(const TextEntry& entry) {
    for (const auto& row : entry.tableRows) {
        if (row.size() >= 4) {
            ProfessionInfo job;
            job.name = row[0];
            job.expertTitle = row[1];
            job.studentLevel = parseInt(row[2]);
            job.europeCost = parseInt(row[3]);
            professions_.push_back(job);
        }
    }
}

void GameData::parseCargoEntry(const TextEntry& entry) {
    // First, handle table rows (cargo types with economic data)
    for (const auto& row : entry.tableRows) {
        if (row.size() >= 9) {
            CargoTypeInfo cargo;
            cargo.name = row[0];
            cargo.startPriceLow = parseInt(row[1]);
            cargo.startPriceHigh = parseInt(row[2]);
            cargo.priceLow = parseInt(row[3]);
            cargo.priceHigh = parseInt(row[4]);
            cargo.burden = parseInt(row[5]);
            cargo.rise = parseInt(row[6]);
            cargo.fall = parseInt(row[7]);
            cargo.attrition = parseInt(row[8]);
            if (row.size() >= 10) {
                cargo.volatility = parseInt(row[9]);
            }
            cargos_.push_back(cargo);
        }
    }
    
    // Then handle non-tradeable items (single names without numbers)
    for (const auto& line : entry.lines) {
        std::string text = line.getPlainText();
        // Skip empty lines and lines that look like they have commas (table data)
        if (!text.empty() && text.find(',') == std::string::npos) {
            CargoTypeInfo cargo;
            cargo.name = text;
            cargo.tradeable = false;
            cargos_.push_back(cargo);
        }
    }
}

void GameData::parseUnitEntry(const TextEntry& entry) {
    for (const auto& row : entry.tableRows) {
        if (row.size() >= 12) {
            UnitTypeInfo unit;
            unit.name = row[0];
            unit.iconIndex = parseInt(row[1]);
            unit.movement = parseInt(row[2]);
            unit.attack = parseInt(row[3]);
            unit.combat = parseInt(row[4]);
            unit.cargo = parseInt(row[5]);
            unit.size = parseInt(row[6]);
            unit.cost = parseInt(row[7]);
            unit.toolsRequired = parseInt(row[8]);
            unit.gunsRequired = parseInt(row[9]);
            unit.hullStrength = parseInt(row[10]);
            
            // Parse role flags - remove any trailing comment
            std::string roleStr = trimComment(row[11]);
            parseRoleFlags(roleStr, unit);
            if (unit.hullStrength > 0) {
                unit.isNaval = true;
            }
            
            units_.push_back(unit);
        }
    }
}

void GameData::parseOrderEntry(const TextEntry& entry) {
    auto addRow = [&](const std::vector<std::string>& row) {
        if (row.size() >= 2) {
            UnitOrderInfo order;
            order.name = row[0];
            if (!row[1].empty()) {
                order.shortcut = row[1][0];
            }
            orders_.push_back(order);
        }
    };
    if (!entry.tableRows.empty()) {
        for (const auto& row : entry.tableRows) {
            addRow(row);
        }
        return;
    }
    for (const auto& line : entry.lines) {
        std::string plain = TextParser::trim(line.getPlainText());
        if (plain.empty() || plain.find(',') == std::string::npos) continue;
        addRow(TextParser::parseTableRow(plain));
    }
}

void GameData::parseTribeEntry(const TextEntry& entry) {
    for (const auto& row : entry.tableRows) {
        if (row.size() >= 5) {
            TribeType tribe;
            tribe.pluralName = row[0];
            tribe.singularName = row[1];
            tribe.treasureType = row[2];
            tribe.techLevel = parseInt(row[3]);
            tribe.colorIndex = parseInt(row[4]);
            tribes_.push_back(tribe);
        }
    }
}

void GameData::parseLevelsEntry(const TextEntry& entry) {
    auto addRow = [&](const std::vector<std::string>& row) {
        if (row.size() >= 3) {
            CivLevel level;
            level.name = row[0];
            level.settlementName = row[1];
            level.settlementPlural = row[2];
            civLevels_.push_back(level);
        }
    };
    if (!entry.tableRows.empty()) {
        for (const auto& row : entry.tableRows) {
            addRow(row);
        }
        return;
    }
    for (const auto& line : entry.lines) {
        std::string plain = TextParser::trim(line.getPlainText());
        if (plain.empty() || plain.find(',') == std::string::npos) continue;
        addRow(TextParser::parseTableRow(plain));
    }
}

void GameData::parseFoundingCategoryEntry(const TextEntry& entry) {
    for (const auto& line : entry.lines) {
        std::string text = line.getPlainText();
        if (!text.empty()) {
            fatherCategories_.push_back(text);
        }
    }
}

void GameData::parseFathersListEntry(const TextEntry& entry) {
    for (const auto& row : entry.tableRows) {
        if (row.size() >= 5) {
            FoundingFather father;
            father.name = row[0];
            int categoryIndex = parseInt(row[1]);
            if (categoryIndex >= 0 && categoryIndex <= 5) {
                father.category = static_cast<FoundingFatherCategory>(categoryIndex);
            }
            father.weight1500 = parseInt(row[2]);
            father.weight1600 = parseInt(row[3]);
            father.weight1700 = parseInt(row[4]);
            foundingFathers_.push_back(father);
        }
    }
}

void GameData::parseClassEntry(const TextEntry& entry) {
    for (const auto& row : entry.tableRows) {
        if (row.size() >= 2) {
            EuropeanClass ec;
            ec.name = row[0];
            ec.transportCost = parseInt(row[1]);
            europeanClasses_.push_back(ec);
        }
    }
}

void GameData::parseDifficultyEntry(const TextEntry& entry) {
    for (const auto& line : entry.lines) {
        std::string text = line.getPlainText();
        if (!text.empty()) {
            DifficultyLevel diff;
            diff.name = text;
            difficultyLevels_.push_back(diff);
        }
    }
}

void GameData::parseNamedEntry(const TextEntry& entry, std::vector<NamedEntry>& entries) {
    for (const auto& line : entry.lines) {
        std::string text = line.getPlainText();
        if (!text.empty()) {
            entries.push_back(NamedEntry{.name = std::move(text)});
        }
    }
}

void GameData::parseColorsEntry(const TextEntry& entry) {
    const std::vector<std::vector<std::string>>* rows = &entry.tableRows;
    if (rows->empty()) {
        return;
    }

    const auto& row = rows->front();
    if (row.size() < 9) {
        return;
    }

    TextColors colors;
    colors.basic = parseInt(row[0]);
    colors.highlight = parseInt(row[1]);
    colors.grey = parseInt(row[2]);
    colors.enhance = parseInt(row[3]);
    colors.shadow = parseInt(row[4]);
    colors.selected = parseInt(row[5]);
    colors.border0 = parseInt(row[6]);
    colors.border1 = parseInt(row[7]);
    colors.border2 = parseInt(row[8]);
    textColors_ = colors;
}

void GameData::parseScenarioEntry(const TextEntry& entry) {
    for (const auto& row : entry.tableRows) {
        if (row.size() >= 11) {
            Scenario scenario;
            scenario.mapFile = row[0];
            scenario.startX = parseInt(row[1]);
            scenario.startY = parseInt(row[2]);

            // Explicit startX, startY followed by 4 (x, y) pairs
            for (int i = 0; i < 4 && (3 + i * 2 + 1) < static_cast<int>(row.size()); ++i) {
                scenario.nationPositions[i] = {
                    parseInt(row[3 + i * 2]),
                    parseInt(row[4 + i * 2])
                };
            }

            scenarios_.push_back(scenario);
        } else if (row.size() >= 9) {
            Scenario scenario;
            scenario.mapFile = row[0];

            // Standard NAMES.TXT @SCENARIO format: mapFile + 4 (x, y) nation pairs
            for (int i = 0; i < 4; ++i) {
                scenario.nationPositions[i] = {
                    parseInt(row[1 + i * 2]),
                    parseInt(row[2 + i * 2])
                };
            }
            scenario.startX = scenario.nationPositions[0].first;
            scenario.startY = scenario.nationPositions[0].second;

            scenarios_.push_back(scenario);
        }
    }
}

const TerrainType* GameData::getTerrain(const std::string& name) const {
    for (const auto& t : unforestedTerrain_) {
        if (t.name == name) return &t;
    }
    for (const auto& t : forestedTerrain_) {
        if (t.name == name) return &t;
    }
    for (const auto& t : otherTerrain_) {
        if (t.name == name) return &t;
    }
    return nullptr;
}

const Country* GameData::getCountry(const std::string& name) const {
    for (const auto& c : countries_) {
        if (c.name == name) return &c;
    }
    return nullptr;
}

const Country* GameData::getCountryByNationality(const std::string& nationality) const {
    for (const auto& c : countries_) {
        if (c.nationality == nationality) return &c;
    }
    return nullptr;
}

const BuildingType* GameData::getBuilding(const std::string& name) const {
    for (const auto& b : buildings_) {
        if (b.name == name) return &b;
    }
    return nullptr;
}

const ProfessionInfo* GameData::getProfession(const std::string& name) const {
    for (const auto& p : professions_) {
        if (p.name == name) return &p;
    }
    return nullptr;
}

const CargoTypeInfo* GameData::getCargo(const std::string& name) const {
    for (const auto& c : cargos_) {
        if (c.name == name) return &c;
    }
    return nullptr;
}

const UnitTypeInfo* GameData::getUnit(const std::string& name) const {
    for (const auto& u : units_) {
        if (u.name == name) return &u;
    }
    return nullptr;
}

std::string GameData::getSeasonName(int season) const {
    if (season >= 0 && season < static_cast<int>(seasons_.size())) {
        return seasons_[season];
    }
    return "";
}

const TextEntry* GameData::getGameEntry(const std::string& name) const {
    return gameText_.getEntry(name);
}

const TextEntry* GameData::getLabelEntry(const std::string& name) const {
    return labels_.getEntry(name);
}

bool GameData::hasGameEntry(const std::string& name) const {
    return gameText_.hasEntry(name);
}

bool GameData::hasLabelSection(const std::string& name) const {
    return labels_.hasEntry(name);
}

std::vector<std::string> GameData::getLabelSectionLines(const std::string& name) const {
    std::vector<std::string> lines;
    const auto* entry = labels_.getEntry(name);
    if (!entry) {
        return lines;
    }

    lines.reserve(entry->lines.size());
    for (const auto& line : entry->lines) {
        lines.push_back(line.getPlainText());
    }
    return lines;
}

bool GameData::loadColonyText(const std::string& path,
                              const std::vector<std::string>& overlayPaths,
                              bool loadCompanionExt) {
    colonyNamesByNation_.clear();
    std::ifstream file(path);
    if (!file.is_open()) {
        return false;
    }

    std::string line;
    std::optional<Nation> currentNation;

    while (std::getline(file, line)) {
        std::string trimmed = TextParser::trim(line);
        if (trimmed.empty() || trimmed[0] == ';') {
            continue;
        }
        if (trimmed[0] == '@') {
            const std::string tag = toUpperAscii(TextParser::trim(trimmed.substr(1)));
            if (tag == "STOP" || tag == "END") {
                currentNation.reset();
                if (tag == "END") {
                    break;
                }
            } else {
                currentNation = parseColonyNationTag(tag);
            }
            continue;
        }

        if (currentNation.has_value()) {
            std::string name = stripColonyYear(trimmed);
            if (!name.empty()) {
                colonyNamesByNation_[*currentNation].push_back(std::move(name));
            }
        }
    }

    const auto overlays = resolveOverlayPaths(path, overlayPaths, loadCompanionExt);
    for (const auto& overlayPath : overlays) {
        std::error_code ec;
        if (overlayPath.empty() || !std::filesystem::exists(overlayPath, ec)) {
            continue;
        }
        std::ifstream ov(overlayPath);
        if (!ov.is_open()) {
            continue;
        }

        std::optional<Nation> ovNation;
        bool isInheritMode = false;
        bool overrideCleared = false;
        PatchOperation pendingOp = PatchOperation::Append;
        std::string pendingTarget;
        int groupId = 0;
        int lastGroupId = -1;
        size_t nextInsertIdx = 0;

        while (std::getline(ov, line)) {
            std::string trimmed = TextParser::trim(line);
            if (trimmed.empty() || trimmed[0] == ';') {
                continue;
            }
            if (trimmed[0] == '@') {
                const std::string directive = TextParser::trim(trimmed.substr(1));
                const std::string upper = toUpperAscii(directive);
                if (upper == "END") {
                    break;
                }
                if (upper == "STOP") {
                    ovNation.reset();
                    continue;
                }
                if (auto nation = parseColonyNationTag(upper)) {
                    ovNation = nation;
                    isInheritMode = false;
                    overrideCleared = false;
                    pendingOp = PatchOperation::Append;
                    pendingTarget.clear();
                    groupId = 0;
                    lastGroupId = -1;
                    continue;
                }
                if (!ovNation.has_value()) {
                    continue;
                }
                if (upper == "OVERRIDE") {
                    isInheritMode = false;
                    if (!overrideCleared) {
                        colonyNamesByNation_[*ovNation].clear();
                        overrideCleared = true;
                    }
                    pendingOp = PatchOperation::Append;
                    pendingTarget.clear();
                    lastGroupId = -1;
                    continue;
                }
                if (upper == "INHERIT" || upper == "APPEND") {
                    isInheritMode = true;
                    pendingOp = PatchOperation::Append;
                    pendingTarget.clear();
                    ++groupId;
                    continue;
                }

                const size_t eqPos = directive.find('=');
                if (eqPos != std::string::npos) {
                    const std::string key = toLowerAscii(TextParser::trim(directive.substr(0, eqPos)));
                    const std::string val = TextParser::trim(directive.substr(eqPos + 1));
                    if (key == "insert") {
                        isInheritMode = true;
                        pendingOp = PatchOperation::InsertAt;
                        pendingTarget = val;
                        ++groupId;
                    } else if (key == "before") {
                        isInheritMode = true;
                        pendingOp = PatchOperation::InsertBefore;
                        pendingTarget = val;
                        ++groupId;
                    } else if (key == "after") {
                        isInheritMode = true;
                        pendingOp = PatchOperation::InsertAfter;
                        pendingTarget = val;
                        ++groupId;
                    } else if (key == "replace") {
                        isInheritMode = true;
                        pendingOp = PatchOperation::Replace;
                        pendingTarget = val;
                        ++groupId;
                    } else if (key == "remove") {
                        isInheritMode = true;
                        auto& names = colonyNamesByNation_[*ovNation];
                        if (auto idx = findColonyNameTarget(names, val)) {
                            names.erase(names.begin() + static_cast<std::ptrdiff_t>(*idx));
                            if (*idx < nextInsertIdx) {
                                --nextInsertIdx;
                            }
                        }
                        pendingOp = PatchOperation::Append;
                        pendingTarget.clear();
                        ++groupId;
                    }
                }
                continue;
            }

            if (!ovNation.has_value()) {
                continue;
            }
            std::string name = stripColonyYear(trimmed);
            if (name.empty()) {
                continue;
            }
            if (!isInheritMode && !overrideCleared) {
                colonyNamesByNation_[*ovNation].clear();
                overrideCleared = true;
            }
            auto& names = colonyNamesByNation_[*ovNation];
            if (pendingOp == PatchOperation::Replace) {
                if (auto idx = findColonyNameTarget(names, pendingTarget)) {
                    names[*idx] = std::move(name);
                }
                pendingOp = PatchOperation::Append;
                pendingTarget.clear();
                lastGroupId = -1;
            } else if (pendingOp == PatchOperation::Append) {
                names.push_back(std::move(name));
                lastGroupId = -1;
            } else {
                size_t pos = names.size();
                if (lastGroupId == groupId && groupId > 0) {
                    pos = std::min(nextInsertIdx, names.size());
                } else if (pendingOp == PatchOperation::InsertAt) {
                    const bool digitsOnly = !pendingTarget.empty() &&
                        std::all_of(pendingTarget.begin(), pendingTarget.end(),
                                    [](unsigned char ch) { return std::isdigit(ch) != 0; });
                    if (digitsOnly) {
                        try {
                            pos = std::min(static_cast<size_t>(std::stoul(pendingTarget)), names.size());
                        } catch (...) {
                            pos = names.size();
                        }
                    }
                } else if (pendingOp == PatchOperation::InsertBefore) {
                    if (auto idx = findColonyNameTarget(names, pendingTarget)) {
                        pos = *idx;
                    }
                } else if (pendingOp == PatchOperation::InsertAfter) {
                    if (auto idx = findColonyNameTarget(names, pendingTarget)) {
                        pos = *idx + 1;
                    }
                }
                names.insert(names.begin() + static_cast<std::ptrdiff_t>(pos), std::move(name));
                lastGroupId = groupId;
                nextInsertIdx = pos + 1;
            }
        }
    }

    TextParser parser;
    colonyText_ = parser.parseFileWithOverlays(path, overlays);

    return !colonyNamesByNation_.empty();
}

bool GameData::loadWoodcutText(const std::string& path,
                               const std::vector<std::string>& overlayPaths,
                               bool loadCompanionExt) {
    woodcutText_ = TextFile();
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        return true;
    }
    TextParser parser;
    const auto overlays = resolveOverlayPaths(path, overlayPaths, loadCompanionExt);
    woodcutText_ = parser.parseFileWithOverlays(path, overlays);
    return !woodcutText_.getEntries().empty();
}

std::vector<std::string> GameData::getColonyNames(Nation nation) const {
    auto it = colonyNamesByNation_.find(nation);
    if (it != colonyNamesByNation_.end()) {
        return it->second;
    }
    return {};
}

std::string GameData::getSuggestedColonyName(const std::vector<std::string>& existingColonyNames, Nation nation) const {
    auto names = getColonyNames(nation);
    for (const auto& candidate : names) {
        bool inUse = false;
        for (const auto& existing : existingColonyNames) {
            if (existing.size() == candidate.size()) {
                bool match = true;
                for (size_t i = 0; i < existing.size(); ++i) {
                    if (std::tolower(static_cast<unsigned char>(existing[i])) != 
                        std::tolower(static_cast<unsigned char>(candidate[i]))) {
                        match = false;
                        break;
                    }
                }
                if (match) {
                    inUse = true;
                    break;
                }
            }
        }
        if (!inUse) {
            return candidate;
        }
    }

    // Fallback if all predefined historical names are in active use
    std::string base = "New Settlement";
    switch (nation) {
        case Nation::English: base = "New Town"; break;
        case Nation::French:  base = "Nouveau Port"; break;
        case Nation::Spanish: base = "Nueva Villa"; break;
        case Nation::Dutch:   base = "Nieuw Dorp"; break;
        default: break;
    }
    return base + " " + std::to_string(existingColonyNames.size() + 1);
}

bool GameData::loadTribeDispersal(const std::string& path,
                                  const std::vector<std::string>& overlayPaths,
                                  bool loadCompanionExt) {
    for (auto& vec : tribeDispersal_) {
        vec.clear();
    }

    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        // Optional data file in synthetic asset-less test fixtures
        return true;
    }

    TextParser parser;
    const auto overlays = resolveOverlayPaths(path, overlayPaths, loadCompanionExt);
    TextFile file = parser.parseFileWithOverlays(path, overlays);

    for (const auto& entry : file.getEntries()) {
        const std::string tag = toUpperAscii(entry.name);
        if (tag == "STOP" || tag == "END") {
            continue;
        }

        int tribeIdx = -1;
        for (int t = 0; t < static_cast<int>(tribes_.size()) && t < NUM_INDIAN_NATIONS; ++t) {
            if (toUpperAscii(tribes_[t].singularName) == tag ||
                toUpperAscii(tribes_[t].pluralName) == tag) {
                tribeIdx = t;
                break;
            }
        }
        if (tribeIdx < 0 || tribeIdx >= NUM_INDIAN_NATIONS) {
            continue;
        }

        for (const auto& row : entry.tableRows) {
            if (row.size() >= 2) {
                const int x = parseInt(TextParser::trim(row[0]), -1);
                const int y = parseInt(TextParser::trim(trimComment(row[1])), -1);
                if (x >= 0 && y >= 0) {
                    tribeDispersal_[tribeIdx].emplace_back(x, y);
                }
            }
        }
    }

    return true;
}

const std::vector<std::pair<int, int>>& GameData::getTribeDispersal(int tribeIndex) const {
    static const std::vector<std::pair<int, int>> kEmpty;
    if (tribeIndex < 0 || tribeIndex >= NUM_INDIAN_NATIONS) {
        return kEmpty;
    }
    return tribeDispersal_[tribeIndex];
}


} // namespace Colonize
