#include "GameState.h"
#include "models/Colony.h"
#include "UnitActionSystem.h"
#include "game/TurnSystem.h"
#include "game/TradeRouteSystem.h"
#include "colonize/GameData.h"
#include "colonize/Map.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Viceroy {

namespace {

// Assigns connected-component region IDs across a tile grid matching water vs land.
std::vector<int> buildConnectedComponents(const Colonize::MapData& map, bool matchWater) {
    const int w = std::max(1, map.width);
    const int h = std::max(1, map.height);
    std::vector<int> comp(static_cast<size_t>(w) * static_cast<size_t>(h), -1);
    std::queue<int> q;
    int nextId = 0;

    static const int kDx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    static const int kDy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            if (comp[idx] >= 0) continue;
            const uint8_t tFull = map.get(0, x, y).full;
            const bool isWater = Colonize::isWaterTile(tFull);
            if (!matchWater && (Colonize::isArcticTile(tFull) || y == 0 || y == h - 1)) continue;
            if (isWater != matchWater) continue;

            const int id = nextId++;
            comp[idx] = id;
            q.push(static_cast<int>(idx));
            while (!q.empty()) {
                const int cur = q.front();
                q.pop();
                const int cx = cur % w;
                const int cy = cur / w;
                for (int d = 0; d < 8; ++d) {
                    const int nx = cx + kDx[d];
                    const int ny = cy + kDy[d];
                    if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
                    const size_t nIdx = static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx);
                    if (comp[nIdx] >= 0) continue;
                    const uint8_t nFull = map.get(0, nx, ny).full;
                    const bool nWater = Colonize::isWaterTile(nFull);
                    if (!matchWater && (Colonize::isArcticTile(nFull) || ny == 0 || ny == h - 1)) continue;
                    if (nWater != matchWater) continue;
                    comp[nIdx] = id;
                    q.push(static_cast<int>(nIdx));
                }
            }
        }
    }
    return comp;
}

bool isInnerMapTile(int x, int y, int w, int h) {
    return x >= 1 && x < w - 1 && y >= 1 && y < h - 1;
}

uint8_t normalizeTribeOwner(uint8_t nation) {
    return (nation >= 4 && nation < 12) ? nation : static_cast<uint8_t>(4 + (nation & 7));
}

bool isNavalShipType(uint8_t type) {
    return type >= static_cast<uint8_t>(Colonize::UnitType::Caravel) &&
           type <= static_cast<uint8_t>(Colonize::UnitType::ManOWar);
}

bool isValidTileChainGroup(
    const std::vector<Colonize::UnitData>& units,
    const std::vector<int>& group
) {
    if (group.empty()) {
        return true;
    }
    if (group.size() == 1) {
        const auto& tc = units[group[0]].transportChain;
        return tc.prevUnitIdx == -1 && tc.nextUnitIdx == -1;
    }

    std::unordered_set<int> members(group.begin(), group.end());
    int head = -1;
    int headCount = 0;

    for (int idx : group) {
        const int16_t prv = units[idx].transportChain.prevUnitIdx;
        const int16_t nxt = units[idx].transportChain.nextUnitIdx;
        if (prv != -1) {
            if (prv == idx || members.count(prv) == 0 ||
                units[prv].transportChain.nextUnitIdx != idx) {
                return false;
            }
        } else {
            head = idx;
            ++headCount;
        }
        if (nxt != -1) {
            if (nxt == idx || members.count(nxt) == 0 ||
                units[nxt].transportChain.prevUnitIdx != idx) {
                return false;
            }
        }
    }

    if (headCount != 1 || head < 0) {
        return false;
    }

    std::unordered_set<int> visited;
    int cur = head;
    while (cur != -1 && visited.size() <= group.size()) {
        if (!visited.insert(cur).second) {
            return false;
        }
        cur = units[cur].transportChain.nextUnitIdx;
    }
    return visited.size() == group.size();
}

struct ExpectedDosMapFlags {
    std::vector<uint8_t> hasUnit;
    std::vector<uint8_t> hasSettlement;
    std::vector<int8_t> owner;
};

ExpectedDosMapFlags computeExpectedDosMapFlags(
    int w,
    int h,
    const std::vector<Colonize::ColonyData>& colonies,
    const std::vector<Colonize::TribeData>& tribes,
    const std::vector<Colonize::UnitData>& units
) {
    ExpectedDosMapFlags out;
    if (w <= 0 || h <= 0) {
        return out;
    }
    const size_t total = static_cast<size_t>(w) * static_cast<size_t>(h);
    out.hasUnit.assign(total, 0);
    out.hasSettlement.assign(total, 0);
    out.owner.assign(total, -1);

    for (const auto& col : colonies) {
        if (static_cast<int>(col.x) < w && static_cast<int>(col.y) < h) {
            const size_t idx = static_cast<size_t>(col.y) * static_cast<size_t>(w) +
                               static_cast<size_t>(col.x);
            out.hasSettlement[idx] = 1;
            out.owner[idx] = static_cast<int8_t>(col.nation & 0x0F);
        }
    }
    for (const auto& tr : tribes) {
        if (static_cast<int>(tr.x) < w && static_cast<int>(tr.y) < h) {
            const size_t idx = static_cast<size_t>(tr.y) * static_cast<size_t>(w) +
                               static_cast<size_t>(tr.x);
            out.hasSettlement[idx] = 1;
            out.owner[idx] = static_cast<int8_t>(normalizeTribeOwner(tr.nation));
        }
    }
    for (const auto& u : units) {
        if (u.type == 0xFF || u.isInEuropeOrTransit()) {
            continue;
        }
        const int ux = static_cast<int>(u.x);
        const int uy = static_cast<int>(u.y);
        if (isInnerMapTile(ux, uy, w, h)) {
            const size_t idx = static_cast<size_t>(uy) * static_cast<size_t>(w) +
                               static_cast<size_t>(ux);
            out.hasUnit[idx] = 1;
            if (out.owner[idx] < 0) {
                out.owner[idx] = static_cast<int8_t>(u.owner & 0x0F);
            }
        }
    }
    return out;
}

std::unordered_map<uint16_t, std::vector<int>> groupActiveUnitsByCoord(
    const std::vector<Colonize::UnitData>& units
) {
    std::unordered_map<uint16_t, std::vector<int>> groups;
    for (size_t i = 0; i < units.size(); ++i) {
        const auto& u = units[i];
        if (u.type == 0xFF) {
            continue;
        }
        const uint16_t key = static_cast<uint16_t>((static_cast<uint16_t>(u.x) << 8) | u.y);
        groups[key].push_back(static_cast<int>(i));
    }
    return groups;
}

} // namespace

// Default leader names for each nation
static const char* DEFAULT_LEADER_NAMES[] = {
    "Walter Raleigh",    // English
    "Jacques Cartier",   // French
    "Christopher Columbus", // Spanish
    "Michiel De Ruyter"  // Dutch
};

static const char* NATION_NAMES[] = {
    "England",
    "France", 
    "Spain",
    "Netherlands"
};

// Starting gold for the human player based on difficulty (VICEROY.EXE:0x36584..0x365b4, 0x363c4..0x363d4)
static const uint32_t STARTING_GOLD[] = {
    1000,  // Discoverer
    300,   // Explorer
    0,     // Conquistador
    0,     // Governor
    0      // Viceroy
};

GameState::GameState() {
    _header.cheatViewingNation = -1;
    _header.kingRefNation = -1;
    _header.interventionAllyNation = -1;
    _header.secondaryForeignNation = -1;
    for (int i = 0; i < Colonize::NUM_FOUNDING_FATHERS; ++i) {
        _header.foundingFather[i] = -1;
    }
    for (int i = 0; i < Colonize::NUM_NATIONS; ++i) {
        _nations[i].nextFoundingFather = -1;
        _nations[i].crossesNeeded = 10;
    }
    _header.colonyReportOptions.reportWhenColonistsTrained = 1;
    _header.colonyReportOptions.reportFoodShortages = 1;
    _header.colonyReportOptions.reportRawMaterialsShortages = 1;
    _header.colonyReportOptions.reportToolsNeededForProduction = 1;
    _header.colonyReportOptions.reportInefficientGovernment = 1;
    _header.colonyReportOptions.reportNewCargosAvailable = 1;
    _header.colonyReportOptions.reportSonsOfLibertyMembership = 1;
    _header.colonyReportOptions.reportRebelMajorities = 1;

    // Default sound options (matches DOS COLONY*.SAV tut2 bits 1..3)
    _header.tut2.backgroundMusic = 1;
    _header.tut2.eventMusic = 1;
    _header.tut2.soundEffects = 1;
}

std::unique_ptr<GameState> GameState::createNewGame(
    Colonize::Difficulty difficulty,
    Colonize::Nation nation,
    const std::string& leaderName,
    int mapWidth,
    int mapHeight,
    bool initializeEmptyMap
) {
    auto state = std::make_unique<GameState>();
    
    state->initializeNewGameHeader(difficulty);
    state->_header.currentNation = static_cast<int16_t>(nation);
    state->_header.viewingNation = static_cast<int16_t>(nation);
    state->_header.humanNation = static_cast<int16_t>(nation);
    state->initializePlayers(nation, leaderName);
    state->initializeNations(difficulty);
    state->resizeMap(mapWidth, mapHeight);
    if (initializeEmptyMap) {
        state->generateEmptyOceanMap();
        state->recomputeTailConnectivity();
        state->refreshDosSummaryTables();
    }
    
    return state;
}

std::unique_ptr<GameState> GameState::loadFromSaveGame(const Colonize::SaveGame& save) {
    auto state = std::make_unique<GameState>();
    
    // Copy all data from save game
    state->_header = save.getHeader();
    state->_players = save.getPlayers();
    state->_other = save.getOther();
    state->_nations = save.getNations();
    state->_stuff = save.getStuff();
    state->_map = save.getMap();
    state->_tail = save.getTail();
    state->_tradeRoutes = save.getTradeRoutes();
    state->_indianRelations = save.getIndianRelations();
    
    // Copy vectors
    state->_units = save.getUnits();
    state->_colonies = save.getColonies();
    state->_tribes = save.getTribes();

    // Hydrate runtime-only Revolution bell trackers from NationData::libertyBellsTotal
    // without mutating any serialized structs so immediate load -> save stays byte-identical.
    const int human = state->getHumanPlayerIndex();
    const int humanIdx = (human >= 0 && human < Colonize::NUM_NATIONS) ? human : 0;
    const int bells = static_cast<int>(state->_nations[humanIdx].libertyBellsTotal);
    const int clampedDiff = std::clamp(static_cast<int>(state->_header.difficulty), 0, 4);
    if (state->isRevolution() && !state->isForeignInterventionOccurred()) {
        state->_postDeclarationBells = bells;
        state->_interventionBellsThreshold = 100 * (clampedDiff + 1);
    } else if (state->isRevolution() && state->isForeignInterventionOccurred()) {
        state->_postInterventionBells = bells;
    } else {
        state->_lastKingBuyBells = (bells / 100) * 100;
    }
    state->_dosStatsDirty = false;
    state->_tailConnectivityDirty = false;

    const auto& ext = save.getExtensions();
    state->_enforceClassicLimits = ext.enforceClassicLimits;
    state->_maxUnits = ext.maxUnits;
    state->_maxColonies = ext.maxColonies;
    state->_allowRiverNavigation = ext.allowRiverNavigation;
    state->_customBoolOptions = ext.customBoolOptions;
    state->_customIntOptions = ext.customIntOptions;
    state->_classicSavIncompatible =
        ext.classicSavIncompatible ||
        state->_units.size() > static_cast<size_t>(Colonize::MAX_UNITS) ||
        state->_colonies.size() > static_cast<size_t>(Colonize::MAX_COLONIES) ||
        state->_tribes.size() > static_cast<size_t>(Colonize::MAX_TRIBES) ||
        state->_map.width > Colonize::MAX_MAP_WIDTH ||
        state->_map.height > Colonize::MAX_MAP_HEIGHT;

    return state;
}

Colonize::SaveGame GameState::toSaveGame() const {
    Colonize::SaveGame save;
    
    save.setHeader(_header);
    save.setPlayers(_players);
    save.setOther(_other);
    save.setNations(_nations);
    save.setStuff(_stuff);
    save.setMap(_map);
    save.setTail(_tail);
    save.setTradeRoutes(_tradeRoutes);
    save.setIndianRelations(_indianRelations);
    
    save.setUnits(_units);
    save.setColonies(_colonies);
    save.setTribes(_tribes);

    Colonize::SaveExtensions ext;
    ext.classicSavIncompatible = _classicSavIncompatible;
    ext.enforceClassicLimits = _enforceClassicLimits;
    ext.maxUnits = _maxUnits;
    ext.maxColonies = _maxColonies;
    ext.allowRiverNavigation = _allowRiverNavigation;
    ext.customBoolOptions = _customBoolOptions;
    ext.customIntOptions = _customIntOptions;
    ext.hasExtensionBlock = !ext.isDefault();
    save.setExtensions(ext);
    
    return save;
}

bool GameState::isClassicSavIncompatible() const {
    if (_classicSavIncompatible ||
        _units.size() > static_cast<size_t>(Colonize::MAX_UNITS) ||
        _colonies.size() > static_cast<size_t>(Colonize::MAX_COLONIES) ||
        _tribes.size() > static_cast<size_t>(Colonize::MAX_TRIBES) ||
        _map.width < Colonize::MIN_MAP_WIDTH ||
        _map.height < Colonize::MIN_MAP_HEIGHT ||
        _map.width > Colonize::MAX_MAP_WIDTH ||
        _map.height > Colonize::MAX_MAP_HEIGHT ||
        hasNonDefaultExtensions()) {
        return true;
    }

    for (const auto& col : _colonies) {
        if (col.x > Colonize::MAX_MAP_WIDTH || col.y > Colonize::MAX_MAP_HEIGHT) {
            return true;
        }
    }
    for (const auto& u : _units) {
        if (u.gotoX > 255 || u.gotoY > 255 ||
            u.homeSettlementIdx < -128 || u.homeSettlementIdx > 127) {
            return true;
        }
        if (u.type == 0xFF) {
            if (u.x > 255 || u.y > 255) {
                return true;
            }
        } else if (!u.isInEuropeOrTransit() &&
                   (u.x > Colonize::MAX_MAP_WIDTH || u.y > Colonize::MAX_MAP_HEIGHT)) {
            return true;
        }
    }
    for (const auto& t : _tribes) {
        if (t.x > Colonize::MAX_MAP_WIDTH || t.y > Colonize::MAX_MAP_HEIGHT) {
            return true;
        }
    }
    for (const auto& n : _nations) {
        if (n.lastSeaLaneX > Colonize::MAX_MAP_WIDTH || n.lastSeaLaneY > Colonize::MAX_MAP_HEIGHT) {
            return true;
        }
    }
    for (const auto& r : _indianRelations) {
        if (r.capitalX > Colonize::MAX_MAP_WIDTH || r.capitalY > Colonize::MAX_MAP_HEIGHT) {
            return true;
        }
    }
    for (size_t r = 0; r < _header.tradeRouteCount && r < Colonize::MAX_TRADE_ROUTES; ++r) {
        const auto& route = _tradeRoutes[r];
        const size_t stops = std::min<size_t>(route.entries, 4);
        for (size_t s = 0; s < stops; ++s) {
            const uint16_t dest = route.entry[s].destination;
            if (dest >= Colonize::DOS_TRADE_ROUTE_DEST_EUROPE &&
                dest != Colonize::TRADE_ROUTE_DEST_EUROPE) {
                return true;
            }
        }
    }
    return false;
}

bool GameState::getCustomBoolOption(const std::string& key, bool defaultValue) const {
    auto it = _customBoolOptions.find(key);
    return (it != _customBoolOptions.end()) ? it->second : defaultValue;
}

void GameState::setCustomBoolOption(const std::string& key, bool value) {
    _customBoolOptions[key] = value;
}

int32_t GameState::getCustomIntOption(const std::string& key, int32_t defaultValue) const {
    auto it = _customIntOptions.find(key);
    return (it != _customIntOptions.end()) ? it->second : defaultValue;
}

void GameState::setCustomIntOption(const std::string& key, int32_t value) {
    _customIntOptions[key] = value;
}

bool GameState::hasNonDefaultExtensions() const {
    return !_enforceClassicLimits ||
           _maxUnits != static_cast<uint32_t>(Colonize::MAX_UNITS) ||
           _maxColonies != static_cast<uint32_t>(Colonize::MAX_COLONIES) ||
           _allowRiverNavigation ||
           !_customBoolOptions.empty() ||
           !_customIntOptions.empty();
}

void GameState::advanceTurn() {
    if (_gameData) {
        TurnSystem::advanceTurn(*this, *_gameData);
    } else {
        TurnSystem::advanceCalendar(*this);
    }
}

int GameState::getHumanPlayerIndex() const {
    for (int i = 0; i < Colonize::NUM_NATIONS; i++) {
        if (_players[i].control == static_cast<uint8_t>(Colonize::PlayerControl::Human)) {
            return i;
        }
    }
    return -1;
}

Colonize::Nation GameState::getHumanNation() const {
    int index = getHumanPlayerIndex();
    return index >= 0 ? static_cast<Colonize::Nation>(index) : Colonize::Nation::English;
}

std::string GameState::getNewWorldName(int nationIndex) const {
    if (nationIndex >= 0 && nationIndex < Colonize::NUM_NATIONS) {
        return std::string(_players[nationIndex].country);
    }
    return "";
}

void GameState::setNewWorldName(int nationIndex, const std::string& name) {
    if (nationIndex >= 0 && nationIndex < Colonize::NUM_NATIONS) {
        std::strncpy(_players[nationIndex].country, name.c_str(), 23);
        _players[nationIndex].country[23] = '\0';
    }
}

Colonize::PlayerControl GameState::getPlayerControl(int index) const {
    if (index < 0 || index >= Colonize::NUM_NATIONS) {
        return Colonize::PlayerControl::Withdrawn;
    }
    return static_cast<Colonize::PlayerControl>(_players[index].control);
}

void GameState::setPlayerControl(int index, Colonize::PlayerControl control) {
    if (index < 0 || index >= Colonize::NUM_NATIONS) {
        return;
    }
    _players[index].control = static_cast<uint8_t>(control);
}

int16_t GameState::getEuropeMarketVolume(int cargoIndex) const {
    if (cargoIndex < 0 || cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return 0;
    }
    return _header.europeMarketVolume[cargoIndex];
}

void GameState::setEuropeMarketVolume(int cargoIndex, int16_t value) {
    if (cargoIndex < 0 || cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return;
    }
    _header.europeMarketVolume[cargoIndex] = value;
}

uint8_t GameState::getRecruit(Colonize::Nation nation, int slotIndex) const {
    const int n = static_cast<int>(nation);
    if (n < 0 || n >= Colonize::NUM_NATIONS || slotIndex < 0 || slotIndex >= 3) {
        return 0;
    }
    return _nations[n].recruit[slotIndex];
}

void GameState::setRecruit(Colonize::Nation nation, int slotIndex, uint8_t recruitProfession) {
    const int n = static_cast<int>(nation);
    if (n < 0 || n >= Colonize::NUM_NATIONS || slotIndex < 0 || slotIndex >= 3) {
        return;
    }
    _nations[n].recruit[slotIndex] = recruitProfession;
}

uint8_t GameState::getEuroPrice(Colonize::Nation nation, Colonize::CargoType cargo) const {
    const int n = static_cast<int>(nation);
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (n < 0 || n >= Colonize::NUM_NATIONS || cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return 0;
    }
    return _nations[n].trade.euroPrice[cargoIndex];
}

void GameState::setEuroPrice(Colonize::Nation nation, Colonize::CargoType cargo, uint8_t value) {
    const int n = static_cast<int>(nation);
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (n < 0 || n >= Colonize::NUM_NATIONS || cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return;
    }
    _nations[n].trade.euroPrice[cargoIndex] = value;
}

int16_t GameState::getTradeCounterNr(Colonize::Nation nation, Colonize::CargoType cargo) const {
    const int n = static_cast<int>(nation);
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (n < 0 || n >= Colonize::NUM_NATIONS || cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return 0;
    }
    return _nations[n].trade.nr[cargoIndex];
}

void GameState::setTradeCounterNr(Colonize::Nation nation, Colonize::CargoType cargo, int16_t value) {
    const int n = static_cast<int>(nation);
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (n < 0 || n >= Colonize::NUM_NATIONS || cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return;
    }
    _nations[n].trade.nr[cargoIndex] = value;
}

int32_t GameState::getTradeGold(Colonize::Nation nation, Colonize::CargoType cargo) const {
    const int n = static_cast<int>(nation);
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (n < 0 || n >= Colonize::NUM_NATIONS || cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return 0;
    }
    return _nations[n].trade.gold[cargoIndex];
}

void GameState::setTradeGold(Colonize::Nation nation, Colonize::CargoType cargo, int32_t value) {
    const int n = static_cast<int>(nation);
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (n < 0 || n >= Colonize::NUM_NATIONS || cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return;
    }
    _nations[n].trade.gold[cargoIndex] = value;
}

int32_t GameState::getTradeTons(Colonize::Nation nation, Colonize::CargoType cargo) const {
    const int n = static_cast<int>(nation);
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (n < 0 || n >= Colonize::NUM_CARGO_TYPES || n < 0 || n >= Colonize::NUM_NATIONS) {
        return 0;
    }
    return _nations[n].trade.tons[cargoIndex];
}

void GameState::setTradeTons(Colonize::Nation nation, Colonize::CargoType cargo, int32_t value) {
    const int n = static_cast<int>(nation);
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (n < 0 || n >= Colonize::NUM_NATIONS || cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return;
    }
    _nations[n].trade.tons[cargoIndex] = value;
}

int32_t GameState::getTradeTons2(Colonize::Nation nation, Colonize::CargoType cargo) const {
    const int n = static_cast<int>(nation);
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (n < 0 || n >= Colonize::NUM_NATIONS || cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return 0;
    }
    return _nations[n].trade.tons2[cargoIndex];
}

void GameState::setTradeTons2(Colonize::Nation nation, Colonize::CargoType cargo, int32_t value) {
    const int n = static_cast<int>(nation);
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (n < 0 || n >= Colonize::NUM_NATIONS || cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return;
    }
    _nations[n].trade.tons2[cargoIndex] = value;
}

bool GameState::isCargoBoycotted(Colonize::Nation nation, Colonize::CargoType cargo) const {
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return false;
    }
    const auto mask = static_cast<uint16_t>(1u << cargoIndex);
    return (getBoycottBitmap(nation) & mask) != 0;
}

void GameState::setCargoBoycotted(Colonize::Nation nation, Colonize::CargoType cargo, bool boycotted) {
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return;
    }
    const auto mask = static_cast<uint16_t>(1u << cargoIndex);
    uint16_t bitmap = getBoycottBitmap(nation);
    if (boycotted) {
        bitmap = static_cast<uint16_t>(bitmap | mask);
    } else {
        bitmap = static_cast<uint16_t>(bitmap & ~mask);
    }
    setBoycottBitmap(nation, bitmap);
}

uint8_t GameState::getIndianRelation(Colonize::Nation nation, int tribeIndex) const {
    if (tribeIndex < 0 || tribeIndex >= Colonize::NUM_INDIAN_NATIONS) {
        return 0;
    }
    return _nations[static_cast<int>(nation)].indianRelation[tribeIndex];
}

void GameState::setIndianRelation(Colonize::Nation nation, int tribeIndex, uint8_t relation) {
    if (tribeIndex < 0 || tribeIndex >= Colonize::NUM_INDIAN_NATIONS) {
        return;
    }
    _nations[static_cast<int>(nation)].indianRelation[tribeIndex] = relation;
}

int16_t GameState::getNationRelation(int nationIndex) const {
    if (nationIndex < 0 || nationIndex >= Colonize::NUM_NATIONS) {
        return 0;
    }
    return _header.nationRelation[nationIndex];
}

void GameState::setNationRelation(int nationIndex, int16_t relation) {
    if (nationIndex < 0 || nationIndex >= Colonize::NUM_NATIONS) {
        return;
    }
    _header.nationRelation[nationIndex] = relation;
}

uint16_t GameState::getExpeditionaryForce(int unitTypeIndex) const {
    if (unitTypeIndex < 0 || unitTypeIndex >= 4) {
        return 0;
    }
    return _header.expeditionaryForce[unitTypeIndex];
}

void GameState::setExpeditionaryForce(int unitTypeIndex, uint16_t count) {
    if (unitTypeIndex < 0 || unitTypeIndex >= 4) {
        return;
    }
    _header.expeditionaryForce[unitTypeIndex] = count;
}

uint16_t GameState::getInterventionForce(int unitTypeIndex) const {
    if (unitTypeIndex < 0 || unitTypeIndex >= 4) {
        return 0;
    }
    return _header.interventionForce[unitTypeIndex];
}

void GameState::setInterventionForce(int unitTypeIndex, uint16_t count) {
    if (unitTypeIndex < 0 || unitTypeIndex >= 4) {
        return;
    }
    _header.interventionForce[unitTypeIndex] = count;
}

void GameState::setViewport(int x, int y) {
    const int clampedX = std::clamp(x, 0, std::max(0, _map.width - 1));
    const int clampedY = std::clamp(y, 0, std::max(0, _map.height - 1));
    _stuff.viewportX = static_cast<uint16_t>(clampedX);
    _stuff.viewportY = static_cast<uint16_t>(clampedY);
    const int human = getHumanPlayerIndex();
    if (human >= 0 && human < Colonize::NUM_NATIONS) {
        _other.nationViewport[human].viewportX = static_cast<int16_t>(clampedX);
        _other.nationViewport[human].viewportY = static_cast<int16_t>(clampedY);
    }
}

void GameState::setZoomLevel(int level) {
    const int clamped = std::clamp(level, 0, 3);
    _stuff.zoomLevel = static_cast<uint16_t>(clamped);
    const int human = getHumanPlayerIndex();
    if (human >= 0 && human < Colonize::NUM_NATIONS) {
        _other.nationViewport[human].zoomLevel = static_cast<int16_t>(clamped);
    }
}

const Colonize::IndianRelationsData* GameState::getIndianRelations(int tribeIndex) const {
    if (tribeIndex < 0 || tribeIndex >= Colonize::NUM_INDIAN_NATIONS) {
        return nullptr;
    }
    return &_indianRelations[tribeIndex];
}

Colonize::IndianRelationsData* GameState::getIndianRelations(int tribeIndex) {
    if (tribeIndex < 0 || tribeIndex >= Colonize::NUM_INDIAN_NATIONS) {
        return nullptr;
    }
    return &_indianRelations[tribeIndex];
}

int8_t GameState::getFoundingFatherOwner(int fatherIndex) const {
    if (fatherIndex < 0 || fatherIndex >= Colonize::NUM_FOUNDING_FATHERS) {
        return -1;
    }
    return _header.foundingFather[fatherIndex];
}

int8_t GameState::getFoundingFatherOwner(Colonize::FoundingFatherId father) const {
    return getFoundingFatherOwner(static_cast<int>(father));
}

bool GameState::hasFoundingFather(uint8_t nation, Colonize::FoundingFatherId father) const {
    return getFoundingFatherOwner(father) == static_cast<int8_t>(nation);
}

void GameState::setFoundingFatherOwner(int fatherIndex, int8_t nationIndex) {
    if (fatherIndex < 0 || fatherIndex >= Colonize::NUM_FOUNDING_FATHERS) {
        return;
    }
    _header.foundingFather[fatherIndex] = nationIndex;
    for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
        _nations[n].setFoundingFatherBit(fatherIndex, n == static_cast<int>(nationIndex));
    }
}

void GameState::setFoundingFatherOwner(Colonize::FoundingFatherId father, int8_t nationIndex) {
    setFoundingFatherOwner(static_cast<int>(father), nationIndex);
}

bool GameState::isWoodcutEventShown(int eventIndex) const {
    switch (eventIndex) {
        case 0: return _header.events.discoveryOfTheNewWorld != 0;
        case 1: return _header.events.buildingAColony != 0;
        case 2: return _header.events.meetingTheNatives != 0;
        case 3: return _header.events.theAztecEmpire != 0;
        case 4: return _header.events.theIncaNation != 0;
        case 5: return _header.events.discoveryOfThePacificOcean != 0;
        case 6: return _header.events.enteringIndianVillage != 0;
        case 7: return _header.events.theFountainOfYouth != 0;
        case 8: return _header.events.cargoFromTheNewWorld != 0;
        case 9: return _header.events.meetingFellowEuropeans != 0;
        case 10: return _header.events.colonyBurning != 0;
        case 11: return _header.events.colonyDestroyed != 0;
        case 12: return _header.events.indianRaid != 0;
        case 13: return _header.events.woodcut14 != 0;
        case 14: return _header.events.woodcut15 != 0;
        case 15: return _header.events.woodcut16 != 0;
        default: return false;
    }
}

void GameState::setWoodcutEventShown(int eventIndex, bool shown) {
    const auto value = static_cast<uint16_t>(shown ? 1 : 0);
    switch (eventIndex) {
        case 0: _header.events.discoveryOfTheNewWorld = value; break;
        case 1: _header.events.buildingAColony = value; break;
        case 2: _header.events.meetingTheNatives = value; break;
        case 3: _header.events.theAztecEmpire = value; break;
        case 4: _header.events.theIncaNation = value; break;
        case 5: _header.events.discoveryOfThePacificOcean = value; break;
        case 6: _header.events.enteringIndianVillage = value; break;
        case 7: _header.events.theFountainOfYouth = value; break;
        case 8: _header.events.cargoFromTheNewWorld = value; break;
        case 9: _header.events.meetingFellowEuropeans = value; break;
        case 10: _header.events.colonyBurning = value; break;
        case 11: _header.events.colonyDestroyed = value; break;
        case 12: _header.events.indianRaid = value; break;
        case 13: _header.events.woodcut14 = value; break;
        case 14: _header.events.woodcut15 = value; break;
        case 15: _header.events.woodcut16 = value; break;
        default: break;
    }
}

void GameState::resizeMap(int width, int height) {
    const int w = std::clamp(width, Colonize::MIN_MAP_WIDTH, Colonize::MAX_MAP_WIDTH);
    const int h = std::clamp(height, Colonize::MIN_MAP_HEIGHT, Colonize::MAX_MAP_HEIGHT);
    _map.resize(w, h);
    _header.mapSizeX = static_cast<uint16_t>(w);
    _header.mapSizeY = static_cast<uint16_t>(h);
    _dosStatsDirty = true;
    _tailConnectivityDirty = true;
}

void GameState::setMapData(const Colonize::MapData& map) {
    const int w = std::clamp(map.width, Colonize::MIN_MAP_WIDTH, Colonize::MAX_MAP_WIDTH);
    const int h = std::clamp(map.height, Colonize::MIN_MAP_HEIGHT, Colonize::MAX_MAP_HEIGHT);
    const size_t expected = static_cast<size_t>(w) * static_cast<size_t>(h);
    bool exactMatch = (w == map.width && h == map.height);
    if (exactMatch) {
        for (int l = 0; l < 4; ++l) {
            if (map.layer[l].size() != expected) {
                exactMatch = false;
                break;
            }
        }
    }
    if (exactMatch) {
        _map = map;
    } else {
        Colonize::MapData validated(w, h);
        const int copyW = std::min(w, std::max(0, map.width));
        const int copyH = std::min(h, std::max(0, map.height));
        for (int l = 0; l < 4; ++l) {
            for (int y = 0; y < copyH; ++y) {
                for (int x = 0; x < copyW; ++x) {
                    const size_t srcIdx = static_cast<size_t>(y) * static_cast<size_t>(map.width) + static_cast<size_t>(x);
                    if (srcIdx < map.layer[l].size()) {
                        validated.set(l, x, y, map.layer[l][srcIdx]);
                    }
                }
            }
        }
        _map = std::move(validated);
    }
    _header.mapSizeX = static_cast<uint16_t>(_map.width);
    _header.mapSizeY = static_cast<uint16_t>(_map.height);
    _dosStatsDirty = true;
    _tailConnectivityDirty = true;
}

Colonize::MapTile GameState::getTile(int layer, int x, int y) const {
    return _map.get(layer, x, y);
}

void GameState::setTile(int layer, int x, int y, Colonize::MapTile tile) {
    _map.set(layer, x, y, tile);
    _dosStatsDirty = true;
    if (layer == 0) {
        _tailConnectivityDirty = true;
    }
}

const Colonize::UnitData* GameState::getUnit(int index) const {
    if (index < 0 || index >= static_cast<int>(_units.size())) {
        return nullptr;
    }
    return &_units[index];
}

Colonize::UnitData* GameState::getUnit(int index) {
    if (index < 0 || index >= static_cast<int>(_units.size())) {
        return nullptr;
    }
    return &_units[index];
}

int GameState::addUnit(const Colonize::UnitData& unit) {
    if (!canCreateUnit()) {
        return -1;
    }
    _units.push_back(unit);
    if (_units.size() > static_cast<size_t>(Colonize::MAX_UNITS)) {
        _classicSavIncompatible = true;
    }
    _header.unitCount = static_cast<uint16_t>(_units.size());
    if (unit.type != 0xFF && !unit.isInEuropeOrTransit()) {
        updateUnitLayer1Bit(unit.x, unit.y);
    }
    _dosStatsDirty = true;
    return static_cast<int>(_units.size()) - 1;
}

void GameState::removeUnit(int index) {
    if (index < 0 || index >= static_cast<int>(_units.size())) {
        return;
    }

    // 1. Relink the transport chain of the unit being removed
    const auto& removedUnit = _units[index];
    const int oldX = static_cast<int>(removedUnit.x);
    const int oldY = static_cast<int>(removedUnit.y);
    const bool wasOnMap = (removedUnit.type != 0xFF && !removedUnit.isInEuropeOrTransit());
    const bool wasIndian = (removedUnit.type != 0xFF && removedUnit.owner >= Colonize::NUM_NATIONS);
    const int homeVillageIdx = static_cast<int>(removedUnit.homeSettlementIdx);
    int16_t prevIdx = removedUnit.transportChain.prevUnitIdx;
    int16_t nextIdx = removedUnit.transportChain.nextUnitIdx;

    if (prevIdx >= 0 && prevIdx < static_cast<int16_t>(_units.size()) && prevIdx != index) {
        _units[prevIdx].transportChain.nextUnitIdx = nextIdx;
    }
    if (nextIdx >= 0 && nextIdx < static_cast<int16_t>(_units.size()) && nextIdx != index) {
        _units[nextIdx].transportChain.prevUnitIdx = prevIdx;
    }

    // 2. Erase the unit
    _units.erase(_units.begin() + index);
    _header.unitCount = static_cast<uint16_t>(_units.size());
    if (wasOnMap) {
        updateUnitLayer1Bit(oldX, oldY);
    }
    if (wasIndian && homeVillageIdx >= 0 && homeVillageIdx < static_cast<int>(_tribes.size())) {
        bool hasRemainingBrave = false;
        for (const auto& u : _units) {
            if (u.type != 0xFF && u.owner >= Colonize::NUM_NATIONS &&
                static_cast<int>(u.homeSettlementIdx) == homeVillageIdx) {
                hasRemainingBrave = true;
                break;
            }
        }
        if (!hasRemainingBrave) {
            _tribes[homeVillageIdx].state.needsBrave = 1;
        }
    }

    // 3. Shift down any transport chain references pointing past the removed index
    for (auto& u : _units) {
        if (u.transportChain.nextUnitIdx == index) {
            u.transportChain.nextUnitIdx = (nextIdx >= 0) ? (nextIdx > index ? nextIdx - 1 : nextIdx) : -1;
        } else if (u.transportChain.nextUnitIdx > index) {
            u.transportChain.nextUnitIdx--;
        }

        if (u.transportChain.prevUnitIdx == index) {
            u.transportChain.prevUnitIdx = (prevIdx >= 0) ? (prevIdx > index ? prevIdx - 1 : prevIdx) : -1;
        } else if (u.transportChain.prevUnitIdx > index) {
            u.transportChain.prevUnitIdx--;
        }
    }

    // 4. Maintain active unit invariant
    const int currentActive = getActiveUnitIndex();
    if (currentActive == index) {
        setActiveUnitIndex(-1);
    } else if (currentActive > index) {
        setActiveUnitIndex(currentActive - 1);
    }
    _dosStatsDirty = true;
}

const Colonize::ColonyData* GameState::getColony(int index) const {
    if (index < 0 || index >= static_cast<int>(_colonies.size())) {
        return nullptr;
    }
    return &_colonies[index];
}

Colonize::ColonyData* GameState::getColony(int index) {
    if (index < 0 || index >= static_cast<int>(_colonies.size())) {
        return nullptr;
    }
    return &_colonies[index];
}

int GameState::getColonyIndexAt(int x, int y) const {
    for (size_t i = 0; i < _colonies.size(); ++i) {
        if (_colonies[i].x == x && _colonies[i].y == y) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

const Colonize::ColonyData* GameState::getColonyAt(int x, int y) const {
    int idx = getColonyIndexAt(x, y);
    return (idx >= 0) ? &_colonies[idx] : nullptr;
}

Colonize::ColonyData* GameState::getColonyAt(int x, int y) {
    int idx = getColonyIndexAt(x, y);
    return (idx >= 0) ? &_colonies[idx] : nullptr;
}

int GameState::getTribeIndexAt(int x, int y) const {
    for (size_t i = 0; i < _tribes.size(); ++i) {
        if (_tribes[i].x == x && _tribes[i].y == y) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

const Colonize::TribeData* GameState::getTribeAt(int x, int y) const {
    int idx = getTribeIndexAt(x, y);
    return (idx >= 0) ? &_tribes[idx] : nullptr;
}

Colonize::TribeData* GameState::getTribeAt(int x, int y) {
    int idx = getTribeIndexAt(x, y);
    return (idx >= 0) ? &_tribes[idx] : nullptr;
}

int GameState::addColony(const Colonize::ColonyData& colony) {
    if (!canCreateColony()) {
        return -1;
    }
    _colonies.push_back(colony);
    if (_colonies.size() > static_cast<size_t>(Colonize::MAX_COLONIES)) {
        _classicSavIncompatible = true;
    }
    _header.colonyCount = static_cast<uint16_t>(_colonies.size());
    updateSettlementLayer1Bit(colony.x, colony.y);
    _dosStatsDirty = true;
    return static_cast<int>(_colonies.size()) - 1;
}

void GameState::removeColony(int index) {
    if (index < 0 || index >= static_cast<int>(_colonies.size())) {
        return;
    }
    const int oldX = static_cast<int>(_colonies[index].x);
    const int oldY = static_cast<int>(_colonies[index].y);
    _colonies.erase(_colonies.begin() + index);
    _header.colonyCount = static_cast<uint16_t>(_colonies.size());
    for (auto& u : _units) {
        if (u.type != 0xFF && u.owner < Colonize::NUM_NATIONS) {
            if (u.homeSettlementIdx == index) {
                u.homeSettlementIdx = -1;
            } else if (u.homeSettlementIdx > index) {
                --u.homeSettlementIdx;
            }
        }
    }
    TradeRouteSystem::onColonyRemoved(*this, index);
    updateSettlementLayer1Bit(oldX, oldY);
    _dosStatsDirty = true;
}

void GameState::removeTribe(int index) {
    if (index < 0 || index >= static_cast<int>(_tribes.size())) {
        return;
    }
    const int oldX = static_cast<int>(_tribes[index].x);
    const int oldY = static_cast<int>(_tribes[index].y);
    _tribes.erase(_tribes.begin() + index);
    _header.tribeCount = static_cast<uint16_t>(_tribes.size());
    for (auto& u : _units) {
        if (u.type != 0xFF && u.owner >= Colonize::NUM_NATIONS) {
            if (u.homeSettlementIdx == index) {
                u.homeSettlementIdx = -1;
            } else if (u.homeSettlementIdx > index) {
                --u.homeSettlementIdx;
            }
        }
    }
    updateSettlementLayer1Bit(oldX, oldY);
    _dosStatsDirty = true;
}

void GameState::initializeNewGameHeader(Colonize::Difficulty difficulty) {
    // Clear header
    std::memset(&_header, 0, sizeof(_header));
    
    // Set signature & DOS header metadata
    std::strncpy(_header.signature, "COLONIZE", 9);
    _header.eofMarker = Colonize::kSaveEofMarker;
    _header.saveVersion = Colonize::kSaveVersionDos;
    _header.cheatViewingNation = -1;
    _header.gameActive = 1;
    _header.kingRefNation = -1;
    _header.interventionAllyNation = -1;
    _header.secondaryForeignNation = -1;
    
    // Map size
    _header.mapSizeX = Colonize::MAP_WIDTH;
    _header.mapSizeY = Colonize::MAP_HEIGHT;
    
    // Starting time: Spring 1492
    _header.year = 1492;
    _header.autumn = 0;
    _header.turn = 0;
    
    // Difficulty
    _header.difficulty = static_cast<uint8_t>(difficulty);
    
    // No units, colonies, tribes yet
    _header.unitCount = 0;
    _header.colonyCount = 0;
    _header.tribeCount = 0;
    _header.tradeRouteCount = 0;
    
    // No active unit
    _header.activeUnit = 0xFFFF;
    
    // All founding fathers unclaimed
    for (int i = 0; i < Colonize::NUM_FOUNDING_FATHERS; i++) {
        _header.foundingFather[i] = -1;
    }

    // Initialize European diplomatic relation refs to -1 (unmet / never held audience, VICEROY.EXE:0x74d67)
    for (int i = 0; i < Colonize::NUM_NATIONS; i++) {
        _header.nationRelation[i] = -1;
    }
    
    // Default game options
    _header.gameOptions.tutorialHints = 1;
    _header.gameOptions.autosave = 1;
    _header.gameOptions.showForeignMoves = 1;
    _header.gameOptions.showIndianMoves = 1;
    
    // Default colony report options
    _header.colonyReportOptions.reportWhenColonistsTrained = 1;
    _header.colonyReportOptions.reportFoodShortages = 1;
    _header.colonyReportOptions.reportRawMaterialsShortages = 1;
    _header.colonyReportOptions.reportToolsNeededForProduction = 1;
    _header.colonyReportOptions.reportInefficientGovernment = 1;
    _header.colonyReportOptions.reportNewCargosAvailable = 1;
    _header.colonyReportOptions.reportSonsOfLibertyMembership = 1;
    _header.colonyReportOptions.reportRebelMajorities = 1;

    // Default sound options (matches DOS COLONY*.SAV tut2 bits 1..3)
    _header.tut2.backgroundMusic = 1;
    _header.tut2.eventMusic = 1;
    _header.tut2.soundEffects = 1;

    // Baseline Royal Expeditionary Force scaled by difficulty (VICEROY.EXE:0x74dd1..0x74e06)
    // DOS SaveGameHeader slot order: [0]=Regulars, [1]=Cavalry, [2]=Man-O-War, [3]=Artillery
    const int diff = std::clamp(static_cast<int>(difficulty), 0, 4);
    _header.expeditionaryForce[0] = static_cast<uint16_t>(15 + 8 * diff);
    _header.expeditionaryForce[1] = static_cast<uint16_t>(5 * (diff + 1));
    _header.expeditionaryForce[2] = static_cast<uint16_t>(2 + 3 * diff);
    _header.expeditionaryForce[3] = static_cast<uint16_t>(2 + 6 * diff);
    _header.interventionForce[0] = 0;
    _header.interventionForce[1] = 0;
    _header.interventionForce[2] = 0;
    _header.interventionForce[3] = 0;
}

void GameState::initializePlayers(Colonize::Nation humanNation, const std::string& leaderName) {
    int humanIndex = static_cast<int>(humanNation);
    
    for (int i = 0; i < Colonize::NUM_NATIONS; i++) {
        std::memset(&_players[i], 0, sizeof(Colonize::PlayerData));
        
        // Set country name from GameData if attached, otherwise fallback table
        const char* countryStr = NATION_NAMES[i];
        if (_gameData) {
            if (const auto* country = _gameData->getCountryByIndex(i)) {
                if (!country->name.empty()) {
                    countryStr = country->name.c_str();
                }
            }
        }
        std::strncpy(_players[i].country, countryStr, 23);
        _players[i].country[23] = '\0';
        
        if (i == humanIndex) {
            // Human player
            _players[i].control = static_cast<uint8_t>(Colonize::PlayerControl::Human);
            std::strncpy(_players[i].name, leaderName.c_str(), 23);
            _players[i].name[23] = '\0';
        } else {
            // AI player
            _players[i].control = static_cast<uint8_t>(Colonize::PlayerControl::AI);
            const char* aiLeader = DEFAULT_LEADER_NAMES[i];
            if (_gameData && static_cast<size_t>(i) < _gameData->getLeaders().size() &&
                !_gameData->getLeaders()[i].name.empty()) {
                aiLeader = _gameData->getLeaders()[i].name.c_str();
            }
            std::strncpy(_players[i].name, aiLeader, 23);
            _players[i].name[23] = '\0';
        }
        
        _players[i].foundedColonies = 0;
        _players[i].diplomacy = 0;
    }
}

void GameState::initializeNations(Colonize::Difficulty difficulty) {
    const int diffIdx = std::clamp(static_cast<int>(difficulty), 0, 4);
    const uint32_t startingGold = STARTING_GOLD[diffIdx];
    const int humanIdx = static_cast<int>(_header.humanNation);

    for (int i = 0; i < Colonize::NUM_NATIONS; i++) {
        std::memset(&_nations[i], 0, sizeof(Colonize::NationData));

        _nations[i].gold = (i == humanIdx) ? startingGold : 0u;
        _nations[i].taxRate = 0;
        _nations[i].boycottBitmap = 0;
        _nations[i].nextFoundingFather = -1;
        _nations[i].foundingFatherCount = 0;
        _nations[i].crossesNeeded = 10;
        
        // Initialize recruit pool with random colonists
        // For now, use free colonists
        _nations[i].recruit[0] = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
        _nations[i].recruit[1] = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
        _nations[i].recruit[2] = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
        
        // Initialize European prices (default values)
        for (int j = 0; j < 16; j++) {
            _nations[i].trade.euroPrice[j] = 4; // Default price
        }
    }
}

void GameState::generateEmptyOceanMap() {
    // Fill all tiles with ocean (water flag set)
    Colonize::MapTile oceanTile;
    oceanTile.full = Colonize::TerrainFeature::Sea | 0x01; // Ocean type
    
    const int tileCount = _map.tileCount();
    for (int layer = 0; layer < 4; layer++) {
        for (int i = 0; i < tileCount; i++) {
            if (layer == 0) {
                _map.layer[layer][i] = oceanTile;
            } else {
                _map.layer[layer][i].full = 0;
            }
        }
    }
}

int GameState::calculateRebelSentiment(Colonize::Nation nation) const {
    const int nationIdx = static_cast<int>(nation);
    int totalPop = 0;
    int totalRebels = 0;
    const bool hasBolivar = hasFoundingFather(static_cast<uint8_t>(nationIdx), Colonize::FoundingFatherId::SimonBolivar);
    for (const auto& col : _colonies) {
        if (col.nation == nationIdx) {
            uint32_t rebels = col.rebelDividend;
            uint32_t divisor = col.rebelDivisor;
            int solPct = (divisor > 0) ? static_cast<int>(rebels * 100 / divisor) : 0;
            if (hasBolivar) {
                solPct += 20;
            }
            solPct = std::clamp(solPct, 0, 100);
            int rebelPop = (col.population * solPct + 50) / 100;
            if (solPct > 0 && rebelPop == 0) {
                rebelPop = 1;
            }
            totalPop += col.population;
            totalRebels += rebelPop;
        }
    }
    return (totalPop > 0) ? std::clamp((totalRebels * 100) / totalPop, 0, 100) : 0;
}

int GameState::getIndependenceOrder(Colonize::Nation nation) const {
    const int natIdx = static_cast<int>(nation);
    int order = 0;
    for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
        if (n != natIdx && (getNation(n).nationFlags & Colonize::kNationFlagIndependent) != 0) {
            order++;
        }
    }
    return std::clamp(order, 0, 3);
}

int GameState::calculateFinalScore(Colonize::Nation nation, const Colonize::GameData& /*gameData*/) const {
    const int natIdx = static_cast<int>(nation);
    int popScore = 0;

    auto scoreProfession = [](uint8_t prof) -> int {
        if (prof == static_cast<uint8_t>(Colonize::Profession::PettyCriminal) ||
            prof == static_cast<uint8_t>(Colonize::Profession::IndenturedServant)) {
            return 1;
        }
        if (prof == static_cast<uint8_t>(Colonize::Profession::FreeColonist) ||
            prof == static_cast<uint8_t>(Colonize::Profession::IndianConvert) ||
            prof == 28) {
            return 2;
        }
        return 4; // Specialist
    };

    // 1. Population score across colonies
    for (const auto& col : _colonies) {
        if (col.nation == natIdx) {
            for (int i = 0; i < col.population && i < 32; ++i) {
                popScore += scoreProfession(col.profession[i]);
            }
        }
    }

    // 2. Units on map/transit (all human colonist-derived land units, excluding REF)
    for (const auto& u : _units) {
        if (u.type != 0xFF && u.owner == natIdx) {
            const auto ut = static_cast<Colonize::UnitType>(u.type);
            if (ut == Colonize::UnitType::Colonist ||
                ut == Colonize::UnitType::Soldier ||
                ut == Colonize::UnitType::Pioneer ||
                ut == Colonize::UnitType::Missionary ||
                ut == Colonize::UnitType::Dragoon ||
                ut == Colonize::UnitType::Scout ||
                ut == Colonize::UnitType::ContinentalArmy ||
                ut == Colonize::UnitType::ContinentalCavalry) {
                popScore += scoreProfession(u.profession);
            }
        }
    }

    // 3. Continental Congress: +5 per Founding Father
    int fatherCount = 0;
    for (int i = 0; i < Colonize::NUM_FOUNDING_FATHERS; ++i) {
        if (getFoundingFatherOwner(i) == natIdx) {
            fatherCount++;
        }
    }
    int congressScore = fatherCount * 5;

    // 4. Treasury: +1 per 1000 gold
    int treasuryScore = getGold(nation) / 1000;

    // 5. Rebel Sentiment: +1 per 1% sentiment
    int rebelScore = calculateRebelSentiment(nation);

    // 6. Indian Destruction Penalty: -(difficulty + 1) per burned village
    int diff = std::clamp(static_cast<int>(getDifficulty()), 0, 4);
    int burnedPenalty = (diff + 1) * getVillagesBurned(nation);

    int baseScore = popScore + congressScore + treasuryScore + rebelScore - burnedPenalty;

    // 7. Early victory bonus (before 1780: +2 points per year, DOS 0x3A435)
    int earlyBonus = 0;
    if (isRevolutionVictory() && _header.year < 1780) {
        earlyBonus = (1780 - _header.year) * 2;
    }

    // 8. Post-declaration liberty bells bonus (DOS 0x3A544): +1 per 100 bells, max 100
    int bellBonus = (isRevolution() || isIndependenceSigned()) ? std::min(100, getPostInterventionBells() / 100) : 0;

    int total = std::max(0, baseScore + earlyBonus + bellBonus);

    // 9. Revolution Bonus (DOS 0x3A6F4): (8 + (8 >> independenceOrder)) / 8
    // Difficulty does NOT multiply Total Score; it applies in calculateColonizationRating.
    if (isRevolutionVictory()) {
        int independenceOrder = getIndependenceOrder(nation);
        int bonusEighths = 8 >> independenceOrder;
        total = (total * (8 + bonusEighths)) / 8;
    }

    return std::max(0, total);
}

int GameState::calculateColonizationRating(int score, Colonize::Difficulty difficulty) {
    if (score <= 0) {
        return 0;
    }
    int d = std::clamp(static_cast<int>(difficulty), 0, 4);
    int mult = d + 4 + (d >= 3 ? 1 : 0) + (d >= 4 ? 1 : 0); // [4, 5, 6, 8, 10]
    int doubled = (mult * score) / 100;
    return doubled / 2;
}

int GameState::calculateEpitaphRank(int score, Colonize::Difficulty difficulty) {
    if (score <= 0) {
        return -1;
    }
    int d = std::clamp(static_cast<int>(difficulty), 0, 4);
    int mult = d + 4 + (d >= 3 ? 1 : 0) + (d >= 4 ? 1 : 0); // [4, 5, 6, 8, 10]
    int doubled = (mult * score) / 100;
    int rank = -1;
    for (int i = 1; i <= 24; ++i) {
        if ((i * i) / 3 < doubled) {
            rank = i - 1;
        }
    }
    return std::clamp(rank, -1, 23);
}

int GameState::calculateEpitaphRank(int score) {
    return std::clamp(calculateEpitaphRank(score, Colonize::Difficulty::Discoverer), 0, 23);
}

void GameState::recomputeTailConnectivity() {
    const int w = std::max(1, _map.width);
    const int h = std::max(1, _map.height);

    std::memset(_tail.seaCoarseConnectivity, 0, sizeof(_tail.seaCoarseConnectivity));
    std::memset(_tail.landCoarseConnectivity, 0, sizeof(_tail.landCoarseConnectivity));
    std::memset(_tail.continentFertileTiles, 0, sizeof(_tail.continentFertileTiles));
    std::memset(_tail.continentStatsExtra, 0, sizeof(_tail.continentStatsExtra));
    std::memset(_tail.continentTotalTiles, 0, sizeof(_tail.continentTotalTiles));

    const auto seaComp = buildConnectedComponents(_map, true);
    const auto landComp = buildConnectedComponents(_map, false);

    bool hasLayer2Continents = false;
    for (int y = 0; y < h && !hasLayer2Continents; ++y) {
        for (int x = 0; x < w; ++x) {
            const uint8_t tFull = _map.get(0, x, y).full;
            if (!Colonize::isWaterTile(tFull) && !Colonize::isArcticTile(tFull) &&
                y > 0 && y < h - 1 && (_map.get(2, x, y).full & 0x0F) != 0) {
                hasLayer2Continents = true;
                break;
            }
        }
    }

    // Populate per-continent tile counts & fertile counts (open Plains/Prairie/Grassland/Savannah, excluding Hills/Mountains)
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            const int cid = landComp[idx];
            if (cid < 0) continue;
            int cSlot = hasLayer2Continents ? static_cast<int>(_map.get(2, x, y).full & 0x0F) : 0;
            if (cSlot <= 0) {
                cSlot = std::min(15, cid + 1);
            }
            if (_tail.continentTotalTiles[cSlot] < 65535) {
                ++_tail.continentTotalTiles[cSlot];
            }
            const auto tile = _map.get(0, x, y);
            const bool isHill = (tile.full & Colonize::TerrainFeature::Hills) != 0;
            const bool isMountainNoMajorRiver = (tile.full & 0xC0) == Colonize::TerrainFeature::Mountain;
            const uint8_t forestBits = tile.full & Colonize::TerrainFeature::ForestMask;
            const bool isForested = (forestBits == Colonize::TerrainFeature::LightForest ||
                                     forestBits == Colonize::TerrainFeature::HeavyForest);
            if (!isHill && !isMountainNoMajorRiver && !isForested && tile.tile >= 2 && tile.tile <= 5) {
                if (_tail.continentFertileTiles[cSlot] < 255) {
                    ++_tail.continentFertileTiles[cSlot];
                }
            }
        }
    }

    // Populate 15x18 coarse sea & land 8-direction connectivity bitmasks
    const int stepX = std::max(4, (w + 14) / 15);
    const int stepY = std::max(4, (h + 17) / 18);
    static const int kDirDx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    static const int kDirDy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

    std::array<std::vector<int>, 15 * 18> cellSeaComps;
    std::array<std::vector<int>, 15 * 18> cellLandComps;
    for (int gx = 0; gx < 15; ++gx) {
        const int x0 = gx * stepX;
        const int x1 = std::min(w, x0 + stepX);
        if (x0 >= x1) continue;
        for (int gy = 0; gy < 18; ++gy) {
            const int y0 = gy * stepY;
            const int y1 = std::min(h, y0 + stepY);
            if (y0 >= y1) continue;
            auto& seaList = cellSeaComps[static_cast<size_t>(gx * 18 + gy)];
            auto& landList = cellLandComps[static_cast<size_t>(gx * 18 + gy)];
            for (int ty = y0; ty < y1; ++ty) {
                for (int tx = x0; tx < x1; ++tx) {
                    const size_t idx = static_cast<size_t>(ty) * static_cast<size_t>(w) + static_cast<size_t>(tx);
                    if (seaComp[idx] >= 0) seaList.push_back(seaComp[idx]);
                    if (landComp[idx] >= 0) landList.push_back(landComp[idx]);
                }
            }
            std::sort(seaList.begin(), seaList.end());
            seaList.erase(std::unique(seaList.begin(), seaList.end()), seaList.end());
            std::sort(landList.begin(), landList.end());
            landList.erase(std::unique(landList.begin(), landList.end()), landList.end());
        }
    }

    auto sharesComponent = [](const std::vector<int>& a, const std::vector<int>& b) -> bool {
        if (a.empty() || b.empty()) return false;
        size_t i = 0, j = 0;
        while (i < a.size() && j < b.size()) {
            if (a[i] == b[j]) return true;
            if (a[i] < b[j]) ++i;
            else ++j;
        }
        return false;
    };

    for (int gx = 0; gx < 15; ++gx) {
        for (int gy = 0; gy < 18; ++gy) {
            const auto& seaHere = cellSeaComps[static_cast<size_t>(gx * 18 + gy)];
            const auto& landHere = cellLandComps[static_cast<size_t>(gx * 18 + gy)];
            for (int d = 0; d < 8; ++d) {
                const int nx = gx + kDirDx[d];
                const int ny = gy + kDirDy[d];
                if (nx < 0 || nx >= 15 || ny < 0 || ny >= 18) continue;
                const size_t nCell = static_cast<size_t>(nx * 18 + ny);
                if (sharesComponent(seaHere, cellSeaComps[nCell])) {
                    _tail.seaCoarseConnectivity[gx][gy] |= static_cast<uint8_t>(1u << d);
                }
                if (sharesComponent(landHere, cellLandComps[nCell])) {
                    _tail.landCoarseConnectivity[gx][gy] |= static_cast<uint8_t>(1u << d);
                }
            }
        }
    }

    if (_tail.prngState == 0) {
        _tail.prngState = 0x9E3779B9u;
    }
    if (_tail.colonyLayoutSeed == 0) {
        _tail.colonyLayoutSeed = 0x12345678u;
    }
    if (_tail.mapFeatureSeed == 0) {
        _tail.mapFeatureSeed = 0x0078; // Default DOS prime=8, lcr=7
    }
    _tailConnectivityDirty = false;
}

void GameState::refreshDosSummaryTables(const Colonize::GameData* gameData) {
    if (!gameData) {
        gameData = _gameData;
    }

    auto satU8 = [](int v) -> uint8_t {
        return static_cast<uint8_t>(std::clamp(v, 0, 255));
    };

    if (gameData) {
        const auto& leaders = gameData->getLeaders();
        for (int n = 0; n < Colonize::NUM_NATIONS && n < static_cast<int>(leaders.size()); ++n) {
            _stuff.leaderTraits[n][0] = static_cast<uint8_t>(static_cast<int8_t>(leaders[n].aggressive));
            _stuff.leaderTraits[n][1] = static_cast<uint8_t>(static_cast<int8_t>(leaders[n].expansionist));
            _stuff.leaderTraits[n][2] = static_cast<uint8_t>(static_cast<int8_t>(leaders[n].militaristic));
        }
    }

    std::memset(_stuff.nationUnitCount, 0, sizeof(_stuff.nationUnitCount));
    std::memset(_stuff.nationColonyCount, 0, sizeof(_stuff.nationColonyCount));
    std::memset(_stuff.nationColonistUnitCount, 0, sizeof(_stuff.nationColonistUnitCount));
    std::memset(_stuff.nationTotalColonyPop, 0, sizeof(_stuff.nationTotalColonyPop));
    std::memset(_stuff.nationTotalPopulation, 0, sizeof(_stuff.nationTotalPopulation));
    std::memset(_stuff.nationLandPower, 0, sizeof(_stuff.nationLandPower));
    std::memset(_stuff.nationNavalCargoCap, 0, sizeof(_stuff.nationNavalCargoCap));
    std::memset(_stuff.nationShipCount, 0, sizeof(_stuff.nationShipCount));
    std::memset(_stuff.nationDefensePower, 0, sizeof(_stuff.nationDefensePower));
    std::memset(_stuff.nationWarshipCount, 0, sizeof(_stuff.nationWarshipCount));
    std::memset(_stuff.nationVeteranWeight, 0, sizeof(_stuff.nationVeteranWeight));
    std::memset(_stuff.nationMobilePower, 0, sizeof(_stuff.nationMobilePower));
    std::memset(_stuff.nationUnitTypeCount, 0, sizeof(_stuff.nationUnitTypeCount));
    std::memset(_stuff.continentVillageCount, 0, sizeof(_stuff.continentVillageCount));
    std::memset(_stuff.continentPresenceFlags, 0, sizeof(_stuff.continentPresenceFlags));
    std::memset(_stuff.nationContinentUnits, 0, sizeof(_stuff.nationContinentUnits));
    std::memset(_stuff.nationContinentColonies, 0, sizeof(_stuff.nationContinentColonies));
    std::memset(_stuff.nationContinentMobilePower, 0, sizeof(_stuff.nationContinentMobilePower));
    std::memset(_stuff.nationContinentPop, 0, sizeof(_stuff.nationContinentPop));
    std::memset(_stuff.nationContinentLandPower, 0, sizeof(_stuff.nationContinentLandPower));
    std::memset(_stuff.nationContinentDefensePower, 0, sizeof(_stuff.nationContinentDefensePower));
    std::memset(_stuff.nationTotalColonyPop16, 0, sizeof(_stuff.nationTotalColonyPop16));
    std::memset(_stuff.tribeMilitaryPower, 0, sizeof(_stuff.tribeMilitaryPower));
    std::memset(_stuff.tribeTotalPopulation, 0, sizeof(_stuff.tribeTotalPopulation));
    std::memset(_stuff.tribeVillageCount, 0, sizeof(_stuff.tribeVillageCount));
    std::memset(_stuff.tribeContinentPower, 0, sizeof(_stuff.tribeContinentPower));

    const auto landComp = buildConnectedComponents(_map, false);
    const int w = std::max(1, _map.width);
    const int h = std::max(1, _map.height);
    bool hasLayer2Continents = false;
    for (int y = 0; y < h && !hasLayer2Continents; ++y) {
        for (int x = 0; x < w; ++x) {
            const uint8_t tFull = _map.get(0, x, y).full;
            if (!Colonize::isWaterTile(tFull) && !Colonize::isArcticTile(tFull) &&
                y > 0 && y < h - 1 && (_map.get(2, x, y).full & 0x0F) != 0) {
                hasLayer2Continents = true;
                break;
            }
        }
    }
    auto continentAt = [&](int x, int y) -> int {
        if (x < 0 || x >= w || y < 0 || y >= h) return -1;
        const int cid = landComp[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)];
        if (cid < 0) return -1;
        if (hasLayer2Continents) {
            const int l2 = static_cast<int>(_map.get(2, x, y).full & 0x0F);
            if (l2 > 0) return l2;
        }
        return std::min(15, cid + 1);
    };

    for (const auto& col : _colonies) {
        if (col.nation >= Colonize::NUM_NATIONS) continue;
        const int n = col.nation;
        _stuff.nationColonyCount[n] = satU8(_stuff.nationColonyCount[n] + 1);
        _stuff.nationTotalColonyPop[n] = satU8(_stuff.nationTotalColonyPop[n] + col.population);
        _stuff.nationTotalPopulation[n] = satU8(_stuff.nationTotalPopulation[n] + col.population);
        const uint32_t pop16 = static_cast<uint32_t>(_stuff.nationTotalColonyPop16[n]) + col.population;
        _stuff.nationTotalColonyPop16[n] = static_cast<uint16_t>(std::min<uint32_t>(65535u, pop16));

        const int cid = continentAt(col.x, col.y);
        if (cid >= 0) {
            _stuff.nationContinentColonies[n][cid] = satU8(_stuff.nationContinentColonies[n][cid] + 1);
            _stuff.nationContinentPop[n][cid] = satU8(_stuff.nationContinentPop[n][cid] + col.population);
            _stuff.continentPresenceFlags[cid] |= 0x04;
        }
    }

    for (const auto& u : _units) {
        if (u.type == 0xFF) continue;
        const int owner = static_cast<int>(u.owner);
        const int attackPower = (gameData && gameData->getUnitByIndex(u.type))
                                    ? std::max(0, gameData->getUnitByIndex(u.type)->attack)
                                    : (u.type == static_cast<uint8_t>(Colonize::UnitType::Artillery) ? 7 : 1);
        const int defPower = (gameData && gameData->getUnitByIndex(u.type))
                                 ? std::max(0, gameData->getUnitByIndex(u.type)->combat)
                                 : 1;
        const int cid = u.isInEuropeOrTransit() ? -1 : continentAt(u.x, u.y);

        if (owner < Colonize::NUM_NATIONS) {
            _stuff.nationUnitCount[owner] = satU8(_stuff.nationUnitCount[owner] + 1);
            if (u.type < 19) {
                _stuff.nationUnitTypeCount[owner][u.type] = satU8(_stuff.nationUnitTypeCount[owner][u.type] + 1);
            }
            if (u.type == 0) {
                _stuff.nationColonistUnitCount[owner] = satU8(_stuff.nationColonistUnitCount[owner] + 1);
            }
            if (u.type <= 9) {
                _stuff.nationTotalPopulation[owner] = satU8(_stuff.nationTotalPopulation[owner] + 1);
            }
            const bool isShip = (u.type >= 13 && u.type <= 18);
            if (isShip) {
                const int cargoCap = (gameData && gameData->getUnitByIndex(u.type))
                                         ? gameData->getUnitByIndex(u.type)->cargo
                                         : Colonize::UnitData::getDefaultCargoCapacity(u.type);
                _stuff.nationShipCount[owner] = satU8(_stuff.nationShipCount[owner] + 1);
                _stuff.nationNavalCargoCap[owner] = satU8(_stuff.nationNavalCargoCap[owner] + std::max(0, cargoCap));
                if (u.type == 16 || u.type == 17 || u.type == 18) {
                    _stuff.nationWarshipCount[owner] = satU8(_stuff.nationWarshipCount[owner] + 1);
                }
            } else {
                _stuff.nationLandPower[owner] = satU8(_stuff.nationLandPower[owner] + attackPower);
                _stuff.nationDefensePower[owner] = static_cast<uint16_t>(
                    std::min<int>(65535, static_cast<int>(_stuff.nationDefensePower[owner]) + defPower));
                if (u.profession == static_cast<uint8_t>(Colonize::Profession::VeteranSoldier) ||
                    u.profession == static_cast<uint8_t>(Colonize::Profession::VeteranDragoon)) {
                    _stuff.nationVeteranWeight[owner] = satU8(_stuff.nationVeteranWeight[owner] + 1);
                }
                const bool isFortified = (u.order == 5 || u.order == 6);
                if (!isFortified) {
                    _stuff.nationMobilePower[owner] = satU8(_stuff.nationMobilePower[owner] + attackPower);
                }
            }

            if (cid >= 0) {
                _stuff.nationContinentUnits[owner][cid] = satU8(_stuff.nationContinentUnits[owner][cid] + 1);
                _stuff.continentPresenceFlags[cid] |= 0x02;
                if (!isShip) {
                    _stuff.nationContinentLandPower[owner][cid] = satU8(_stuff.nationContinentLandPower[owner][cid] + attackPower);
                    _stuff.nationContinentDefensePower[owner][cid] = satU8(_stuff.nationContinentDefensePower[owner][cid] + defPower);
                    if (u.order == 5 || u.order == 6) {
                        _stuff.continentPresenceFlags[cid] |= 0x08;
                    } else {
                        _stuff.nationContinentMobilePower[owner][cid] = satU8(_stuff.nationContinentMobilePower[owner][cid] + attackPower);
                    }
                }
            }
        } else if (owner >= 4 && owner < 12) {
            const int tIdx = owner - 4;
            _stuff.tribeMilitaryPower[tIdx] = satU8(_stuff.tribeMilitaryPower[tIdx] + std::max(1, attackPower));
            if (cid >= 0) {
                _stuff.tribeContinentPower[tIdx][cid] = satU8(_stuff.tribeContinentPower[tIdx][cid] + std::max(1, attackPower));
            }
        }
    }

    for (const auto& v : _tribes) {
        if (v.population == 0) continue;
        const int tIdx = (v.nation >= 4 && v.nation < 12) ? (v.nation - 4)
                       : (v.nation < 8 ? static_cast<int>(v.nation) : -1);
        if (tIdx < 0 || tIdx >= Colonize::NUM_INDIAN_NATIONS) continue;
        _stuff.tribeVillageCount[tIdx] = satU8(_stuff.tribeVillageCount[tIdx] + 1);
        _stuff.tribeTotalPopulation[tIdx] = satU8(_stuff.tribeTotalPopulation[tIdx] + v.population);
        const int cid = continentAt(v.x, v.y);
        if (cid >= 0) {
            _stuff.continentVillageCount[cid] = satU8(_stuff.continentVillageCount[cid] + 1);
        }
    }
    syncDosMapFlags();
    _dosStatsDirty = false;
}

void GameState::updateUnitLayer1Bit(int x, int y) {
    if (x < 0 || x >= _map.width || y < 0 || y >= _map.height) {
        return;
    }
    bool hasUnit = false;
    if (isInnerMapTile(x, y, _map.width, _map.height)) {
        for (const auto& u : _units) {
            if (u.type != 0xFF && !u.isInEuropeOrTransit() &&
                static_cast<int>(u.x) == x && static_cast<int>(u.y) == y) {
                hasUnit = true;
                break;
            }
        }
    }
    auto t1 = getTile(1, x, y);
    const uint8_t nextFull = hasUnit
        ? static_cast<uint8_t>(t1.full | 0x01u)
        : static_cast<uint8_t>(t1.full & static_cast<uint8_t>(~0x01u));
    if (nextFull != t1.full) {
        t1.full = nextFull;
        setTile(1, x, y, t1);
    }
}

void GameState::updateSettlementLayer1Bit(int x, int y) {
    if (x < 0 || x >= _map.width || y < 0 || y >= _map.height) {
        return;
    }
    const bool hasSettlement = (getColonyAt(x, y) != nullptr) || (getTribeAt(x, y) != nullptr);
    auto t1 = getTile(1, x, y);
    const uint8_t nextFull = hasSettlement
        ? static_cast<uint8_t>(t1.full | 0x02u)
        : static_cast<uint8_t>(t1.full & static_cast<uint8_t>(~0x02u));
    if (nextFull != t1.full) {
        t1.full = nextFull;
        setTile(1, x, y, t1);
    }
}

void GameState::syncUnitPresenceLayer1() {
    const int w = _map.width;
    const int h = _map.height;
    if (w <= 0 || h <= 0) {
        return;
    }
    std::vector<uint8_t> hasUnit(static_cast<size_t>(w) * static_cast<size_t>(h), 0);
    for (const auto& u : _units) {
        if (u.type == 0xFF || u.isInEuropeOrTransit()) {
            continue;
        }
        const int ux = static_cast<int>(u.x);
        const int uy = static_cast<int>(u.y);
        if (isInnerMapTile(ux, uy, w, h)) {
            hasUnit[static_cast<size_t>(uy) * static_cast<size_t>(w) + static_cast<size_t>(ux)] = 1;
        }
    }
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            auto t1 = getTile(1, x, y);
            const uint8_t nextFull = hasUnit[idx]
                ? static_cast<uint8_t>(t1.full | 0x01u)
                : static_cast<uint8_t>(t1.full & static_cast<uint8_t>(~0x01u));
            if (nextFull != t1.full) {
                t1.full = nextFull;
                setTile(1, x, y, t1);
            }
        }
    }
}

bool GameState::hasInvalidDosMapFlags() const {
    const int w = _map.width;
    const int h = _map.height;
    if (w <= 0 || h <= 0) {
        return false;
    }

    const ExpectedDosMapFlags expected =
        computeExpectedDosMapFlags(w, h, _colonies, _tribes, _units);

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            const uint8_t l1 = getTile(1, x, y).full;
            if (((l1 & 0x01u) != 0) != (expected.hasUnit[idx] != 0)) {
                return true;
            }
            if (((l1 & 0x02u) != 0) != (expected.hasSettlement[idx] != 0)) {
                return true;
            }
            if (expected.owner[idx] >= 0) {
                const int l2Owner = (getTile(2, x, y).full >> 4) & 0x0F;
                if (l2Owner != expected.owner[idx]) {
                    return true;
                }
            }
        }
    }

    const auto groups = groupActiveUnitsByCoord(_units);
    for (const auto& [coordKey, group] : groups) {
        (void)coordKey;
        if (!isValidTileChainGroup(_units, group)) {
            return true;
        }
    }

    return false;
}

void GameState::syncDosMapFlags() {
    const int w = _map.width;
    const int h = _map.height;
    if (w > 0 && h > 0) {
        const ExpectedDosMapFlags expected =
            computeExpectedDosMapFlags(w, h, _colonies, _tribes, _units);

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
                auto t1 = getTile(1, x, y);
                uint8_t nextL1 = t1.full;
                if (expected.hasUnit[idx]) {
                    nextL1 |= 0x01u;
                } else {
                    nextL1 &= static_cast<uint8_t>(~0x01u);
                }
                if (expected.hasSettlement[idx]) {
                    nextL1 |= 0x02u;
                } else {
                    nextL1 &= static_cast<uint8_t>(~0x02u);
                }
                if (nextL1 != t1.full) {
                    t1.full = nextL1;
                    setTile(1, x, y, t1);
                }

                if (expected.owner[idx] >= 0) {
                    auto t2 = getTile(2, x, y);
                    const uint8_t nextL2 = static_cast<uint8_t>(
                        (static_cast<uint8_t>(expected.owner[idx]) << 4) | (t2.full & 0x0Fu));
                    if (nextL2 != t2.full) {
                        t2.full = nextL2;
                        setTile(2, x, y, t2);
                    }
                }
            }
        }
    }

    const auto groups = groupActiveUnitsByCoord(_units);
    for (const auto& [coordKey, group] : groups) {
        (void)coordKey;
        if (isValidTileChainGroup(_units, group)) {
            continue;
        }
        if (group.size() == 1) {
            _units[group[0]].transportChain.prevUnitIdx = -1;
            _units[group[0]].transportChain.nextUnitIdx = -1;
            continue;
        }

        // Preserve existing valid ship->passenger adjacency while rebuilding a single valid chain
        std::unordered_set<int> members(group.begin(), group.end());
        std::unordered_map<int, std::vector<int>> adj;
        for (int idx : group) {
            const int16_t prv = _units[idx].transportChain.prevUnitIdx;
            const int16_t nxt = _units[idx].transportChain.nextUnitIdx;
            if (prv >= 0 && prv != idx && members.count(prv) != 0) {
                adj[idx].push_back(prv);
                adj[prv].push_back(idx);
            }
            if (nxt >= 0 && nxt != idx && members.count(nxt) != 0) {
                adj[idx].push_back(nxt);
                adj[nxt].push_back(idx);
            }
        }

        std::unordered_set<int> visited;
        std::vector<std::vector<int>> shipCompsWithPassengers;
        std::vector<std::vector<int>> otherComps;

        for (int root : group) {
            if (visited.count(root) != 0) {
                continue;
            }
            std::vector<int> comp;
            std::queue<int> q;
            visited.insert(root);
            q.push(root);
            while (!q.empty()) {
                const int cur = q.front();
                q.pop();
                comp.push_back(cur);
                auto it = adj.find(cur);
                if (it != adj.end()) {
                    for (int nb : it->second) {
                        if (visited.insert(nb).second) {
                            q.push(nb);
                        }
                    }
                }
            }

            std::vector<int> ships;
            std::vector<int> nonShips;
            for (int id : comp) {
                if (isNavalShipType(_units[id].type)) {
                    ships.push_back(id);
                } else {
                    nonShips.push_back(id);
                }
            }
            if (ships.size() == 1 && !nonShips.empty()) {
                // Default orientation: [passengers..., ship]
                std::vector<int> ordered = std::move(nonShips);
                ordered.push_back(ships[0]);
                shipCompsWithPassengers.push_back(std::move(ordered));
            } else {
                otherComps.push_back(std::move(comp));
            }
        }

        std::vector<int> order;
        order.reserve(group.size());
        if (!shipCompsWithPassengers.empty()) {
            order.insert(order.end(), shipCompsWithPassengers[0].begin(), shipCompsWithPassengers[0].end());
        }
        for (const auto& comp : otherComps) {
            order.insert(order.end(), comp.begin(), comp.end());
        }
        for (size_t c = 1; c < shipCompsWithPassengers.size(); ++c) {
            if (c + 1 == shipCompsWithPassengers.size()) {
                // Orient last ship component as [ship, passengers...] to isolate its passengers
                order.insert(order.end(), shipCompsWithPassengers[c].rbegin(), shipCompsWithPassengers[c].rend());
            } else {
                order.insert(order.end(), shipCompsWithPassengers[c].begin(), shipCompsWithPassengers[c].end());
            }
        }

        for (size_t i = 0; i < order.size(); ++i) {
            const int16_t prv = (i == 0) ? -1 : static_cast<int16_t>(order[i - 1]);
            const int16_t nxt = (i + 1 < order.size()) ? static_cast<int16_t>(order[i + 1]) : -1;
            _units[order[i]].transportChain.prevUnitIdx = prv;
            _units[order[i]].transportChain.nextUnitIdx = nxt;
        }
    }
}

bool GameState::isTutorialShown(int tutorialId) const {
    switch (tutorialId) {
        case 1: return _header.tut2.nr1 != 0;
        case 2: return _header.tut2.nr2 != 0;
        case 3: return _header.tut2.nr3 != 0;
        case 4: return _header.tut2.nr4 != 0;
        case 5: return _header.tut3.nr5 != 0;
        case 6: return _header.tut3.nr6 != 0;
        case 7: return _header.tut3.nr7 != 0;
        case 8: return _header.tut3.nr8 != 0;
        case 9: return _header.tut3.nr9 != 0;
        case 10: return _header.tut3.nr10 != 0;
        case 11: return _header.tut3.nr11 != 0;
        case 12: return _header.tut3.nr12 != 0;
        case 13: return _header.tut1.nr13 != 0;
        case 14: return _header.tut1.nr14 != 0;
        case 15: return _header.tut1.nr15 != 0;
        case 16: return _header.tut1.nr16 != 0;
        case 17: return _header.tut1.nr17 != 0;
        case 18: return _header.tut1.unk7 != 0;
        case 19: return _header.tut1.nr19 != 0;
        default: return true;
    }
}

void GameState::setTutorialShown(int tutorialId, bool shown) {
    const uint8_t v = shown ? 1 : 0;
    switch (tutorialId) {
        case 1: _header.tut2.nr1 = v; break;
        case 2: _header.tut2.nr2 = v; break;
        case 3: _header.tut2.nr3 = v; break;
        case 4: _header.tut2.nr4 = v; break;
        case 5: _header.tut3.nr5 = v; break;
        case 6: _header.tut3.nr6 = v; break;
        case 7: _header.tut3.nr7 = v; break;
        case 8: _header.tut3.nr8 = v; break;
        case 9: _header.tut3.nr9 = v; break;
        case 10: _header.tut3.nr10 = v; break;
        case 11: _header.tut3.nr11 = v; break;
        case 12: _header.tut3.nr12 = v; break;
        case 13: _header.tut1.nr13 = v; break;
        case 14: _header.tut1.nr14 = v; break;
        case 15: _header.tut1.nr15 = v; break;
        case 16: _header.tut1.nr16 = v; break;
        case 17: _header.tut1.nr17 = v; break;
        case 18: _header.tut1.unk7 = v; break;
        case 19: _header.tut1.nr19 = v; break;
        default: break;
    }
}

} // namespace Viceroy
