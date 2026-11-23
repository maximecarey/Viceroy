#include "GameState.h"
#include "models/Colony.h"
#include "UnitActionSystem.h"
#include "game/TurnSystem.h"
#include "game/TradeRouteSystem.h"
#include "colonize/Map.h"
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

GameState::GameState() {
    for (int i = 0; i < Colonize::NUM_FOUNDING_FATHERS; ++i) {
        _header.foundingFather[i] = -1;
    }
    for (int i = 0; i < Colonize::NUM_NATIONS; ++i) {
        _nations[i].nextFoundingFather = -1;
    }
}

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

    // Sanitize unit cargo hold data: in DOS Colonization, any slots at or beyond
    // holdsOccupied are unallocated and may contain stale memory buffer artifacts
    for (auto& unit : state->_units) {
        for (int s = unit.holdsOccupied; s < 6; ++s) {
            unit.cargoHold[s] = 0;
            unit.setCargoItem(s, 0);
        }
    }
    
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
    
    return save;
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

uint16_t GameState::getCountdown(int index) const {
    if (index < 0 || index >= 16) {
        return 0;
    }
    return _header.countdown[index];
}

void GameState::setCountdown(int index, uint16_t value) {
    if (index < 0 || index >= 16) {
        return;
    }
    _header.countdown[index] = value;
}

uint8_t GameState::getRecruit(Colonize::Nation nation, int slotIndex) const {
    if (slotIndex < 0 || slotIndex >= 3) {
        return 0;
    }
    return _nations[static_cast<int>(nation)].recruit[slotIndex];
}

void GameState::setRecruit(Colonize::Nation nation, int slotIndex, uint8_t recruitProfession) {
    if (slotIndex < 0 || slotIndex >= 3) {
        return;
    }
    _nations[static_cast<int>(nation)].recruit[slotIndex] = recruitProfession;
}

uint8_t GameState::getEuroPrice(Colonize::Nation nation, Colonize::CargoType cargo) const {
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return 0;
    }
    return _nations[static_cast<int>(nation)].trade.euroPrice[cargoIndex];
}

void GameState::setEuroPrice(Colonize::Nation nation, Colonize::CargoType cargo, uint8_t value) {
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return;
    }
    _nations[static_cast<int>(nation)].trade.euroPrice[cargoIndex] = value;
}

int16_t GameState::getTradeCounterNr(Colonize::Nation nation, Colonize::CargoType cargo) const {
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return 0;
    }
    return _nations[static_cast<int>(nation)].trade.nr[cargoIndex];
}

void GameState::setTradeCounterNr(Colonize::Nation nation, Colonize::CargoType cargo, int16_t value) {
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return;
    }
    _nations[static_cast<int>(nation)].trade.nr[cargoIndex] = value;
}

int32_t GameState::getTradeGold(Colonize::Nation nation, Colonize::CargoType cargo) const {
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return 0;
    }
    return _nations[static_cast<int>(nation)].trade.gold[cargoIndex];
}

void GameState::setTradeGold(Colonize::Nation nation, Colonize::CargoType cargo, int32_t value) {
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return;
    }
    _nations[static_cast<int>(nation)].trade.gold[cargoIndex] = value;
}

int32_t GameState::getTradeTons(Colonize::Nation nation, Colonize::CargoType cargo) const {
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return 0;
    }
    return _nations[static_cast<int>(nation)].trade.tons[cargoIndex];
}

void GameState::setTradeTons(Colonize::Nation nation, Colonize::CargoType cargo, int32_t value) {
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return;
    }
    _nations[static_cast<int>(nation)].trade.tons[cargoIndex] = value;
}

int32_t GameState::getTradeTons2(Colonize::Nation nation, Colonize::CargoType cargo) const {
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return 0;
    }
    return _nations[static_cast<int>(nation)].trade.tons2[cargoIndex];
}

void GameState::setTradeTons2(Colonize::Nation nation, Colonize::CargoType cargo, int32_t value) {
    const auto cargoIndex = static_cast<uint8_t>(cargo);
    if (cargoIndex >= Colonize::NUM_CARGO_TYPES) {
        return;
    }
    _nations[static_cast<int>(nation)].trade.tons2[cargoIndex] = value;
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

    // 1. Relink the transport chain of the unit being removed
    const auto& removedUnit = _units[index];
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
    if (_colonies.size() >= Colonize::MAX_COLONIES) {
        return -1;
    }
    _colonies.push_back(colony);
    _header.colonyCount = static_cast<uint16_t>(_colonies.size());
    return static_cast<int>(_colonies.size()) - 1;
}

void GameState::removeColony(int index) {
    if (index < 0 || index >= static_cast<int>(_colonies.size())) {
        return;
    }
    _colonies.erase(_colonies.begin() + index);
    _header.colonyCount = static_cast<uint16_t>(_colonies.size());
    TradeRouteSystem::onColonyRemoved(*this, index);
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

    // Baseline Royal Expeditionary Force scaled by difficulty
    int diff = std::clamp(static_cast<int>(difficulty), 0, 4);
    static const uint16_t kDefRegulars[]  = {15, 17, 21, 25, 31};
    static const uint16_t kDefCavalry[]   = { 5,  6,  9, 11, 14};
    static const uint16_t kDefArtillery[] = { 2,  3,  4,  5,  7};
    static const uint16_t kDefManOfWar[]  = { 2,  2,  3,  4,  4};
    _header.expeditionaryForce[0] = kDefRegulars[diff];
    _header.expeditionaryForce[1] = kDefCavalry[diff];
    _header.expeditionaryForce[2] = kDefArtillery[diff];
    _header.expeditionaryForce[3] = kDefManOfWar[diff];
    _header.numbers07[0] = kDefRegulars[diff];
    _header.numbers07[1] = kDefCavalry[diff];
    _header.numbers07[2] = kDefArtillery[diff];
    _header.numbers07[3] = kDefManOfWar[diff];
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
    oceanTile.full = Colonize::TerrainFeature::Sea | 0x01; // Ocean type
    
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

int GameState::calculateFinalScore(Colonize::Nation nation, const Colonize::GameData& /*gameData*/) const {
    const int natIdx = static_cast<int>(nation);
    int popScore = 0;

    // 1. Population score across colonies
    for (const auto& col : _colonies) {
        if (col.nation == natIdx) {
            for (int i = 0; i < col.population && i < 32; ++i) {
                uint8_t prof = col.profession[i];
                if (prof == static_cast<uint8_t>(Colonize::Profession::PettyCriminal) ||
                    prof == static_cast<uint8_t>(Colonize::Profession::IndenturedServant)) {
                    popScore += 1;
                } else if (prof == static_cast<uint8_t>(Colonize::Profession::FreeColonist)) {
                    popScore += 2;
                } else {
                    popScore += 4; // Specialist
                }
            }
        }
    }

    // 2. Units on map
    for (const auto& u : _units) {
        if (u.type != 0xFF && u.owner == natIdx) {
            if (u.type == static_cast<uint8_t>(Colonize::UnitType::Colonist)) {
                if (u.profession == static_cast<uint8_t>(Colonize::Profession::PettyCriminal) ||
                    u.profession == static_cast<uint8_t>(Colonize::Profession::IndenturedServant)) {
                    popScore += 1;
                } else if (u.profession == static_cast<uint8_t>(Colonize::Profession::FreeColonist)) {
                    popScore += 2;
                } else {
                    popScore += 4;
                }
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
    if (baseScore < 0) baseScore = 0;

    // 7. Revolution Bonus: Double score (x2.0) if achieved independence
    float revMultiplier = 1.0f;
    if (isIndependenceSigned() || isRevolutionVictory()) {
        revMultiplier = 2.0f;
    }

    // Post-intervention bells: +1 point each
    int postInterventionBells = getPostInterventionBells();

    // Early declaration bonus (before 1780: +2 points per year)
    int earlyBonus = 0;
    if (isIndependenceSigned() && _header.year < 1780) {
        earlyBonus = (1780 - _header.year) * 2;
    }

    // Difficulty multiplier: Discoverer 1.0, Explorer 1.25, Conquistador 1.5, Governor 1.75, Viceroy 2.0
    float diffMult = 1.0f + (diff * 0.25f);

    int finalScore = static_cast<int>(std::round((baseScore * revMultiplier + postInterventionBells + earlyBonus) * diffMult));
    return std::max(0, finalScore);
}

int GameState::calculateEpitaphRank(int score) const {
    // 24 ranks (0..23). Rating percentage typically 0..150%+, clamp score / 45 to 0..23
    int rank = score / 45;
    return std::clamp(rank, 0, 23);
}

} // namespace Viceroy
