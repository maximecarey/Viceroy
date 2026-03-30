#include "colonize/SaveGame.h"
#include <fstream>
#include <cstring>

namespace Colonize {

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

} // namespace Colonize
