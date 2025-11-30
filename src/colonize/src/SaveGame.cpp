#include "colonize/SaveGame.h"
#include <fstream>
#include <cstring>

namespace Colonize {

// ============================================================================
// String Constants
// ============================================================================

static const char* DIFFICULTY_NAMES[] = {
    "Discoverer",
    "Explorer",
    "Conquistador",
    "Governor",
    "Viceroy"
};

static const char* NATION_NAMES[] = {
    "English",
    "French",
    "Spanish",
    "Dutch"
};

static const char* INDIAN_NATION_NAMES[] = {
    "Inca",
    "Aztec",
    "Arawak",
    "Iroquois",
    "Cherokee",
    "Apache",
    "Sioux",
    "Tupi"
};

static const char* UNIT_TYPE_NAMES[] = {
    "Colonist",
    "Soldier",
    "Pioneer",
    "Missionary",
    "Dragoon",
    "Scout",
    "Tory Regular",
    "Continental Cavalry",
    "Tory Cavalry",
    "Continental Army",
    "Treasure",
    "Artillery",
    "Wagon Train",
    "Caravel",
    "Merchantman",
    "Galleon",
    "Privateer",
    "Frigate",
    "Man-O-War",
    "Brave",
    "Armed Brave",
    "Mounted Brave",
    "Mounted Warrior"
};

static const char* PROFESSION_NAMES[] = {
    "Expert Farmer",
    "Master Sugar Planter",
    "Master Tobacco Planter",
    "Master Cotton Planter",
    "Expert Fur Trapper",
    "Expert Lumberjack",
    "Expert Ore Miner",
    "Expert Silver Miner",
    "Expert Fisherman",
    "Master Distiller",
    "Master Tobacconist",
    "Master Weaver",
    "Master Fur Trader",
    "Master Carpenter",
    "Master Blacksmith",
    "Master Gunsmith",
    "Firebrand Preacher",
    "Elder Statesman",
    "(Student)",
    "(Free Colonist)",
    "Hardy Pioneer",
    "Veteran Soldier",
    "Jesuit Missionary",
    "Seasoned Scout",
    "Veteran Dragoon",
    "Indentured Servant"
};

static const char* CARGO_NAMES[] = {
    "Food",
    "Sugar",
    "Tobacco",
    "Cotton",
    "Furs",
    "Lumber",
    "Ore",
    "Silver",
    "Horses",
    "Rum",
    "Cigars",
    "Cloth",
    "Coats",
    "Trade Goods",
    "Tools",
    "Muskets"
};

// ============================================================================
// SaveGame Implementation
// ============================================================================

bool SaveGame::load(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return false;
    }
    
    // Read header
    file.read(reinterpret_cast<char*>(&header_), sizeof(SaveGameHeader));
    if (!file) {
        return false;
    }
    
    // Validate signature
    if (std::strncmp(header_.signature, "COLONIZE", 8) != 0) {
        return false;
    }
    
    // Validate counts
    if (header_.unitCount > MAX_UNITS ||
        header_.colonyCount > MAX_COLONIES ||
        header_.tribeCount > MAX_TRIBES) {
        return false;
    }
    
    // Read player data
    file.read(reinterpret_cast<char*>(players_.data()), sizeof(PlayerData) * NUM_NATIONS);
    if (!file) {
        return false;
    }
    
    // Read other section
    file.read(reinterpret_cast<char*>(&other_), sizeof(OtherData));
    if (!file) {
        return false;
    }
    
    // Read colonies
    colonies_.resize(header_.colonyCount);
    if (header_.colonyCount > 0) {
        file.read(reinterpret_cast<char*>(colonies_.data()), sizeof(ColonyData) * header_.colonyCount);
        if (!file) {
            return false;
        }
    }
    
    // Read units
    units_.resize(header_.unitCount);
    if (header_.unitCount > 0) {
        file.read(reinterpret_cast<char*>(units_.data()), sizeof(UnitData) * header_.unitCount);
        if (!file) {
            return false;
        }
    }
    
    // Read nations
    file.read(reinterpret_cast<char*>(nations_.data()), sizeof(NationData) * NUM_NATIONS);
    if (!file) {
        return false;
    }
    
    // Read tribes
    tribes_.resize(header_.tribeCount);
    if (header_.tribeCount > 0) {
        file.read(reinterpret_cast<char*>(tribes_.data()), sizeof(TribeData) * header_.tribeCount);
        if (!file) {
            return false;
        }
    }
    
    // Read Indian relations
    file.read(reinterpret_cast<char*>(indianRelations_.data()), sizeof(IndianRelationsData) * NUM_INDIAN_NATIONS);
    if (!file) {
        return false;
    }
    
    // Read stuff section
    file.read(reinterpret_cast<char*>(&stuff_), sizeof(StuffData));
    if (!file) {
        return false;
    }
    
    // Read map
    file.read(reinterpret_cast<char*>(&map_), sizeof(MapData));
    if (!file) {
        return false;
    }
    
    // Read tail section
    file.read(reinterpret_cast<char*>(&tail_), sizeof(TailData));
    if (!file) {
        return false;
    }
    
    // Read trade routes
    file.read(reinterpret_cast<char*>(tradeRoutes_.data()), sizeof(TradeRouteData) * MAX_TRADE_ROUTES);
    // Trade routes are optional, so don't fail if we can't read them all
    
    return true;
}

bool SaveGame::save(const std::string& path) const {
    std::ofstream file(path, std::ios::binary);
    if (!file) {
        return false;
    }
    
    // Update header counts
    SaveGameHeader headerCopy = header_;
    headerCopy.colonyCount = static_cast<uint16_t>(colonies_.size());
    headerCopy.unitCount = static_cast<uint16_t>(units_.size());
    headerCopy.tribeCount = static_cast<uint16_t>(tribes_.size());
    
    // Write header
    file.write(reinterpret_cast<const char*>(&headerCopy), sizeof(SaveGameHeader));
    if (!file) {
        return false;
    }
    
    // Write player data
    file.write(reinterpret_cast<const char*>(players_.data()), sizeof(PlayerData) * NUM_NATIONS);
    if (!file) {
        return false;
    }
    
    // Write other section
    file.write(reinterpret_cast<const char*>(&other_), sizeof(OtherData));
    if (!file) {
        return false;
    }
    
    // Write colonies
    if (!colonies_.empty()) {
        file.write(reinterpret_cast<const char*>(colonies_.data()), sizeof(ColonyData) * colonies_.size());
        if (!file) {
            return false;
        }
    }
    
    // Write units
    if (!units_.empty()) {
        file.write(reinterpret_cast<const char*>(units_.data()), sizeof(UnitData) * units_.size());
        if (!file) {
            return false;
        }
    }
    
    // Write nations
    file.write(reinterpret_cast<const char*>(nations_.data()), sizeof(NationData) * NUM_NATIONS);
    if (!file) {
        return false;
    }
    
    // Write tribes
    if (!tribes_.empty()) {
        file.write(reinterpret_cast<const char*>(tribes_.data()), sizeof(TribeData) * tribes_.size());
        if (!file) {
            return false;
        }
    }
    
    // Write Indian relations
    file.write(reinterpret_cast<const char*>(indianRelations_.data()), sizeof(IndianRelationsData) * NUM_INDIAN_NATIONS);
    if (!file) {
        return false;
    }
    
    // Write stuff section
    file.write(reinterpret_cast<const char*>(&stuff_), sizeof(StuffData));
    if (!file) {
        return false;
    }
    
    // Write map
    file.write(reinterpret_cast<const char*>(&map_), sizeof(MapData));
    if (!file) {
        return false;
    }
    
    // Write tail section
    file.write(reinterpret_cast<const char*>(&tail_), sizeof(TailData));
    if (!file) {
        return false;
    }
    
    // Write trade routes
    file.write(reinterpret_cast<const char*>(tradeRoutes_.data()), sizeof(TradeRouteData) * MAX_TRADE_ROUTES);
    if (!file) {
        return false;
    }
    
    return true;
}

bool SaveGame::isValid() const {
    return std::strncmp(header_.signature, "COLONIZE", 8) == 0;
}

int SaveGame::findHumanPlayer() const {
    for (int i = 0; i < NUM_NATIONS; ++i) {
        if (players_[i].control == static_cast<uint8_t>(PlayerControl::Human)) {
            return i;
        }
    }
    return -1;
}

const ColonyData* SaveGame::getColony(int index) const {
    if (index >= 0 && index < static_cast<int>(colonies_.size())) {
        return &colonies_[index];
    }
    return nullptr;
}

ColonyData* SaveGame::getColony(int index) {
    if (index >= 0 && index < static_cast<int>(colonies_.size())) {
        return &colonies_[index];
    }
    return nullptr;
}

const UnitData* SaveGame::getUnit(int index) const {
    if (index >= 0 && index < static_cast<int>(units_.size())) {
        return &units_[index];
    }
    return nullptr;
}

UnitData* SaveGame::getUnit(int index) {
    if (index >= 0 && index < static_cast<int>(units_.size())) {
        return &units_[index];
    }
    return nullptr;
}

MapTile SaveGame::getTile(int layer, int x, int y) const {
    if (layer >= 0 && layer < 4 &&
        x >= 0 && x < MAP_WIDTH &&
        y >= 0 && y < MAP_HEIGHT) {
        return map_.layer[layer][x + y * MAP_WIDTH];
    }
    MapTile empty{};
    return empty;
}

void SaveGame::setTile(int layer, int x, int y, MapTile tile) {
    if (layer >= 0 && layer < 4 &&
        x >= 0 && x < MAP_WIDTH &&
        y >= 0 && y < MAP_HEIGHT) {
        map_.layer[layer][x + y * MAP_WIDTH] = tile;
    }
}

// ============================================================================
// String Conversion Functions
// ============================================================================

const char* getDifficultyName(Difficulty difficulty) {
    int index = static_cast<int>(difficulty);
    if (index >= 0 && index < 5) {
        return DIFFICULTY_NAMES[index];
    }
    return "Unknown";
}

const char* getNationName(Nation nation) {
    return getNationName(static_cast<int>(nation));
}

const char* getNationName(int nationIndex) {
    if (nationIndex >= 0 && nationIndex < NUM_NATIONS) {
        return NATION_NAMES[nationIndex];
    }
    return "Unknown";
}

const char* getIndianNationName(IndianNation nation) {
    return getIndianNationName(static_cast<int>(nation));
}

const char* getIndianNationName(int nationIndex) {
    if (nationIndex >= 0 && nationIndex < NUM_INDIAN_NATIONS) {
        return INDIAN_NATION_NAMES[nationIndex];
    }
    return "Unknown";
}

const char* getUnitTypeName(UnitType type) {
    return getUnitTypeName(static_cast<int>(type));
}

const char* getUnitTypeName(int typeIndex) {
    if (typeIndex >= 0 && typeIndex < static_cast<int>(sizeof(UNIT_TYPE_NAMES) / sizeof(UNIT_TYPE_NAMES[0]))) {
        return UNIT_TYPE_NAMES[typeIndex];
    }
    return "Unknown";
}

const char* getProfessionName(Profession profession) {
    return getProfessionName(static_cast<int>(profession));
}

const char* getProfessionName(int professionIndex) {
    if (professionIndex >= 0 && professionIndex < static_cast<int>(sizeof(PROFESSION_NAMES) / sizeof(PROFESSION_NAMES[0]))) {
        return PROFESSION_NAMES[professionIndex];
    }
    return "Unknown";
}

const char* getCargoName(CargoType cargo) {
    return getCargoName(static_cast<int>(cargo));
}

const char* getCargoName(int cargoIndex) {
    if (cargoIndex >= 0 && cargoIndex < NUM_CARGO_TYPES) {
        return CARGO_NAMES[cargoIndex];
    }
    return "Unknown";
}

} // namespace Colonize
