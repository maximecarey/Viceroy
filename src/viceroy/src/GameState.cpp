#include "GameState.h"
#include <cstring>

namespace Viceroy {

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

// Starting gold based on difficulty
static const uint32_t STARTING_GOLD[] = {
    1000,  // Discoverer
    1000,  // Explorer
    1000,  // Conquistador
    1000,  // Governor
    0      // Viceroy
};

std::unique_ptr<GameState> GameState::createNewGame(
    Colonize::Difficulty difficulty,
    Colonize::Nation nation,
    const std::string& leaderName
) {
    auto state = std::make_unique<GameState>();
    
    state->initializeNewGameHeader(difficulty);
    state->initializePlayers(nation, leaderName);
    state->initializeNations(difficulty);
    state->generateEmptyOceanMap();
    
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
    
    return state;
}

Colonize::SaveGame GameState::toSaveGame() const {
    Colonize::SaveGame save;
    
    save.getHeader() = _header;
    save.getPlayers() = _players;
    save.getOther() = _other;
    save.getNations() = _nations;
    save.getStuff() = _stuff;
    save.getMap() = _map;
    save.getTail() = _tail;
    save.getTradeRoutes() = _tradeRoutes;
    save.getIndianRelations() = _indianRelations;
    
    save.getUnits() = _units;
    save.getColonies() = _colonies;
    save.getTribes() = _tribes;
    
    return save;
}

void GameState::advanceTurn() {
    _header.turn++;
    
    // Toggle season
    if (_header.autumn) {
        // Autumn -> Spring of next year
        _header.autumn = 0;
        _header.year++;
    } else {
        // Spring -> Autumn
        _header.autumn = 1;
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

Colonize::MapTile GameState::getTile(int layer, int x, int y) const {
    if (layer < 0 || layer >= 4 || 
        x < 0 || x >= Colonize::MAP_WIDTH || 
        y < 0 || y >= Colonize::MAP_HEIGHT) {
        return Colonize::MapTile{0};
    }
    return _map.layer[layer][y * Colonize::MAP_WIDTH + x];
}

void GameState::setTile(int layer, int x, int y, Colonize::MapTile tile) {
    if (layer < 0 || layer >= 4 || 
        x < 0 || x >= Colonize::MAP_WIDTH || 
        y < 0 || y >= Colonize::MAP_HEIGHT) {
        return;
    }
    _map.layer[layer][y * Colonize::MAP_WIDTH + x] = tile;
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
    if (_units.size() >= Colonize::MAX_UNITS) {
        return -1;
    }
    _units.push_back(unit);
    _header.unitCount = static_cast<uint16_t>(_units.size());
    return static_cast<int>(_units.size()) - 1;
}

void GameState::removeUnit(int index) {
    if (index < 0 || index >= static_cast<int>(_units.size())) {
        return;
    }
    _units.erase(_units.begin() + index);
    _header.unitCount = static_cast<uint16_t>(_units.size());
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

int GameState::addColony(const Colonize::ColonyData& colony) {
    if (_colonies.size() >= Colonize::MAX_COLONIES) {
        return -1;
    }
    _colonies.push_back(colony);
    _header.colonyCount = static_cast<uint16_t>(_colonies.size());
    return static_cast<int>(_colonies.size()) - 1;
}

void GameState::initializeNewGameHeader(Colonize::Difficulty difficulty) {
    // Clear header
    std::memset(&_header, 0, sizeof(_header));
    
    // Set signature
    std::strncpy(_header.signature, "COLONIZE", 9);
    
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
    
    // Default game options
    _header.gameOptions.tutorialHints = 1;
    _header.gameOptions.autosave = 1;
    _header.gameOptions.showForeignMoves = 1;
    _header.gameOptions.showIndianMoves = 1;
    
    // Default colony report options
    _header.colonyReportOptions.reportFoodShortages = 1;
    _header.colonyReportOptions.reportRawMaterialsShortages = 1;
}

void GameState::initializePlayers(Colonize::Nation humanNation, const std::string& leaderName) {
    int humanIndex = static_cast<int>(humanNation);
    
    for (int i = 0; i < Colonize::NUM_NATIONS; i++) {
        std::memset(&_players[i], 0, sizeof(Colonize::PlayerData));
        
        // Set country name
        std::strncpy(_players[i].country, NATION_NAMES[i], 23);
        _players[i].country[23] = '\0';
        
        if (i == humanIndex) {
            // Human player
            _players[i].control = static_cast<uint8_t>(Colonize::PlayerControl::Human);
            std::strncpy(_players[i].name, leaderName.c_str(), 23);
            _players[i].name[23] = '\0';
        } else {
            // AI player
            _players[i].control = static_cast<uint8_t>(Colonize::PlayerControl::AI);
            std::strncpy(_players[i].name, DEFAULT_LEADER_NAMES[i], 23);
            _players[i].name[23] = '\0';
        }
        
        _players[i].foundedColonies = 0;
        _players[i].diplomacy = 0;
    }
}

void GameState::initializeNations(Colonize::Difficulty difficulty) {
    uint32_t startingGold = STARTING_GOLD[static_cast<int>(difficulty)];
    
    for (int i = 0; i < Colonize::NUM_NATIONS; i++) {
        std::memset(&_nations[i], 0, sizeof(Colonize::NationData));
        
        _nations[i].gold = startingGold;
        _nations[i].taxRate = 0;
        _nations[i].boycottBitmap = 0;
        _nations[i].nextFoundingFather = -1;
        _nations[i].foundingFatherCount = 0;
        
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
    oceanTile.full = 0;
    oceanTile.water = 1;
    oceanTile.tile = 1; // Ocean type
    
    for (int layer = 0; layer < 4; layer++) {
        for (int i = 0; i < Colonize::MAP_SIZE; i++) {
            if (layer == 0) {
                _map.layer[layer][i] = oceanTile;
            } else {
                _map.layer[layer][i].full = 0;
            }
        }
    }
}

} // namespace Viceroy
