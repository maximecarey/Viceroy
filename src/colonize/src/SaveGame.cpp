#include "colonize/SaveGame.h"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace Colonize {

// ============================================================================
// SaveGame Implementation
// ============================================================================

bool SaveGame::load(const std::string& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        return false;
    }

    const std::streamoff fileSize = file.tellg();
    file.seekg(0, std::ios::beg);
    return loadFromStream(file, fileSize);
}

bool SaveGame::loadFromStream(std::istream& file, std::streamoff fileSize) {
    if (!file || fileSize < static_cast<std::streamoff>(sizeof(SaveGameHeader))) {
        return false;
    }

    SaveGame tmp;

    // Read header
    file.read(reinterpret_cast<char*>(&tmp.header_), sizeof(SaveGameHeader));
    if (!file) {
        return false;
    }

    // Validate signature
    if (std::strncmp(tmp.header_.signature, "COLONIZE", 8) != 0) {
        return false;
    }

    // Validate counts and dynamic map bounds
    if (tmp.header_.unitCount > MAX_UNITS ||
        tmp.header_.colonyCount > MAX_COLONIES ||
        tmp.header_.tribeCount > MAX_TRIBES ||
        tmp.header_.tradeRouteCount > MAX_TRADE_ROUTES) {
        return false;
    }

    if (tmp.header_.mapSizeX < MIN_MAP_WIDTH || tmp.header_.mapSizeY < MIN_MAP_HEIGHT ||
        tmp.header_.mapSizeX > MAX_MAP_WIDTH || tmp.header_.mapSizeY > MAX_MAP_HEIGHT) {
        return false;
    }

    // Verify expected fixed + dynamic payload size before allocating vectors/map
    const uint64_t mapLayerBytes =
        static_cast<uint64_t>(tmp.header_.mapSizeX) * static_cast<uint64_t>(tmp.header_.mapSizeY);
    const uint64_t expectedMinSize =
        sizeof(SaveGameHeader) +
        sizeof(PlayerData) * NUM_NATIONS +
        sizeof(OtherData) +
        static_cast<uint64_t>(tmp.header_.colonyCount) * sizeof(ColonyData) +
        static_cast<uint64_t>(tmp.header_.unitCount) * sizeof(UnitData) +
        sizeof(NationData) * NUM_NATIONS +
        static_cast<uint64_t>(tmp.header_.tribeCount) * sizeof(TribeData) +
        sizeof(IndianRelationsData) * NUM_INDIAN_NATIONS +
        sizeof(StuffData) +
        mapLayerBytes * 4 +
        sizeof(TailData) +
        static_cast<uint64_t>(tmp.header_.tradeRouteCount) * sizeof(TradeRouteData);
    if (static_cast<uint64_t>(fileSize) < expectedMinSize) {
        return false;
    }

    // Read player data
    file.read(reinterpret_cast<char*>(tmp.players_.data()), sizeof(PlayerData) * NUM_NATIONS);
    if (!file) {
        return false;
    }

    // Read other section
    file.read(reinterpret_cast<char*>(&tmp.other_), sizeof(OtherData));
    if (!file) {
        return false;
    }

    // Read colonies
    tmp.colonies_.resize(tmp.header_.colonyCount);
    if (tmp.header_.colonyCount > 0) {
        file.read(reinterpret_cast<char*>(tmp.colonies_.data()), sizeof(ColonyData) * tmp.header_.colonyCount);
        if (!file) {
            return false;
        }
    }

    // Read units
    tmp.units_.resize(tmp.header_.unitCount);
    if (tmp.header_.unitCount > 0) {
        file.read(reinterpret_cast<char*>(tmp.units_.data()), sizeof(UnitData) * tmp.header_.unitCount);
        if (!file) {
            return false;
        }
    }

    // Read nations
    file.read(reinterpret_cast<char*>(tmp.nations_.data()), sizeof(NationData) * NUM_NATIONS);
    if (!file) {
        return false;
    }

    // Read tribes
    tmp.tribes_.resize(tmp.header_.tribeCount);
    if (tmp.header_.tribeCount > 0) {
        file.read(reinterpret_cast<char*>(tmp.tribes_.data()), sizeof(TribeData) * tmp.header_.tribeCount);
        if (!file) {
            return false;
        }
    }

    // Read Indian relations
    file.read(reinterpret_cast<char*>(tmp.indianRelations_.data()), sizeof(IndianRelationsData) * NUM_INDIAN_NATIONS);
    if (!file) {
        return false;
    }

    // Read stuff section
    file.read(reinterpret_cast<char*>(&tmp.stuff_), sizeof(StuffData));
    if (!file) {
        return false;
    }

    // Read map dynamically according to tmp.header_.mapSizeX x tmp.header_.mapSizeY
    tmp.map_.resize(tmp.header_.mapSizeX, tmp.header_.mapSizeY);
    for (int l = 0; l < 4; ++l) {
        file.read(reinterpret_cast<char*>(tmp.map_.layer[l].data()),
                  static_cast<std::streamsize>(tmp.map_.layer[l].size()));
        if (!file) {
            return false;
        }
    }

    // Read tail section
    file.read(reinterpret_cast<char*>(&tmp.tail_), sizeof(TailData));
    if (!file) {
        return false;
    }

    // Zero trade routes before optional read so short trailing sections never leave garbage
    std::memset(tmp.tradeRoutes_.data(), 0, sizeof(TradeRouteData) * MAX_TRADE_ROUTES);
    file.read(reinterpret_cast<char*>(tmp.tradeRoutes_.data()), sizeof(TradeRouteData) * MAX_TRADE_ROUTES);
    if (tmp.header_.tradeRouteCount > 0) {
        const std::streamsize bytesRead = file.gcount();
        const std::streamsize requiredBytes =
            static_cast<std::streamsize>(tmp.header_.tradeRouteCount * sizeof(TradeRouteData));
        if (bytesRead < requiredBytes) {
            return false;
        }
    }

    *this = std::move(tmp);
    return true;
}

bool SaveGame::save(const std::string& path) const {
    if (path.empty()) {
        return false;
    }
    if (colonies_.size() > MAX_COLONIES ||
        units_.size() > MAX_UNITS ||
        tribes_.size() > MAX_TRIBES ||
        header_.tradeRouteCount > MAX_TRADE_ROUTES) {
        return false;
    }
    if (map_.width < MIN_MAP_WIDTH || map_.height < MIN_MAP_HEIGHT ||
        map_.width > MAX_MAP_WIDTH || map_.height > MAX_MAP_HEIGHT) {
        return false;
    }
    const size_t expectedLayerSize = static_cast<size_t>(map_.width) * static_cast<size_t>(map_.height);
    for (int l = 0; l < 4; ++l) {
        if (map_.layer[l].size() != expectedLayerSize) {
            return false;
        }
    }

    const std::string tmpPath = path + ".tmp";
    {
        std::ofstream file(tmpPath, std::ios::binary | std::ios::trunc);
        if (!file) {
            return false;
        }

        // Update header counts & map dimensions
        SaveGameHeader headerCopy = header_;
        headerCopy.colonyCount = static_cast<uint16_t>(colonies_.size());
        headerCopy.unitCount = static_cast<uint16_t>(units_.size());
        headerCopy.tribeCount = static_cast<uint16_t>(tribes_.size());
        headerCopy.mapSizeX = static_cast<uint16_t>(map_.width);
        headerCopy.mapSizeY = static_cast<uint16_t>(map_.height);

        // Write header
        file.write(reinterpret_cast<const char*>(&headerCopy), sizeof(SaveGameHeader));
        // Write player data
        file.write(reinterpret_cast<const char*>(players_.data()), sizeof(PlayerData) * NUM_NATIONS);
        // Write other section
        file.write(reinterpret_cast<const char*>(&other_), sizeof(OtherData));
        // Write colonies
        if (!colonies_.empty()) {
            file.write(reinterpret_cast<const char*>(colonies_.data()), sizeof(ColonyData) * colonies_.size());
        }
        // Write units
        if (!units_.empty()) {
            file.write(reinterpret_cast<const char*>(units_.data()), sizeof(UnitData) * units_.size());
        }
        // Write nations
        file.write(reinterpret_cast<const char*>(nations_.data()), sizeof(NationData) * NUM_NATIONS);
        // Write tribes
        if (!tribes_.empty()) {
            file.write(reinterpret_cast<const char*>(tribes_.data()), sizeof(TribeData) * tribes_.size());
        }
        // Write Indian relations
        file.write(reinterpret_cast<const char*>(indianRelations_.data()), sizeof(IndianRelationsData) * NUM_INDIAN_NATIONS);
        // Write stuff section
        file.write(reinterpret_cast<const char*>(&stuff_), sizeof(StuffData));
        // Write map dynamically according to map_.width x map_.height
        for (int l = 0; l < 4; ++l) {
            file.write(reinterpret_cast<const char*>(map_.layer[l].data()),
                       static_cast<std::streamsize>(map_.layer[l].size()));
        }
        // Write tail section
        file.write(reinterpret_cast<const char*>(&tail_), sizeof(TailData));
        // Write trade routes
        file.write(reinterpret_cast<const char*>(tradeRoutes_.data()), sizeof(TradeRouteData) * MAX_TRADE_ROUTES);
        file.flush();
        if (!file.good()) {
            file.close();
            std::error_code ec;
            std::filesystem::remove(tmpPath, ec);
            return false;
        }
    }

    std::error_code ec;
    std::filesystem::rename(tmpPath, path, ec);
    if (ec) {
        std::filesystem::remove(tmpPath, ec);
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
    return map_.get(layer, x, y);
}

void SaveGame::setTile(int layer, int x, int y, MapTile tile) {
    map_.set(layer, x, y, tile);
}

} // namespace Colonize
