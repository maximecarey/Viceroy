#include "screens/ColonyScreen.h"
#include "widgets/Dialog.h"
#include "models/Colony.h"
#include "AssetManager.h"
#include "FontManager.h"
#include "LabelManager.h"
#include "PaletteConstants.h"
#include "EntityRenderer.h"
#include "rendering/TileRenderer.h"
#include "colonize/SpriteIndex.h"
#include "colonize/GameData.h"
#include "colonize/PhysSprites.h"
#include "game/MovementSystem.h"

#include <algorithm>
#include <iomanip>
#include <sstream>

namespace Viceroy {

namespace {


// Map (dx, dy) in -1..1 to 8-tile index, -1 if center (0, 0)
static int getTileIndexFromOffset(int dx, int dy) {
    return Colony::getTileIndexFromOffset(dx, dy);
}

// Layout constants for harbor dock units, overflow mini-boats, and cargo bay slots
constexpr int kDockStartX = 130;
constexpr int kDockStartY = 145;
constexpr int kDockShipStepX = 18;
constexpr int kMaxDockShips = 4;
constexpr int kMiniBoatStartX = 124;
constexpr int kMiniBoatStartY = 139;
constexpr int kMiniBoatMaxX = 201;
constexpr int kMiniBoatStepX = 4;
constexpr int kMiniBoatStepY = 5;

// 6 authentic building layout variants
static const BuildingLayout kBuildingLayouts[6] = {
    // Layout 0: Matches Isabella reference screenshot exactly
    {
        /* townHall */        { 87, 12 },
        /* weaversHouse */    { 67, 54 },
        /* tobacconistsHouse*/{ 56, 13 },
        /* rumDistillers */   { 145, 15 },
        /* furTradersHouse */ { 96, 53 },
        /* carpentersShop */  { 15, 102 },
        /* blacksmithsHouse */{ 173, 18 },
        /* church */          { 50, 15 },
        /* schoolhouse */     { 15, 55 },
        /* armory */          { 170, 56 },
        /* warehouse */       { 15, 17 },
        /* stables */         { 68, 97 },
        /* customHouse */     { 140, 17 },
        /* printingPress */   { 64, 25 },
        /* fortification */   { 123, 106 },
        /* docks */           { 123, 55 }
    },
    // Layout 1: Recife layout (Town Hall bottom-left, Dense trees top-center)
    {
        /* townHall */        { 66, 87 },
        /* weaversHouse */    { 37, 45 },
        /* tobacconistsHouse*/{ 173, 18 },
        /* rumDistillers */   { 67, 54 },
        /* furTradersHouse */ { 10, 41 },
        /* carpentersShop */  { 10, 76 },
        /* blacksmithsHouse */{ 96, 53 },
        /* church */          { 45, 15 },
        /* schoolhouse */     { 15, 55 },
        /* armory */          { 170, 55 },
        /* warehouse */       { 15, 17 },
        /* stables */         { 68, 97 },
        /* customHouse */     { 140, 17 },
        /* printingPress */   { 64, 25 },
        /* fortification */   { 123, 106 },
        /* docks */           { 123, 55 }
    },
    // Layout 2: Trois-Rivières layout
    {
        /* townHall */        { 66, 87 },
        /* weaversHouse */    { 37, 45 },
        /* tobacconistsHouse*/{ 173, 18 },
        /* rumDistillers */   { 145, 15 },
        /* furTradersHouse */ { 8, 41 },
        /* carpentersShop */  { 128, 53 },
        /* blacksmithsHouse */{ 56, 13 },
        /* church */          { 45, 15 },
        /* schoolhouse */     { 15, 55 },
        /* armory */          { 170, 55 },
        /* warehouse */       { 15, 17 },
        /* stables */         { 10, 76 },
        /* customHouse */     { 140, 17 },
        /* printingPress */   { 64, 25 },
        /* fortification */   { 123, 106 },
        /* docks */           { 123, 55 }
    },
    // Layout 3: Vlissingen layout
    {
        /* townHall */        { 66, 87 },
        /* weaversHouse */    { 173, 18 },
        /* tobacconistsHouse*/{ 96, 53 },
        /* rumDistillers */   { 56, 13 },
        /* furTradersHouse */ { 37, 45 },
        /* carpentersShop */  { 6, 14 },
        /* blacksmithsHouse */{ 8, 41 },
        /* church */          { 45, 15 },
        /* schoolhouse */     { 15, 55 },
        /* armory */          { 170, 55 },
        /* warehouse */       { 10, 76 },
        /* stables */         { 68, 97 },
        /* customHouse */     { 140, 17 },
        /* printingPress */   { 64, 25 },
        /* fortification */   { 123, 106 },
        /* docks */           { 123, 55 }
    },
    // Layout 4: New Amsterdam layout
    {
        /* townHall */        { 66, 87 },
        /* weaversHouse */    { 37, 45 },
        /* tobacconistsHouse*/{ 173, 18 },
        /* rumDistillers */   { 67, 54 },
        /* furTradersHouse */ { 8, 41 },
        /* carpentersShop */  { 128, 53 },
        /* blacksmithsHouse */{ 145, 15 },
        /* church */          { 87, 12 },
        /* schoolhouse */     { 15, 77 },
        /* armory */          { 6, 14 },
        /* warehouse */       { 15, 17 },
        /* stables */         { 10, 102 },
        /* customHouse */     { 140, 17 },
        /* printingPress */   { 64, 25 },
        /* fortification */   { 123, 106 },
        /* docks */           { 123, 55 }
    },
    // Layout 5: Roanoke layout (Save 7)
    {
        /* townHall */        { 66, 87 },
        /* weaversHouse */    { 37, 45 },
        /* tobacconistsHouse*/{ 145, 15 },
        /* rumDistillers */   { 56, 13 },
        /* furTradersHouse */ { 96, 53 },
        /* carpentersShop */  { 15, 102 },
        /* blacksmithsHouse */{ 173, 18 },
        /* church */          { 87, 12 },
        /* schoolhouse */     { 10, 76 },
        /* armory */          { 6, 14 },
        /* warehouse */       { 128, 53 },
        /* stables */         { 68, 97 },
        /* customHouse */     { 170, 55 },
        /* printingPress */   { 64, 25 },
        /* fortification */   { 123, 106 },
        /* docks */           { 123, 55 }
    }
};

} // namespace

ColonyScreen::ColonyScreen(GameState* gameState, int colonyIndex, int initialViewMode, std::function<void()> onClose)
    : _topBarWidget(*this)
    , _lotWidget(*this)
    , _surroundingsWidget(*this)
    , _middleSectionWidget(*this)
    , _warehouseWidget(*this)
    , _gameState(gameState)
    , _colonyIndex(colonyIndex)
    , _onClose(std::move(onClose)) {
    if (initialViewMode >= 0) {
        _activeViewMode = initialViewMode;
    }
    setBackgroundTiledSprite("WOODTILE.SS", 0);
    updatePlayerColonyList();
}

void ColonyScreen::updatePlayerColonyList() {
    _playerColonyIndices.clear();
    if (!_gameState) return;

    const int humanNation = _gameState->getHumanPlayerIndex();
    const auto& colonies = _gameState->getColonies();
    for (int i = 0; i < static_cast<int>(colonies.size()); ++i) {
        if (humanNation < 0 || colonies[i].nation == static_cast<uint8_t>(humanNation)) {
            _playerColonyIndices.push_back(i);
        }
    }

    // Ensure valid colonyIndex
    if (std::find(_playerColonyIndices.begin(), _playerColonyIndices.end(), _colonyIndex) == _playerColonyIndices.end()) {
        if (!_playerColonyIndices.empty()) {
            _colonyIndex = _playerColonyIndices[0];
        }
    }
}

void ColonyScreen::selectColony(int colonyIndex) {
    if (!_gameState) return;
    if (colonyIndex >= 0 && colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
        _colonyIndex = colonyIndex;
        _selectedDockUnitIndex = 0;
        _selectedCitizenIndex = 0;
        _selectedMilitaryUnitIndex = 0;
        _activeUnitType = ActiveUnitType::Citizen;
        _focusTarget = FocusTarget::GrassCitizen;
    }
}

void ColonyScreen::nextColony() {
    if (_playerColonyIndices.empty()) return;
    auto it = std::find(_playerColonyIndices.begin(), _playerColonyIndices.end(), _colonyIndex);
    if (it == _playerColonyIndices.end()) {
        _colonyIndex = _playerColonyIndices[0];
    } else {
        size_t nextIdx = (std::distance(_playerColonyIndices.begin(), it) + 1) % _playerColonyIndices.size();
        _colonyIndex = _playerColonyIndices[nextIdx];
    }
    _selectedDockUnitIndex = 0;
    _selectedCitizenIndex = 0;
    _selectedMilitaryUnitIndex = 0;
    _activeUnitType = ActiveUnitType::Citizen;
    _focusTarget = FocusTarget::GrassCitizen;
}

void ColonyScreen::previousColony() {
    if (_playerColonyIndices.empty()) return;
    auto it = std::find(_playerColonyIndices.begin(), _playerColonyIndices.end(), _colonyIndex);
    if (it == _playerColonyIndices.end()) {
        _colonyIndex = _playerColonyIndices.back();
    } else {
        size_t curIdx = std::distance(_playerColonyIndices.begin(), it);
        size_t prevIdx = (curIdx + _playerColonyIndices.size() - 1) % _playerColonyIndices.size();
        _colonyIndex = _playerColonyIndices[prevIdx];
    }
    _selectedDockUnitIndex = 0;
    _selectedCitizenIndex = 0;
    _selectedMilitaryUnitIndex = 0;
    _activeUnitType = ActiveUnitType::Citizen;
    _focusTarget = FocusTarget::GrassCitizen;
}

void ColonyScreen::onEnter() {
    Screen::onEnter();
    updatePlayerColonyList();
    _selectedDockUnitIndex = 0;
    _selectedCitizenIndex = 0;
    _selectedMilitaryUnitIndex = 0;
    _activeUnitType = ActiveUnitType::Citizen;
    _focusTarget = FocusTarget::GrassCitizen;

    if (_assetManager) {
        _assetManager->loadPicture("COLONY.PIK");
        _assetManager->loadSpriteSheet("PARCH.SS");
        _assetManager->loadSpriteSheet("BUILDING.SS");
        _assetManager->loadSpriteSheet("BDARK.SS");
        _assetManager->loadSpriteSheet("WOODTILE.SS");
        _iconsSheet = _assetManager->loadSpriteSheet("ICONS.SS");
        _assetManager->loadSpriteSheet("TERRAIN.SS");
        _assetManager->loadSpriteSheet("PHYS0.SS");
    }
}

bool ColonyScreen::isCoastalColony(const Colonize::ColonyData& colony) const {
    if (!_gameState) return false;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) continue;
            int tx = colony.x + dx;
            int ty = colony.y + dy;
            if (tx < 0 || tx >= Colonize::MAP_WIDTH || ty < 0 || ty >= Colonize::MAP_HEIGHT) continue;
            uint8_t tb = _gameState->getTile(0, tx, ty).full;
            uint8_t base = tb & 0x0F;
            if ((tb & 0x18) == 0x18 || base == 9 || base == 10 || base == 11) {
                return true;
            }
        }
    }
    return false;
}

bool ColonyScreen::isShipOrWagon(uint8_t unitType) const {
    auto t = static_cast<Colonize::UnitType>(unitType);
    return t == Colonize::UnitType::WagonTrain ||
           t == Colonize::UnitType::Caravel ||
           t == Colonize::UnitType::Merchantman ||
           t == Colonize::UnitType::Galleon ||
           t == Colonize::UnitType::Privateer ||
           t == Colonize::UnitType::Frigate ||
           t == Colonize::UnitType::ManOWar;
}

int ColonyScreen::getUnitCargoCapacity(uint8_t unitType) const {
    Colonize::UnitData dummy{};
    dummy.type = unitType;
    return Colony::getCarrierCargoCapacity(dummy, _gameData.get());
}

bool ColonyScreen::transferCargoToCarrier(Colonize::ColonyData& colony, int cargoBin, int carrierUnitIndex, int targetSlot) {
    if (!_gameState) return false;
    return Colony::transferCargoToCarrier(colony, *_gameState, cargoBin, carrierUnitIndex, targetSlot, _gameData.get());
}

bool ColonyScreen::unloadCargoFromCarrier(Colonize::ColonyData& colony, int carrierUnitIndex, int slot) {
    if (!_gameState) return false;
    return Colony::unloadCargoFromCarrier(colony, *_gameState, carrierUnitIndex, slot, _gameData.get());
}

std::string ColonyScreen::getShipOrWagonName(uint8_t unitType) const {
    if (_gameData && unitType < _gameData->getUnits().size()) {
        std::string n = _gameData->getUnits()[unitType].name;
        if (!n.empty()) return n;
    }
    switch (static_cast<Colonize::UnitType>(unitType)) {
        case Colonize::UnitType::WagonTrain: return "Wagon Train";
        case Colonize::UnitType::Caravel:    return "Caravel";
        case Colonize::UnitType::Merchantman: return "Merchantman";
        case Colonize::UnitType::Galleon:    return "Galleon";
        case Colonize::UnitType::Privateer:  return "Privateer";
        case Colonize::UnitType::Frigate:    return "Frigate";
        case Colonize::UnitType::ManOWar:    return "Man-O-War";
        default: return "Ship";
    }
}

std::vector<int> ColonyScreen::getColonyDockUnitIndices(const Colonize::ColonyData& colony) const {
    std::vector<int> indices;
    if (!_gameState) return indices;
    const auto& units = _gameState->getUnits();
    for (size_t u = 0; u < units.size(); ++u) {
        const auto& unit = units[u];
        if (unit.type == 0xFF) continue;
        if (unit.x == colony.x && unit.y == colony.y && unit.owner == colony.nation) {
            if (isShipOrWagon(unit.type)) {
                indices.push_back(static_cast<int>(u));
            }
        }
    }
    return indices;
}

void ColonyScreen::drawMiniBoat(SDL_Renderer* renderer, int vx, int vy, float scaleX, float scaleY) {
    (void)renderer;
    (void)scaleX;
    (void)scaleY;
    const SDL_Color white = getColor(PaletteIndex::White);
    const SDL_Color mast = getColor(PaletteIndex::Black);
    const SDL_Color hull = getColor(PaletteIndex::BrownBorder);
    const SDL_Color hullLight = getColor(PaletteIndex::BrownHighlight);

    // 3x4 pixels mini boat icon
    // Row 0: . S .
    drawFilledRect(SDL_Rect{vx + 1, vy, 1, 1}, white);
    // Row 1: M S S
    drawFilledRect(SDL_Rect{vx, vy + 1, 1, 1}, mast);
    drawFilledRect(SDL_Rect{vx + 1, vy + 1, 2, 1}, white);
    // Row 2: . . H
    drawFilledRect(SDL_Rect{vx + 2, vy + 2, 1, 1}, hullLight);
    // Row 3: . H H
    drawFilledRect(SDL_Rect{vx + 1, vy + 3, 2, 1}, hull);
}

std::string ColonyScreen::getLabel(const std::string& section, size_t index, const std::string& fallback) const {
    if (getLabelManager()) {
        std::string s = getLabelManager()->getLabel(section, index);
        if (!s.empty()) return s;
    }
    if (_gameData) {
        const auto* entry = _gameData->getLabels().getEntry(section);
        if (entry && index < entry->lines.size()) {
            std::string s = entry->lines[index].getPlainText();
            if (!s.empty() && s[0] != ';') return s;
        }
    }
    return fallback;
}

int ColonyScreen::getBuildingLayoutIndex(int colonyIdx, const Colonize::ColonyData& colony) const {
    if (_layoutOverride >= 0) return _layoutOverride;

    // Authentic verified building layout by colony coordinates (unique per colony across saves 00..07)
    struct KnownLayout { uint8_t x, y; int layout; };
    static const KnownLayout kKnownLayouts[] = {
        // Save 0
        {32, 35, 0}, // Isabella
        // Save 3
        {48, 41, 4}, // New Amsterdam
        {47, 55, 3}, // Isabella
        {49, 47, 3}, // Fort Orange
        {48, 52, 3}, // Fort Nassau
        {40, 61, 3}, // Vlissingen
        {45, 59, 0}, // Curacao
        // Save 4
        {40, 8, 2},  // Trois Rivieres
        {48, 9, 1},  // Recife
        // Save 5
        {48, 47, 0}, // New Amsterdam
        {48, 44, 1}, // Fort Orange
        {44, 41, 0}, // Vlissingen
        // Save 6
        {50, 51, 4}, // Jamestown
        {36, 67, 0}, // New Amsterdam
        {36, 37, 3}, // Santo Domingo
        {41, 60, 5}, // Fort Orange
        {35, 56, 4}, // Fort Nassau
        {31, 35, 4}, // Plymouth
        {26, 42, 0}, // New Holland
        {42, 37, 1}, // Veracruz
        {25, 34, 1}, // Vlissingen
        // Save 7
        {38, 39, 5}, // Jamestown
        {42, 35, 0}, // Plymouth
        {37, 42, 5}, // Roanoke
        {16, 46, 3}, // Barbados
        {29, 40, 3}, // Penobscot
        {33, 40, 1}, // Boston
        {38, 35, 0}  // Baltimore
    };
    for (const auto& kl : kKnownLayouts) {
        if (colony.x == kl.x && colony.y == kl.y) {
            return kl.layout;
        }
    }

    if (std::string(colony.name) == "Isabella") return 0;
    if (std::string(colony.name) == "Recife") return 1;
    if (std::string(colony.name).find("Trois") != std::string::npos) return 2;
    if (std::string(colony.name).find("Vlissingen") != std::string::npos) return 3;
    if (std::string(colony.name).find("Amsterdam") != std::string::npos) return 4;
    if (std::string(colony.name).find("Roanoke") != std::string::npos) return 5;
    return (colonyIdx >= 0) ? (colonyIdx % 6) : 0;
}

const BuildingLayout& ColonyScreen::getBuildingLayout(int layoutIdx) const {
    int idx = std::clamp(layoutIdx, 0, 5);
    return kBuildingLayouts[idx];
}

std::vector<int> ColonyScreen::getColonyMilitaryUnitIndices(const Colonize::ColonyData& colony) const {
    std::vector<int> indices;
    if (!_gameState) return indices;
    const auto& units = _gameState->getUnits();
    for (size_t u = 0; u < units.size(); ++u) {
        const auto& unit = units[u];
        if (unit.type == 0xFF) continue;
        if (unit.x == colony.x && unit.y == colony.y && unit.owner == colony.nation) {
            if (!isShipOrWagon(unit.type)) {
                if (_gameData && MovementSystem::getCarrierUnitIndex(*_gameState, *_gameData, static_cast<int>(u)) >= 0) {
                    continue; // Unit is loaded aboard a docked transport
                }
                indices.push_back(static_cast<int>(u));
            }
        }
    }
    return indices;
}

bool ColonyScreen::isBarrierSentryEligible(uint8_t unitType) {
    auto t = static_cast<Colonize::UnitType>(unitType);
    if (t == Colonize::UnitType::Artillery ||
        t == Colonize::UnitType::WagonTrain ||
        t == Colonize::UnitType::Treasure) {
        return false;
    }
    // Naval units (Caravel through Man-O-War)
    if (unitType >= 13 && unitType <= 18) {
        return false;
    }
    return true;
}

SDL_Point ColonyScreen::getGateUnitPosition(int unitIndex, int totalGateUnits, const BuildingLayout& layout) {
    if (totalGateUnits <= 1) {
        return SDL_Point{layout.fortification.x + 34, layout.fortification.y + 5};
    }
    constexpr int maxSpan = 52;
    int step = 10;
    if (totalGateUnits > 5) {
        step = std::max(5, maxSpan / (totalGateUnits - 1));
    }
    int totalSpan = (totalGateUnits - 1) * step;
    int startX = layout.fortification.x + 34 - totalSpan / 2;
    return SDL_Point{startX + unitIndex * step, layout.fortification.y + 5};
}

int ColonyScreen::getStationedUnitIndex(const Colonize::ColonyData& colony) const {
    auto indices = getColonyMilitaryUnitIndices(colony);
    for (int idx : indices) {
        if (_gameState && idx >= 0 && idx < static_cast<int>(_gameState->getUnits().size())) {
            if (isBarrierSentryEligible(_gameState->getUnits()[idx].type)) {
                return idx;
            }
        }
    }
    return -1;
}

std::vector<ColonyScreen::GateUnitInfo> ColonyScreen::getGateUnits(const Colonize::ColonyData& colony) const {
    std::vector<GateUnitInfo> list;
    if (!_gameState) return list;

    // Outside humanoid units stationed on the colony map tile
    auto milUnits = getColonyMilitaryUnitIndices(colony);
    for (size_t m = 0; m < milUnits.size(); ++m) {
        int gIdx = milUnits[m];
        if (gIdx >= 0 && gIdx < static_cast<int>(_gameState->getUnits().size())) {
            const auto& unit = _gameState->getUnits()[gIdx];
            if (isBarrierSentryEligible(unit.type)) {
                GateUnitInfo info;
                info.kind = GateUnitInfo::Kind::OutsideUnit;
                info.index = static_cast<int>(m);
                info.globalUnitIndex = gIdx;
                info.spriteIndex = EntityRenderer::getUnitSpriteIndex(unit);
                list.push_back(info);
            }
        }
    }

    return list;
}

SDL_Rect ColonyScreen::getBuildingRectForOccupation(uint8_t occupation, const BuildingLayout& layout) const {
    switch (occupation) {
        case 16: // Preacher (Church)
            return SDL_Rect{layout.church.x, layout.church.y, 53, 37};
        case 17: // Statesman (Town Hall)
            return SDL_Rect{layout.townHall.x, layout.townHall.y, 53, 37};
        case 13: // Carpenter (Carpenters Shop)
            return SDL_Rect{layout.carpentersShop.x, layout.carpentersShop.y, 44, 22};
        case 14: // Blacksmith (Blacksmiths House)
            return SDL_Rect{layout.blacksmithsHouse.x, layout.blacksmithsHouse.y, 23, 27};
        case 15: // Gunsmith (Armory)
            return SDL_Rect{layout.armory.x, layout.armory.y, 44, 22};
        case 9:  // Distiller (Rum Distillers House)
            return SDL_Rect{layout.rumDistillersHouse.x, layout.rumDistillersHouse.y, 23, 27};
        case 11: // Weaver (Weavers House)
            return SDL_Rect{layout.weaversHouse.x, layout.weaversHouse.y, 23, 27};
        case 10: // Tobacconist (Tobacconists House)
            return SDL_Rect{layout.tobacconistsHouse.x, layout.tobacconistsHouse.y, 23, 27};
        case 12: // Fur Trader (Fur Traders House)
            return SDL_Rect{layout.furTradersHouse.x, layout.furTradersHouse.y, 23, 27};
        case 18: // Teacher (Schoolhouse)
            return SDL_Rect{layout.schoolhouse.x, layout.schoolhouse.y, 44, 22};
        case 8:  // Fisherman (Docks)
            return SDL_Rect{layout.docks.x, layout.docks.y, 75, 48};
        default:
            return SDL_Rect{0, 0, 0, 0};
    }
}

std::vector<IndoorWorkerSpot> ColonyScreen::getIndoorWorkerSpots(const Colonize::ColonyData& colony) const {
    std::vector<IndoorWorkerSpot> spots;
    int layoutIdx = getBuildingLayoutIndex(_colonyIndex, colony);
    const auto& layout = getBuildingLayout(layoutIdx);

    auto iconsSS = _iconsSheet ? _iconsSheet : (_assetManager ? _assetManager->loadSpriteSheet("ICONS.SS") : nullptr);

    // 1. Gather all indoor workers grouped by occupation
    std::unordered_map<uint8_t, std::vector<int>> workersByOccupation;
    for (int i = 0; i < colony.population; ++i) {
        bool workingOutside = false;
        for (int t = 0; t < 8; ++t) {
            if (colony.tiles[t] == i) {
                workingOutside = true;
                break;
            }
        }
        if (workingOutside) continue;

        uint8_t occ = colony.occupation[i];
        SDL_Rect bRect = getBuildingRectForOccupation(occ, layout);
        if (bRect.w <= 0 || bRect.h <= 0) continue;

        workersByOccupation[occ].push_back(i);
    }

    // 2. Compute dynamic placement for each occupation group
    for (const auto& entry : workersByOccupation) {
        uint8_t occ = entry.first;
        const auto& citizenIndices = entry.second;
        SDL_Rect bRect = getBuildingRectForOccupation(occ, layout);
        const int totalK = static_cast<int>(citizenIndices.size());
        if (totalK <= 0) continue;

        // Frontage definition for the building facade/entrance
        int frontageOffsetX = 0;
        int frontageW = bRect.w;
        switch (occ) {
            case 17: // Town Hall (53x37) -> right colonnade facade
                frontageOffsetX = 23;
                frontageW = 30;
                break;
            case 16: // Church (53x37) -> right courtyard facade
                frontageOffsetX = 20;
                frontageW = 33;
                break;
            case 13: // Carpenter's Shop / Lumber Mill (44x22) -> right sawmill shed
                frontageOffsetX = 22;
                frontageW = 22;
                break;
            case 18: // Schoolhouse (44x22)
            case 15: // Armory (44x22)
                frontageOffsetX = 16;
                frontageW = 28;
                break;
            case 8:  // Docks (75x48)
                frontageOffsetX = 18;
                frontageW = 36;
                break;
            default: // Standard 23x27 shops/houses (Weaver, Tobacconist, Distiller, Fur Trader, Blacksmith, etc.)
                frontageOffsetX = 0;
                frontageW = bRect.w;
                break;
        }

        const int leftMargin = 2;
        const int rightMargin = 2;

        for (int slot = 0; slot < totalK; ++slot) {
            int citizenIdx = citizenIndices[slot];
            int spriteIdx = getCitizenSpriteIndex(colony.profession[citizenIdx]);
            int sW = 6, sH = 16;
            if (iconsSS && iconsSS->data && spriteIdx >= 0 && static_cast<size_t>(spriteIdx) < iconsSS->data->getSpriteCount()) {
                sW = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getWidth();
                sH = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getHeight();
            }

            int minX = bRect.x + frontageOffsetX + leftMargin;
            int maxX = bRect.x + frontageOffsetX + frontageW - rightMargin - sW;
            if (maxX < minX) maxX = minX;

            int workerX = minX;
            if (totalK <= 1) {
                // 1 colonist: Centered in the frontage
                workerX = minX + (maxX - minX) / 2;
            } else {
                // 2+ colonists: Evenly spaced across the frontage with right margin
                workerX = minX + (slot * (maxX - minX)) / (totalK - 1);
            }

            int workerY = bRect.y + bRect.h - sH + 2;

            spots.push_back({citizenIdx, occ, workerX, workerY, sW, sH});
        }
    }

    std::sort(spots.begin(), spots.end(), [](const IndoorWorkerSpot& a, const IndoorWorkerSpot& b) {
        return a.citizenIndex < b.citizenIndex;
    });

    return spots;
}

SDL_Color ColonyScreen::getFlashColor() const {
    const SDL_Color whiteCol = getColor(PaletteIndex::White);
    const SDL_Color greenBorder = getColor(PaletteIndex::SelectionGreen);
    bool flashWhite = ((SDL_GetTicks() / 500) % 2) == 0;
    return flashWhite ? whiteCol : greenBorder;
}

SDL_Rect ColonyScreen::calculateUnitBoundingBox(int spriteX, int spriteY, int spriteW, int spriteH,
                                                bool hasShadow, int shadowOffset,
                                                const SDL_Rect* orderBadgeRect,
                                                int padX, int padY) {
    int minX = spriteX;
    int maxX = spriteX + spriteW - 1;
    int minY = spriteY;
    int maxY = spriteY + spriteH - 1;

    if (hasShadow) {
        minX = std::min(minX, spriteX - shadowOffset);
        maxX = std::max(maxX, spriteX - shadowOffset + spriteW - 1);
    }

    if (orderBadgeRect) {
        minX = std::min(minX, orderBadgeRect->x);
        maxX = std::max(maxX, orderBadgeRect->x + orderBadgeRect->w - 1);
        minY = std::min(minY, orderBadgeRect->y);
        maxY = std::max(maxY, orderBadgeRect->y + orderBadgeRect->h - 1);
    }

    return SDL_Rect{
        minX - padX,
        minY - padY,
        (maxX - minX + 1) + 2 * padX,
        (maxY - minY + 1) + 2 * padY
    };
}

int ColonyScreen::getCitizenSpriteIndex(uint8_t profession) const {
    if (profession == 27) return 66; // Indian Convert
    if (profession == 26) return 107; // Petty Criminal
    if (profession == 25) return 106; // Indentured Servant
    if (profession == 22) return 60; // Seasoned Scout on foot (ScoutWithoutHorses)
    if (profession == 23) return 102; // Veteran Dragoon on foot (Veteran Soldier)
    if (profession <= 24) return 81 + profession; // Specialist
    return 100; // Free Colonist fallback (includes profession 19 and 28)
}

ScreenResult ColonyScreen::handleEvent(const SDL_Event& event) {
    if (_pendingPopScreen) {
        _pendingPopScreen = false;
        return ScreenResult::PopScreen;
    }

    if (_activeDialog) {
        Dialog* currentDialogPtr = _activeDialog.get();
        auto onDismiss = [this]() {
            _activeDialog.reset();
        };
        auto onActivated = [this, currentDialogPtr](int /*optionIndex*/) {
            if (_activeDialog && _activeDialog.get() == currentDialogPtr && !_activeDialog->shouldKeepOpen()) {
                _activeDialog.reset();
            }
        };
        handleModalDialog(event, *_activeDialog, onDismiss, onActivated);
        if (_pendingPopScreen) {
            _pendingPopScreen = false;
            return ScreenResult::PopScreen;
        }
        return ScreenResult::Continue;
    }

    if (event.type == SDL_KEYDOWN) {
        switch (event.key.keysym.sym) {
            case SDLK_ESCAPE:
            case SDLK_RETURN:
            case SDLK_KP_ENTER:
                return ScreenResult::PopScreen;

            case SDLK_LEFT:
                previousColony();
                return ScreenResult::Continue;

            case SDLK_RIGHT:
            case SDLK_TAB:
                nextColony();
                return ScreenResult::Continue;

            case SDLK_1:
                _activeViewMode = 0;
                return ScreenResult::Continue;
            case SDLK_2:
                _activeViewMode = 1;
                return ScreenResult::Continue;
            case SDLK_3:
                _activeViewMode = 2;
                return ScreenResult::Continue;

            case SDLK_b:
                _activeViewMode = 2;
                promptRushBuyDialog();
                return ScreenResult::Continue;

            case SDLK_c:
                if (_activeUnitType == ActiveUnitType::Citizen && _selectedCitizenIndex >= 0) {
                    promptClearSpecialtyDialog(_selectedCitizenIndex);
                } else {
                    openConstructionDialog();
                }
                return ScreenResult::Continue;

            case SDLK_n:
                _alwaysShowNumbers = !_alwaysShowNumbers;
                return ScreenResult::Continue;

            default:
                break;
        }
        return ScreenResult::Continue;
    }

    if (event.type == SDL_MOUSEBUTTONDOWN) {
        const float sx = getScaleX();
        const float sy = getScaleY();
        if (sx <= 0.0f || sy <= 0.0f) return ScreenResult::Continue;

        const int vx = static_cast<int>(event.button.x / sx);
        const int vy = static_cast<int>(event.button.y / sy);

        if (event.button.button == SDL_BUTTON_RIGHT) {
            if (_activeUnitType == ActiveUnitType::Citizen && _selectedCitizenIndex >= 0) {
                promptClearSpecialtyDialog(_selectedCitizenIndex);
                return ScreenResult::Continue;
            }
        }

        if (event.button.button == SDL_BUTTON_LEFT) {
            // 1. Click on Exit button (x >= 304, y in 180..200 or legacy y in 58..72)
            if (vx >= 304 && vx < 320 && ((vy >= 180 && vy <= 200) || (vy >= 58 && vy <= 72))) {
                return ScreenResult::PopScreen;
            }

            // 2. Click on bottom bar return area (y >= 194 and x in 100..220)
            if (vy >= 194 && vx >= 100 && vx <= 220) {
                return ScreenResult::PopScreen;
            }

            // 3. Click on top bar colony cycling arrows (vy <= 14)
            if (_playerColonyIndices.size() > 1 && vy <= 14) {
                if (vx >= 2 && vx <= 22) {
                    previousColony();
                    return ScreenResult::Continue;
                }
                if (vx >= 300 && vx <= 318) {
                    nextColony();
                    return ScreenResult::Continue;
                }
            }

            // 4. Click on construction controls in Tab 2 (vx in 206..303, vy in 128..178 when _activeViewMode == 2)
            if (_activeViewMode == 2 && vx >= 206 && vx <= 303 && vy >= 128 && vy <= 178) {
                if (vx >= 212 && vx <= 245 && vy >= 135 && vy <= 152) {
                    promptRushBuyDialog();
                } else {
                    openConstructionDialog();
                }
                return ScreenResult::Continue;
            }

            // 5. Click / start drag on warehouse cargo bins (y in 179..199, vx < 304)
            if (vy >= 179 && vy <= 199 && vx < 304) {
                int bin = std::clamp(vx / 19, 0, 15);
                _selectedCargoBin = bin;

                if (_gameState && _colonyIndex >= 0 && _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
                    auto& col = _gameState->getColonies()[_colonyIndex];
                    if (col.stock[bin] > 0) {
                        _isDragging = true;
                        _draggedCargoBin = bin;
                        _draggedCarrierSlot = -1;
                        _draggedCarrierUnitIdx = -1;
                        _draggedCitizenIndex = -1;
                        _draggedOutsideUnitIndex = -1;
                        _dragStartX = vx;
                        _dragStartY = vy;
                        _dragCurrentX = vx;
                        _dragCurrentY = vy;
                        return ScreenResult::Continue;
                    }
                }
                return ScreenResult::Continue;
            }

            // 6. Click on 3 view mode buttons (vx in 303..318)
            if (vx >= 303 && vx <= 318) {
                if (vy >= 132 && vy <= 146) {
                    _activeViewMode = 0;
                    return ScreenResult::Continue;
                } else if (vy >= 147 && vy <= 161) {
                    _activeViewMode = 1;
                    return ScreenResult::Continue;
                } else if (vy >= 162 && vy <= 176) {
                    _activeViewMode = 2;
                    return ScreenResult::Continue;
                }
            }

            if (_gameState && _colonyIndex >= 0 && _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
                const auto& col = _gameState->getColonies()[_colonyIndex];
                auto iconsSS = _iconsSheet ? _iconsSheet : (_assetManager ? _assetManager->loadSpriteSheet("ICONS.SS") : nullptr);
                int layoutIdx = getBuildingLayoutIndex(_colonyIndex, col);
                const auto& layout = getBuildingLayout(layoutIdx);
                auto militaryUnits = getColonyMilitaryUnitIndices(col);

                // 7. Click on grass area (colonists and stationed soldiers at x in 2..121, y in 140..161)
                if (vx >= 2 && vx <= 121 && vy >= 140 && vy <= 161) {
                    int citizenSlot = 0;
                    for (int i = 0; i < static_cast<int>(col.population); ++i) {
                        int colonistX = 2 + citizenSlot * 8;
                        int colonistY = 143;
                        int colonistSprite = getCitizenSpriteIndex(col.profession[i]);
                        int sW = 6, sH = 16;
                        if (iconsSS && iconsSS->data && colonistSprite >= 0 && static_cast<size_t>(colonistSprite) < iconsSS->data->getSpriteCount()) {
                            sW = iconsSS->data->getSprite(static_cast<size_t>(colonistSprite)).getWidth();
                            sH = iconsSS->data->getSprite(static_cast<size_t>(colonistSprite)).getHeight();
                        }
                        if (vx >= colonistX - 1 && vx <= colonistX + sW + 1 && vy >= colonistY - 1 && vy <= colonistY + sH + 1) {
                            _activeUnitType = ActiveUnitType::Citizen;
                            _selectedCitizenIndex = i;
                            _focusTarget = FocusTarget::GrassCitizen;
                            _isDragging = true;
                            _draggedCitizenIndex = i;
                            _dragStartX = vx;
                            _dragStartY = vy;
                            _dragCurrentX = vx;
                            _dragCurrentY = vy;
                            return ScreenResult::Continue;
                        }
                        citizenSlot++;
                    }
                }

                // 8. Click on 3x3 mini-map worked tiles (vx in 224..295, vy in 32..103)
                if (vx >= 224 && vx < 296 && vy >= 32 && vy < 104) {
                    int dx = (vx - 224) / 24 - 1;
                    int dy = (vy - 32) / 24 - 1;
                    if (dx != 0 || dy != 0) {
                        int offsetIdx = getTileIndexFromOffset(dx, dy);
                        Colony colonyModel(const_cast<Colonize::ColonyData&>(col), *_gameState, _gameData.get());
                        if (offsetIdx >= 0 && offsetIdx < 8) {
                            if (colonyModel.isTileWorked(offsetIdx)) {
                                int cIdx = colonyModel.getWorkerCitizenIndex(offsetIdx);
                                if (cIdx >= 0 && cIdx < static_cast<int>(col.population)) {
                                    _activeUnitType = ActiveUnitType::Citizen;
                                    _selectedCitizenIndex = cIdx;
                                    _focusTarget = FocusTarget::MiniMapTile;
                                    _isDragging = true;
                                    _draggedCitizenIndex = cIdx;
                                    _dragStartX = vx;
                                    _dragStartY = vy;
                                    _dragCurrentX = vx;
                                    _dragCurrentY = vy;
                                    return ScreenResult::Continue;
                                }
                            }
                        }
                    }
                }

                // 9. Click on Settlement Lot (vx in 0..199, vy in 7..127)
                if (vx >= 0 && vx < 199 && vy >= 7 && vy < 127) {
                    // Check Sentry units at fortification / fence opening (reverse iteration so top-most unit is clicked first)
                    auto gateUnits = getGateUnits(col);
                    int totalGateUnits = static_cast<int>(gateUnits.size());
                    for (int i = totalGateUnits - 1; i >= 0; --i) {
                        const auto& gu = gateUnits[i];
                        SDL_Point pt = getGateUnitPosition(i, totalGateUnits, layout);
                        int sentryX = pt.x;
                        int sentryY = pt.y;
                        int unitSprite = gu.spriteIndex;
                        int sW = 8, sH = 16;
                        if (iconsSS && iconsSS->data && unitSprite >= 0 && static_cast<size_t>(unitSprite) < iconsSS->data->getSpriteCount()) {
                            sW = iconsSS->data->getSprite(static_cast<size_t>(unitSprite)).getWidth();
                            sH = iconsSS->data->getSprite(static_cast<size_t>(unitSprite)).getHeight();
                        }
                        SDL_Rect sentryRect = calculateUnitBoundingBox(sentryX, sentryY, sW, sH, true, 2, nullptr);
                        if (vx >= sentryRect.x - 2 && vx < sentryRect.x + sentryRect.w + 2 &&
                            vy >= sentryRect.y - 2 && vy < sentryRect.y + sentryRect.h + 2) {
                            if (gu.kind == GateUnitInfo::Kind::OutsideUnit) {
                                _activeUnitType = ActiveUnitType::MilitaryUnit;
                                _selectedMilitaryUnitIndex = gu.index;
                                _focusTarget = FocusTarget::SettlementSentry;
                                _activeViewMode = 1;
                                _isDragging = true;
                                _draggedOutsideUnitIndex = gu.globalUnitIndex;
                                _draggedCitizenIndex = -1;
                            } else {
                                _activeUnitType = ActiveUnitType::Citizen;
                                _selectedCitizenIndex = gu.index;
                                _focusTarget = FocusTarget::SettlementSentry;
                                _activeViewMode = 1;
                                _isDragging = true;
                                _draggedCitizenIndex = gu.index;
                                _draggedOutsideUnitIndex = -1;
                            }
                            _dragStartX = vx;
                            _dragStartY = vy;
                            _dragCurrentX = vx;
                            _dragCurrentY = vy;
                            return ScreenResult::Continue;
                        }
                    }

                    // Check indoor workers first
                    auto workerSpots = getIndoorWorkerSpots(col);
                    for (const auto& spot : workerSpots) {
                        SDL_Rect unitBox = calculateUnitBoundingBox(spot.x, spot.y, spot.w, spot.h, true, 2, nullptr);
                        if (vx >= unitBox.x && vx < unitBox.x + unitBox.w && vy >= unitBox.y && vy < unitBox.y + unitBox.h) {
                            _activeUnitType = ActiveUnitType::Citizen;
                            _selectedCitizenIndex = spot.citizenIndex;
                            _focusTarget = FocusTarget::SettlementBuilding;
                            _isDragging = true;
                            _draggedCitizenIndex = spot.citizenIndex;
                            _dragStartX = vx;
                            _dragStartY = vy;
                            _dragCurrentX = vx;
                            _dragCurrentY = vy;
                            return ScreenResult::Continue;
                        }
                    }

                    // Check indoor buildings for assignment or selection
                    struct ClickableBldg {
                        uint8_t occupation;
                        BuildingPos pos;
                        int w;
                        int h;
                        bool built;
                    };
                    const ClickableBldg bldgs[] = {
                        {17, layout.townHall, 53, 37, col.buildings.townHall > 0},
                        {11, layout.weaversHouse, 23, 27, col.buildings.weaversHouse > 0},
                        {10, layout.tobacconistsHouse, 23, 27, col.buildings.tobacconistsHouse > 0},
                        {9,  layout.rumDistillersHouse, 23, 27, col.buildings.rumDistillersHouse > 0},
                        {12, layout.furTradersHouse, 23, 27, col.buildings.furTradersHouse > 0},
                        {13, layout.carpentersShop, 44, 22, col.buildings.carpentersShop > 0},
                        {14, layout.blacksmithsHouse, 23, 27, col.buildings.blacksmithsHouse > 0},
                        {16, layout.church, 53, 37, col.buildings.church > 0},
                        {18, layout.schoolhouse, 44, 22, col.buildings.schoolhouse > 0},
                        {15, layout.armory, 44, 22, col.buildings.armory > 0},
                        {8,  layout.docks, 75, 48, col.buildings.docks > 0}
                    };

                    for (const auto& b : bldgs) {
                        if (!b.built) continue;
                        if (vx >= b.pos.x && vx < b.pos.x + b.w && vy >= b.pos.y && vy < b.pos.y + b.h) {
                            int indoorWorker = -1;
                            for (int i = 0; i < static_cast<int>(col.population); ++i) {
                                if (col.occupation[i] == b.occupation) {
                                    bool workingOutside = false;
                                    for (int t = 0; t < 8; ++t) {
                                        if (col.tiles[t] == i) { workingOutside = true; break; }
                                    }
                                    if (!workingOutside) {
                                        indoorWorker = i;
                                        break;
                                    }
                                }
                            }
                            if (indoorWorker >= 0) {
                                _activeUnitType = ActiveUnitType::Citizen;
                                _selectedCitizenIndex = indoorWorker;
                                _focusTarget = FocusTarget::SettlementBuilding;
                                _isDragging = true;
                                _draggedCitizenIndex = indoorWorker;
                                _dragStartX = vx;
                                _dragStartY = vy;
                                _dragCurrentX = vx;
                                _dragCurrentY = vy;
                                return ScreenResult::Continue;
                            }
                        }
                    }
                }

                // 10. Click on Military Units in Tab 1 (vx in 206..303, vy in 128..179 when _activeViewMode == 1)
                if (_activeViewMode == 1 && vx >= 206 && vx <= 303 && vy >= 128 && vy <= 179) {
                    int curX = 212;
                    size_t m = 0;
                    for (; m < militaryUnits.size(); ++m) {
                        const auto& u = _gameState->getUnits()[militaryUnits[m]];
                        int spriteIdx = EntityRenderer::getUnitSpriteIndex(u);
                        int sW = 8, sH = 16;
                        if (iconsSS && iconsSS->data && spriteIdx >= 0 && static_cast<size_t>(spriteIdx) < iconsSS->data->getSpriteCount()) {
                            sW = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getWidth();
                            sH = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getHeight();
                        }
                        bool isWide = (sW >= 12);
                        int unitSpriteX = isWide ? (curX + 2) : (curX + 3);
                        int unitSpriteY = 174 - sH;
                        int badgeX = isWide ? (unitSpriteX + 2) : (unitSpriteX + sW - 1);
                        int badgeY = isWide ? 158 : 165;
                        int badgeW = 7;
                        int badgeH = 9;
                        SDL_Rect badgeRect{badgeX, badgeY, badgeW, badgeH};
                        int padX = isWide ? 0 : 1;
                        SDL_Rect unitRect = calculateUnitBoundingBox(unitSpriteX, unitSpriteY, sW, sH, true, 2, &badgeRect, padX, 1);

                        if (unitRect.x + unitRect.w > 304) {
                            break;
                        }
                        if (vx >= unitRect.x && vx < unitRect.x + unitRect.w &&
                            vy >= unitRect.y && vy < unitRect.y + unitRect.h) {
                            _activeUnitType = ActiveUnitType::MilitaryUnit;
                            _selectedMilitaryUnitIndex = static_cast<int>(m);
                            _focusTarget = FocusTarget::MilitaryTabUnit;
                            _isDragging = true;
                            _draggedOutsideUnitIndex = militaryUnits[m];
                            _draggedCitizenIndex = -1;
                            _dragStartX = vx;
                            _dragStartY = vy;
                            _dragCurrentX = vx;
                            _dragCurrentY = vy;
                            return ScreenResult::Continue;
                        }
                        curX = unitRect.x + unitRect.w + 1;
                    }

                    int overflowX = 212;
                    for (; m < militaryUnits.size(); ++m) {
                        const auto& u = _gameState->getUnits()[militaryUnits[m]];
                        int spriteIdx = EntityRenderer::getUnitSpriteIndex(u);
                        int sW = 8, sH = 16;
                        if (iconsSS && iconsSS->data && spriteIdx >= 0 && static_cast<size_t>(spriteIdx) < iconsSS->data->getSpriteCount()) {
                            sW = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getWidth();
                            sH = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getHeight();
                        }
                        int miniW = std::max(1, static_cast<int>(std::round(sW / 2.5f)));
                        int miniH = std::max(1, static_cast<int>(std::round(sH / 2.5f)));
                        int miniY = 156 - miniH;
                        if (overflowX + miniW > 303) break;

                        SDL_Rect miniRect{overflowX - 1, miniY - 1, miniW + 2, miniH + 2};
                        if (vx >= miniRect.x && vx < miniRect.x + miniRect.w &&
                            vy >= miniRect.y && vy < miniRect.y + miniRect.h) {
                            _activeUnitType = ActiveUnitType::MilitaryUnit;
                            _selectedMilitaryUnitIndex = static_cast<int>(m);
                            _focusTarget = FocusTarget::MilitaryTabUnit;
                            _isDragging = true;
                            _draggedOutsideUnitIndex = militaryUnits[m];
                            _draggedCitizenIndex = -1;
                            _dragStartX = vx;
                            _dragStartY = vy;
                            _dragCurrentX = vx;
                            _dragCurrentY = vy;
                            return ScreenResult::Continue;
                        }
                        overflowX += miniW + 2;
                    }
                }

                // 11. Click on present ships / wagon trains in harbor
                auto dockUnits = getColonyDockUnitIndices(col);
                if (!dockUnits.empty()) {
                    int curShipX = kDockStartX;
                    int maxDock = std::min<int>(kMaxDockShips, static_cast<int>(dockUnits.size()));
                    for (int i = 0; i < maxDock; ++i) {
                        const auto& u = _gameState->getUnits()[dockUnits[i]];
                        int spriteIdx = EntityRenderer::getUnitSpriteIndex(u);
                        int spriteW = 14;
                        int spriteH = 16;
                        if (iconsSS && iconsSS->data && spriteIdx >= 0 && static_cast<size_t>(spriteIdx) < iconsSS->data->getSpriteCount()) {
                            spriteW = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getWidth();
                            spriteH = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getHeight();
                        }
                        const auto uType = static_cast<Colonize::UnitType>(u.type);
                        const bool isWagon = (uType == Colonize::UnitType::WagonTrain);
                        const int unitSpriteX = curShipX + (16 - spriteW);
                        const int unitSpriteY = isWagon ? (kDockStartY + 2) : kDockStartY;
                        int badgeX = unitSpriteX + spriteW - 7;
                        if (isWagon) {
                            badgeX = curShipX + 6;
                        } else if (uType == Colonize::UnitType::Caravel || uType == Colonize::UnitType::Merchantman) {
                            badgeX = curShipX;
                        }
                        const SDL_Rect badgeRect{badgeX, unitSpriteY, 7, 9};
                        const SDL_Rect unitRect = calculateUnitBoundingBox(unitSpriteX, unitSpriteY, spriteW, spriteH, true, 2, &badgeRect, 1, 1);
                        if (vx >= unitRect.x && vx < unitRect.x + unitRect.w &&
                            vy >= unitRect.y && vy < unitRect.y + unitRect.h) {
                            if (_activeUnitType == ActiveUnitType::MilitaryUnit &&
                                _selectedMilitaryUnitIndex >= 0 &&
                                _selectedMilitaryUnitIndex < static_cast<int>(militaryUnits.size())) {
                                int unitIdx = militaryUnits[_selectedMilitaryUnitIndex];
                                int shipIdx = dockUnits[i];
                                if (_gameData && MovementSystem::boardUnitOntoShip(*_gameState, *_gameData, unitIdx, shipIdx)) {
                                    _activeUnitType = ActiveUnitType::Citizen;
                                    _selectedDockUnitIndex = i;
                                    return ScreenResult::Continue;
                                }
                            }
                            _selectedDockUnitIndex = i;
                            return ScreenResult::Continue;
                        }
                        curShipX += kDockShipStepX;
                    }

                    if (dockUnits.size() > kMaxDockShips) {
                        int boatX = kMiniBoatStartX;
                        int boatY = kMiniBoatStartY;
                        for (size_t i = kMaxDockShips; i < dockUnits.size(); ++i) {
                            if (boatY > kMiniBoatStartY + 2 * kMiniBoatStepY) break;
                            if (vx >= boatX - 1 && vx <= boatX + 3 && vy >= boatY - 1 && vy <= boatY + 4) {
                                if (_activeUnitType == ActiveUnitType::MilitaryUnit &&
                                    _selectedMilitaryUnitIndex >= 0 &&
                                    _selectedMilitaryUnitIndex < static_cast<int>(militaryUnits.size())) {
                                    int unitIdx = militaryUnits[_selectedMilitaryUnitIndex];
                                    int shipIdx = dockUnits[i];
                                    if (_gameData && MovementSystem::boardUnitOntoShip(*_gameState, *_gameData, unitIdx, shipIdx)) {
                                        _activeUnitType = ActiveUnitType::Citizen;
                                        _selectedDockUnitIndex = static_cast<int>(i);
                                        return ScreenResult::Continue;
                                    }
                                }
                                _selectedDockUnitIndex = static_cast<int>(i);
                                return ScreenResult::Continue;
                            }
                            boatX += kMiniBoatStepX;
                            if (boatX + 3 > kMiniBoatMaxX) {
                                boatX = kMiniBoatStartX;
                                boatY += kMiniBoatStepY;
                            }
                        }
                    }
                }

                // 12. Click / drag start on pier cargo spots (disembark passenger unit or unload/drag commodity cargo)
                if (vx >= kCargoSlotStartX && vx < kCargoSlotStartX + 6 * kCargoSlotSpacing &&
                    vy >= kCargoSlotY && vy <= kCargoSlotY + 14) {
                    auto dockUnits = getColonyDockUnitIndices(col);
                    if (!dockUnits.empty() && _selectedDockUnitIndex >= 0 && _selectedDockUnitIndex < static_cast<int>(dockUnits.size())) {
                        int shipIdx = dockUnits[_selectedDockUnitIndex];
                        int slot = (vx - kCargoSlotStartX) / kCargoSlotSpacing;
                        if (slot >= 0 && slot < 6) {
                            auto* ship = _gameState->getUnit(shipIdx);
                            if (ship && slot < ship->holdsOccupied && ship->cargoHold[slot] > 0) {
                                _isDragging = true;
                                _draggedCarrierSlot = slot;
                                _draggedCarrierUnitIdx = shipIdx;
                                _draggedCargoBin = -1;
                                _draggedCitizenIndex = -1;
                                _draggedOutsideUnitIndex = -1;
                                _dragStartX = vx;
                                _dragStartY = vy;
                                _dragCurrentX = vx;
                                _dragCurrentY = vy;
                                return ScreenResult::Continue;
                            } else if (_gameData) {
                                auto contained = MovementSystem::getContainedUnits(*_gameState, *_gameData, shipIdx);
                                if (slot < static_cast<int>(contained.size())) {
                                    int pUnitIdx = contained[slot];
                                    MovementSystem::disembarkUnitFromShip(*_gameState, *_gameData, pUnitIdx);
                                    return ScreenResult::Continue;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    if (event.type == SDL_MOUSEMOTION) {
        if (_isDragging) {
            const float sx = getScaleX();
            const float sy = getScaleY();
            if (sx > 0.0f && sy > 0.0f) {
                _dragCurrentX = static_cast<int>(event.motion.x / sx);
                _dragCurrentY = static_cast<int>(event.motion.y / sy);
            }
        }
        return ScreenResult::Continue;
    }

    if (event.type == SDL_MOUSEBUTTONUP) {
        if (_isDragging && event.button.button == SDL_BUTTON_LEFT) {
            const float sx = getScaleX();
            const float sy = getScaleY();
            if (sx > 0.0f && sy > 0.0f) {
                const int vx = static_cast<int>(event.button.x / sx);
                const int vy = static_cast<int>(event.button.y / sy);
                int draggedCitizen = _draggedCitizenIndex;
                int draggedOutsideUnit = _draggedOutsideUnitIndex;
                int draggedCargo = _draggedCargoBin;
                int draggedCarrierSlot = _draggedCarrierSlot;
                int draggedCarrierUnit = _draggedCarrierUnitIdx;
                _isDragging = false;
                _draggedCitizenIndex = -1;
                _draggedOutsideUnitIndex = -1;
                _draggedCargoBin = -1;
                _draggedCarrierSlot = -1;
                _draggedCarrierUnitIdx = -1;

                if (std::abs(vx - _dragStartX) > 2 || std::abs(vy - _dragStartY) > 2) {
                    if (_gameState && _colonyIndex >= 0 && _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
                        auto& col = _gameState->getColonies()[_colonyIndex];

                        if (draggedCargo >= 0) {
                            auto dockUnits = getColonyDockUnitIndices(col);
                            if (!dockUnits.empty()) {
                                bool droppedOnDock = false;
                                int targetCarrierIdx = dockUnits[_selectedDockUnitIndex < static_cast<int>(dockUnits.size()) ? _selectedDockUnitIndex : 0];
                                int targetSlot = -1;

                                if (vx >= kCargoSlotStartX && vx < kCargoSlotStartX + 6 * kCargoSlotSpacing &&
                                    vy >= kCargoSlotY - 2 && vy <= kCargoSlotY + 16) {
                                    targetSlot = (vx - kCargoSlotStartX) / kCargoSlotSpacing;
                                    if (targetSlot < 0 || targetSlot >= 6) targetSlot = -1;
                                    droppedOnDock = true;
                                } else {
                                    int curShipX = kDockStartX;
                                    int maxDock = std::min<int>(kMaxDockShips, static_cast<int>(dockUnits.size()));
                                    for (int i = 0; i < maxDock; ++i) {
                                        if (vx >= curShipX - 2 && vx < curShipX + kDockShipStepX + 2 && vy >= kDockStartY - 2 && vy <= kDockStartY + 18) {
                                            targetCarrierIdx = dockUnits[i];
                                            _selectedDockUnitIndex = i;
                                            droppedOnDock = true;
                                            break;
                                        }
                                        curShipX += kDockShipStepX;
                                    }
                                    if (!droppedOnDock && vx >= 120 && vx <= 205 && vy >= 128 && vy <= 178) {
                                        droppedOnDock = true;
                                    }
                                }

                                if (droppedOnDock) {
                                    transferCargoToCarrier(col, draggedCargo, targetCarrierIdx, targetSlot);
                                    return ScreenResult::Continue;
                                }
                            }

                            // Dropping on citizen on grass to arm/equip:
                            if (vx >= 2 && vx <= 121 && vy >= 140 && vy <= 161) {
                                int citizenSlot = 0;
                                for (int i = 0; i < static_cast<int>(col.population); ++i) {
                                    int colonistX = 2 + citizenSlot * 8;
                                    int colonistY = 143;
                                    if (vx >= colonistX - 1 && vx <= colonistX + 13 && vy >= colonistY - 1 && vy <= colonistY + 17) {
                                        handleWarehouseBinCitizenInteraction(draggedCargo, i);
                                        return ScreenResult::Continue;
                                    }
                                    citizenSlot++;
                                }
                            }
                            return ScreenResult::Continue;
                        }

                        if (draggedCarrierSlot >= 0 && draggedCarrierUnit >= 0) {
                            if (vy >= 170 || vx < 120 || vx > 205) {
                                unloadCargoFromCarrier(col, draggedCarrierUnit, draggedCarrierSlot);
                                return ScreenResult::Continue;
                            }
                        }

                        int layoutIdx = getBuildingLayoutIndex(_colonyIndex, col);
                        const auto& layout = getBuildingLayout(layoutIdx);

                        struct DropBldg {
                            uint8_t occupation;
                            BuildingPos pos;
                            int w;
                            int h;
                            bool built;
                        };
                        const DropBldg bldgs[] = {
                            {17, layout.townHall, 53, 37, col.buildings.townHall > 0},
                            {11, layout.weaversHouse, 23, 27, col.buildings.weaversHouse > 0},
                            {10, layout.tobacconistsHouse, 23, 27, col.buildings.tobacconistsHouse > 0},
                            {9,  layout.rumDistillersHouse, 23, 27, col.buildings.rumDistillersHouse > 0},
                            {12, layout.furTradersHouse, 23, 27, col.buildings.furTradersHouse > 0},
                            {13, layout.carpentersShop, 44, 22, col.buildings.carpentersShop > 0},
                            {14, layout.blacksmithsHouse, 23, 27, col.buildings.blacksmithsHouse > 0},
                            {16, layout.church, 53, 37, col.buildings.church > 0},
                            {18, layout.schoolhouse, 44, 22, col.buildings.schoolhouse > 0},
                            {15, layout.armory, 44, 22, col.buildings.armory > 0},
                            {8,  layout.docks, 75, 48, col.buildings.docks > 0}
                        };

                        if (draggedCitizen >= 0 && draggedCitizen < static_cast<int>(col.population)) {
                            // Check barrier / fence drop:
                            if (isBarrierAt(vx, vy, layout)) {
                                handleMoveColonistToBarrier(draggedCitizen);
                                return ScreenResult::Continue;
                            }

                            // Check warehouse bins drop:
                            if (vy >= 179 && vy <= 199 && vx < 304) {
                                int bin = std::clamp(vx / 19, 0, 15);
                                handleWarehouseBinCitizenInteraction(bin, draggedCitizen);
                                return ScreenResult::Continue;
                            }

                            // Check grass area drop (freeing colonist to map -> station at gate / barrier):
                            if (vx >= 2 && vx <= 121 && vy >= 140 && vy <= 161) {
                                handleMoveColonistToBarrier(draggedCitizen);
                                return ScreenResult::Continue;
                            }

                            // Check mini-map worked tile drop:
                            if (vx >= 224 && vx < 296 && vy >= 32 && vy < 104) {
                                int dx = (vx - 224) / 24 - 1;
                                int dy = (vy - 32) / 24 - 1;
                                if (dx != 0 || dy != 0) {
                                    int offsetIdx = getTileIndexFromOffset(dx, dy);
                                    if (offsetIdx >= 0 && offsetIdx < 8) {
                                        Colony colonyModel(col, *_gameState, _gameData.get());
                                        if (!colonyModel.isTileWorked(offsetIdx) || colonyModel.getWorkerCitizenIndex(offsetIdx) != draggedCitizen) {
                                            if (checkAndPromptIndianLandDialog(offsetIdx, draggedCitizen, -1)) {
                                                return ScreenResult::Continue;
                                            }
                                            Colony::assignToTile(col, offsetIdx, draggedCitizen, *_gameState, _gameData.get());
                                            _focusTarget = FocusTarget::MiniMapTile;
                                            _selectedCitizenIndex = draggedCitizen;
                                            return ScreenResult::Continue;
                                        }
                                    }
                                }
                            }

                            // Check indoor buildings drop:
                            for (const auto& b : bldgs) {
                                if (!b.built) continue;
                                if (vx >= b.pos.x && vx < b.pos.x + b.w + 24 && vy >= b.pos.y && vy < b.pos.y + b.h + 8) {
                                    if (col.occupation[draggedCitizen] != b.occupation && Colony::canAssignToBuilding(col, b.occupation)) {
                                        Colony::assignToBuilding(col, draggedCitizen, b.occupation);
                                        _focusTarget = FocusTarget::SettlementBuilding;
                                        _selectedCitizenIndex = draggedCitizen;
                                        return ScreenResult::Continue;
                                    }
                                    break;
                                }
                            }
                        } else if (draggedOutsideUnit >= 0 && _gameState && draggedOutsideUnit < static_cast<int>(_gameState->getUnits().size())) {
                            // Check warehouse bins drop (e.g. horses to mount dragoon)
                            if (vy >= 179 && vy <= 199 && vx < 304) {
                                int bin = std::clamp(vx / 19, 0, 15);
                                if (bin == 8 && Colony::canMountDragoon(col, draggedOutsideUnit, *_gameState)) {
                                    Colony::mountDragoon(col, *_gameState, draggedOutsideUnit);
                                    return ScreenResult::Continue;
                                }
                            }

                            // Check mini-map worked tile drop (joining colony as outdoor worker)
                            if (vx >= 224 && vx < 296 && vy >= 32 && vy < 104) {
                                int dx = (vx - 224) / 24 - 1;
                                int dy = (vy - 32) / 24 - 1;
                                if (dx != 0 || dy != 0) {
                                    int offsetIdx = getTileIndexFromOffset(dx, dy);
                                    if (offsetIdx >= 0 && offsetIdx < 8) {
                                        if (Colony::canAddUnitToColony(col, draggedOutsideUnit, *_gameState)) {
                                            if (checkAndPromptIndianLandDialog(offsetIdx, -1, draggedOutsideUnit)) {
                                                return ScreenResult::Continue;
                                            }
                                            int newIdx = Colony::addUnitToColony(col, *_gameState, draggedOutsideUnit);
                                            if (newIdx >= 0) {
                                                Colony::assignToTile(col, offsetIdx, newIdx, *_gameState, _gameData.get());
                                                _activeUnitType = ActiveUnitType::Citizen;
                                                _selectedCitizenIndex = newIdx;
                                                _focusTarget = FocusTarget::MiniMapTile;
                                                return ScreenResult::Continue;
                                            }
                                        }
                                    }
                                }
                            }

                            // Check indoor buildings drop (joining colony as indoor worker)
                            for (const auto& b : bldgs) {
                                if (!b.built) continue;
                                if (vx >= b.pos.x && vx < b.pos.x + b.w + 24 && vy >= b.pos.y && vy < b.pos.y + b.h + 8) {
                                    if (Colony::canAddUnitToColony(col, draggedOutsideUnit, *_gameState) && Colony::canAssignToBuilding(col, b.occupation)) {
                                        int newIdx = Colony::addUnitToColony(col, *_gameState, draggedOutsideUnit);
                                        if (newIdx >= 0) {
                                            Colony::assignToBuilding(col, newIdx, b.occupation);
                                            _activeUnitType = ActiveUnitType::Citizen;
                                            _selectedCitizenIndex = newIdx;
                                            _focusTarget = FocusTarget::SettlementBuilding;
                                            return ScreenResult::Continue;
                                        }
                                    }
                                    break;
                                }
                            }

                            // Check dock transport drop (boarding transport)
                            auto dockUnits = getColonyDockUnitIndices(col);
                            if (!dockUnits.empty()) {
                                int targetShipIdx = -1;
                                int curShipX = kDockStartX;
                                int maxDock = std::min<int>(kMaxDockShips, static_cast<int>(dockUnits.size()));
                                for (int i = 0; i < maxDock; ++i) {
                                    if (vx >= curShipX - 2 && vx < curShipX + kDockShipStepX + 2 && vy >= kDockStartY - 2 && vy <= kDockStartY + 18) {
                                        targetShipIdx = dockUnits[i];
                                        break;
                                    }
                                    curShipX += kDockShipStepX;
                                }
                                if (targetShipIdx < 0 && vx >= 120 && vx <= 205 && vy >= 128 && vy <= 178) {
                                    targetShipIdx = dockUnits[0];
                                }
                                if (targetShipIdx >= 0) {
                                    if (_gameData && MovementSystem::boardUnitOntoShip(*_gameState, *_gameData, draggedOutsideUnit, targetShipIdx)) {
                                        _activeUnitType = ActiveUnitType::Citizen;
                                        return ScreenResult::Continue;
                                    }
                                }
                            }
                        }
                    }
                } else {
                    if (draggedCitizen >= 0) {
                        openSelectProfessionDialog(draggedCitizen);
                    } else if (draggedOutsideUnit >= 0 && _gameState && _colonyIndex >= 0 && _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
                        const auto& col = _gameState->getColonies()[_colonyIndex];
                        auto militaryUnits = getColonyMilitaryUnitIndices(col);
                        if (_focusTarget == FocusTarget::SettlementSentry && militaryUnits.size() > 1) {
                            _selectedMilitaryUnitIndex = (_selectedMilitaryUnitIndex + 1) % militaryUnits.size();
                        }
                    } else if (draggedCargo >= 0 && _gameState && _colonyIndex >= 0 && _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
                        auto& col = _gameState->getColonies()[_colonyIndex];
                        auto militaryUnits = getColonyMilitaryUnitIndices(col);
                        if (_activeUnitType == ActiveUnitType::Citizen && _selectedCitizenIndex >= 0 && _selectedCitizenIndex < col.population) {
                            handleWarehouseBinCitizenInteraction(draggedCargo, _selectedCitizenIndex);
                        } else if (_activeUnitType == ActiveUnitType::MilitaryUnit && _selectedMilitaryUnitIndex >= 0 && _selectedMilitaryUnitIndex < static_cast<int>(militaryUnits.size())) {
                            int unitIdx = militaryUnits[_selectedMilitaryUnitIndex];
                            if (draggedCargo == 8 && Colony::canMountDragoon(col, unitIdx, *_gameState)) {
                                Colony::mountDragoon(col, *_gameState, unitIdx);
                            }
                        }
                    } else if (draggedCarrierSlot >= 0 && draggedCarrierUnit >= 0 && _gameState && _colonyIndex >= 0 && _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
                        auto& col = _gameState->getColonies()[_colonyIndex];
                        unloadCargoFromCarrier(col, draggedCarrierUnit, draggedCarrierSlot);
                    }
                    return ScreenResult::Continue;
                }
            }
        }
        return ScreenResult::Continue;
    }

    return ScreenResult::Continue;
}

void ColonyScreen::render(SDL_Renderer* renderer) {
    Screen::render(renderer);
    if (!_gameState || _colonyIndex < 0 || _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
        return;
    }

    const auto& colony = _gameState->getColonies()[_colonyIndex];
    const float scaleX = getScaleX();
    const float scaleY = getScaleY();

    Colony colonyModel(const_cast<Colonize::ColonyData&>(colony), *_gameState, _gameData.get());

    _topBarWidget.render(renderer, colony, scaleX, scaleY);
    _lotWidget.render(renderer, colony, colonyModel, scaleX, scaleY);
    _surroundingsWidget.render(renderer, colony, colonyModel, scaleX, scaleY);
    _middleSectionWidget.render(renderer, colony, colonyModel, scaleX, scaleY);
    _warehouseWidget.render(renderer, colony, scaleX, scaleY);
    renderDividers(renderer, scaleX, scaleY);

    if (_isDragging) {
        int spriteIdx = -1;
        if (_draggedCitizenIndex >= 0 && _draggedCitizenIndex < static_cast<int>(colony.population)) {
            spriteIdx = getCitizenSpriteIndex(colony.profession[_draggedCitizenIndex]);
        } else if (_draggedOutsideUnitIndex >= 0 && _gameState && _draggedOutsideUnitIndex < static_cast<int>(_gameState->getUnits().size())) {
            const auto& u = _gameState->getUnits()[_draggedOutsideUnitIndex];
            spriteIdx = EntityRenderer::getUnitSpriteIndex(u);
        } else if (_draggedCargoBin >= 0 && _draggedCargoBin < 16) {
            spriteIdx = 22 + _draggedCargoBin;
        } else if (_draggedCarrierSlot >= 0 && _draggedCarrierUnitIdx >= 0 && _gameState) {
            const auto* carrier = _gameState->getUnit(_draggedCarrierUnitIdx);
            if (carrier && _draggedCarrierSlot < carrier->holdsOccupied && carrier->cargoHold[_draggedCarrierSlot] > 0) {
                int cType = carrier->getCargoItem(_draggedCarrierSlot);
                int qty = carrier->cargoHold[_draggedCarrierSlot];
                spriteIdx = (qty >= 100) ? (22 + cType) : (38 + cType);
            }
        }
        if (spriteIdx >= 0) {
            drawSpriteShadow(renderer, "ICONS.SS", spriteIdx, _dragCurrentX - 4, _dragCurrentY - 8, 2, scaleX, scaleY);
        }
    }

    renderModalDialog(renderer, _activeDialog.get());
}

void ColonyScreen::renderTopBar(SDL_Renderer* renderer, const Colonize::ColonyData& colony, float scaleX, float scaleY) {
    _topBarWidget.render(renderer, colony, scaleX, scaleY);
}

void ColonyScreen::renderSettlementLot(SDL_Renderer* renderer, const Colonize::ColonyData& colony, const Colony& colonyModel, float scaleX, float scaleY) {
    _lotWidget.render(renderer, colony, colonyModel, scaleX, scaleY);
}

void ColonyScreen::renderSurroundingLandsMiniMap(SDL_Renderer* renderer, const Colonize::ColonyData& colony, const Colony& colonyModel, float scaleX, float scaleY) {
    _surroundingsWidget.render(renderer, colony, colonyModel, scaleX, scaleY);
}

void ColonyScreen::renderMiddleSection(SDL_Renderer* renderer, const Colonize::ColonyData& colony, const Colony& colonyModel, float scaleX, float scaleY) {
    _middleSectionWidget.render(renderer, colony, colonyModel, scaleX, scaleY);
}

void ColonyScreen::renderWarehouseBar(SDL_Renderer* renderer, const Colonize::ColonyData& colony, float scaleX, float scaleY) {
    _warehouseWidget.render(renderer, colony, scaleX, scaleY);
}

void ColonyScreen::renderDividers(SDL_Renderer* renderer, float scaleX, float scaleY) {
    const SDL_Color black = getColor(PaletteIndex::Black);
    const int thickX = std::max(1, static_cast<int>(std::lround(scaleX)));
    const int thickY = std::max(1, static_cast<int>(std::lround(scaleY)));
    const int screenW = static_cast<int>(std::lround(320.0f * scaleX));

    // 1. Horizontal bar below top bar (y = 7)
    SDL_Rect topDiv{
        0,
        static_cast<int>(std::lround(7.0f * scaleY)),
        screenW,
        thickY
    };
    Viceroy::drawFilledRect(renderer, black, topDiv);

    // 2. Vertical bar separating settlement section (x=0..199) and right section (x=200..320)
    SDL_Rect vDiv{
        static_cast<int>(std::lround(199.0f * scaleX)),
        static_cast<int>(std::lround(7.0f * scaleY)),
        thickX,
        static_cast<int>(std::lround(121.0f * scaleY))
    };
    Viceroy::drawFilledRect(renderer, black, vDiv);

    // 3. Horizontal bar separating upper sections and lower section (y = 128)
    SDL_Rect midDiv{
        0,
        static_cast<int>(std::lround(128.0f * scaleY)),
        screenW,
        thickY
    };
    Viceroy::drawFilledRect(renderer, black, midDiv);
}

std::string ColonyScreen::getBuildingName(uint8_t buildingId) const {
    if (buildingId == 255) return "Nothing";
    if (_gameData && buildingId < _gameData->getBuildings().size()) {
        std::string n = _gameData->getBuildings()[buildingId].name;
        if (!n.empty()) return n;
    }
    static const char* kBuildings[] = {
        "Stockade", "Fort", "Fortress",
        "Armory", "Magazine", "Arsenal",
        "Docks", "Drydock", "Shipyard",
        "Town Hall", "Custom House",
        "Schoolhouse", "College", "University",
        "Warehouse", "Warehouse Expansion",
        "Stables", "Printing Press", "Newspaper",
        "Weavers House", "Weavers Shop", "Textile Mill",
        "Tobacconists House", "Tobacconists Shop", "Cigar Factory",
        "Rum Distillers House", "Rum Distillery", "Rum Factory",
        "Fur Traders House", "Fur Trading Post", "Fox Trappers Post",
        "Carpenters Shop", "Lumber Mill",
        "Church", "Cathedral",
        "Blacksmiths House", "Blacksmiths Shop", "Iron Works"
    };
    if (buildingId < sizeof(kBuildings) / sizeof(kBuildings[0])) {
        return kBuildings[buildingId];
    }
    return "Building #" + std::to_string(buildingId);
}

std::string ColonyScreen::getProfessionName(uint8_t professionId) const {
    if (_gameData && professionId < _gameData->getProfessions().size()) {
        std::string n = _gameData->getProfessions()[professionId].name;
        if (!n.empty()) return n;
    }
    static const char* kProfessions[] = {
        "Farmer", "Sugar Planter", "Tobacco Planter", "Cotton Planter",
        "Fur Trapper", "Lumberjack", "Ore Miner", "Silver Miner",
        "Fisherman", "Indentured Servant", "Petite Criminal", "Indian Convert",
        "Free Colonist", "Hardened Pioneer", "Veteran Soldier", "Seasoned Scout",
        "Veteran Dragoon", "Jesuit Missionary", "Firebrand Preacher", "Elder Statesman",
        "Master Carpenter", "Master Blacksmith", "Master Gunsmith", "Master Distiller",
        "Master Weaver", "Master Tobacconist", "Master Furrier"
    };
    if (professionId < sizeof(kProfessions) / sizeof(kProfessions[0])) {
        return kProfessions[professionId];
    }
    if (professionId == 28) return "Free Colonist";
    return "Colonist (" + std::to_string(professionId) + ")";
}

std::string ColonyScreen::getOccupationName(uint8_t occupationId) const {
    switch (occupationId) {
        case 0: return "Farming";
        case 1: return "Sugar Planting";
        case 2: return "Tobacco Planting";
        case 3: return "Cotton Planting";
        case 4: return "Fur Trapping";
        case 5: return "Lumberjacking";
        case 6: return "Ore Mining";
        case 7: return "Silver Mining";
        case 8: return "Fishing";
        case 9: return "Blacksmithing";
        case 10: return "Weaving";
        case 11: return "Tobacconist";
        case 12: return "Distilling";
        case 13: return "Fur Trading";
        case 14: return "Carpentry";
        case 15: return "Armory Work";
        case 16: return "Preaching";
        case 17: return "Statesman";
        case 18: return "Teaching";
        case 19: return "Grass";
        default: return "Labor (" + std::to_string(occupationId) + ")";
    }
}

std::string ColonyScreen::getTerrainName(uint8_t terrainByte) const {
    uint8_t base = terrainByte & 0x0F;
    static const char* kTerrains[] = {
        "Tundra", "Desert", "Plains", "Prairie",
        "Grassland", "Savannah", "Marsh", "Swamp",
        "Arctic", "Ocean", "Sea Lane"
    };
    if (base < sizeof(kTerrains) / sizeof(kTerrains[0])) {
        return kTerrains[base];
    }
    return "Land";
}

void ColonyScreen::promptClearSpecialtyDialog(int citizenIndex) {
    if (!_gameState || _colonyIndex < 0 || _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) return;
    auto& col = _gameState->getColonies()[_colonyIndex];
    if (!Colony::canClearSpecialty(col, citizenIndex)) return;

    auto dlg = getDialogManager() ? getDialogManager()->createDialog("LOBOTOMIZE") : nullptr;
    if (!dlg) {
        DialogSpec spec;
        spec.name = "LOBOTOMIZE";
        spec.lines = {"Do you wish to clear this colonist's specialty", "(%STRING0) and make him an ordinary free colonist?"};
        spec.options = {{"Yes"}, {"No"}};
        if (getDialogManager()) {
            dlg = getDialogManager()->createDialog(spec);
        } else {
            dlg = std::make_unique<Dialog>(spec);
        }
    }
    if (dlg) {
        std::string profName = getProfessionName(col.profession[citizenIndex]);
        dlg->setPlaceholder("%STRING0", profName);
        dlg->setOptionActivatedCallback([this, citizenIndex](Dialog& /*dialog*/, int optionIndex) {
            if (optionIndex == 0) { // Yes
                if (_gameState && _colonyIndex >= 0 && _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
                    auto& colony = _gameState->getColonies()[_colonyIndex];
                    Colony::clearSpecialty(colony, citizenIndex);
                }
            }
            _activeDialog.reset();
        });
        _activeDialog = std::move(dlg);
    }
}

void ColonyScreen::openConstructionDialog(int page) {
    if (!_gameState || _colonyIndex < 0 || _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) return;
    auto& col = _gameState->getColonies()[_colonyIndex];

    auto projects = Colony::getAvailableConstructionProjects(col, *_gameState, _gameData.get());

    struct ProjectEntry {
        int projectIndex; // 255 = (No Production)
        std::string name;
        std::string rightText;
    };
    std::vector<ProjectEntry> allProjects;

    // 1. (No Production)
    std::string noProdStr = getLabel("CTITLE", 5, "(No Production)");
    allProjects.push_back({255, noProdStr, ""});

    // 2. Available projects
    for (int p : projects) {
        std::string pName = Colony::getProjectName(p, _gameData.get());
        for (char& c : pName) {
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        int cost = Colony::getProjectCost(p, _gameData.get());
        int tools = Colony::getProjectToolsRequired(p, _gameData.get());

        std::string rightText = "(" + std::to_string(cost) + " Hammers)";
        if (tools > 0) {
            rightText += " (" + std::to_string(tools) + " Tools)";
        }
        allProjects.push_back({p, pName, rightText});
    }

    constexpr size_t kMaxProjectsPerPage = 16;
    bool needsPagination = (allProjects.size() > kMaxProjectsPerPage);

    struct DisplayedProjectOption {
        int projectIndex; // -1 for footer
        bool isMore = false;
        bool isPrev = false;
    };
    std::vector<DisplayedProjectOption> dispOptions;

    size_t startIdx = (needsPagination && page > 0) ? kMaxProjectsPerPage : 0;
    size_t endIdx = (needsPagination && page == 0) ? std::min(allProjects.size(), kMaxProjectsPerPage) : allProjects.size();

    DialogSpec spec;
    spec.name = "SELECTPROJECT";
    spec.lines.push_back(getLabel("CTITLE", 4, "Select An Item To Build"));
    spec.smallFont = true; // Small font matching classic DOS dialog style
    spec.width = 194;

    int defaultIdx = 0;
    for (size_t i = startIdx; i < endIdx; ++i) {
        DialogSpec::Option opt;
        opt.text = allProjects[i].name;
        opt.rightText = allProjects[i].rightText;
        spec.options.push_back(opt);
        dispOptions.push_back({allProjects[i].projectIndex, false, false});

        if (allProjects[i].projectIndex == col.buildingInProduction) {
            defaultIdx = static_cast<int>(dispOptions.size() - 1);
        }
    }

    if (needsPagination) {
        if (page == 0) {
            DialogSpec::Option opt;
            opt.text = getLabel("CTITLE", 6, "(More)");
            opt.rightText = getLabel("LABELS", 204, "(F1 for Help)");
            opt.rightTextColor = getColor(PaletteIndex::GoldEmphasis);
            spec.options.push_back(opt);
            dispOptions.push_back({-1, true, false});
        } else {
            DialogSpec::Option opt;
            opt.text = "(Previous)";
            opt.rightText = getLabel("LABELS", 204, "(F1 for Help)");
            opt.rightTextColor = getColor(PaletteIndex::GoldEmphasis);
            spec.options.push_back(opt);
            dispOptions.push_back({-1, false, true});
        }
    } else {
        // Footer with (F1 for Help) on right
        DialogSpec::Option opt;
        opt.text = "";
        opt.rightText = getLabel("LABELS", 204, "(F1 for Help)");
        opt.rightTextColor = getColor(PaletteIndex::GoldEmphasis);
        spec.options.push_back(opt);
        dispOptions.push_back({-1, false, false});
    }

    spec.defaultOption = defaultIdx + 1;

    auto dlg = std::make_shared<Dialog>(spec);
    dlg->useSmallFont(true);
    dlg->setSelectedIndex(defaultIdx);

    dlg->setOptionActivatedCallback([this, dispOptions, page](Dialog& /*d*/, int optionIndex) {
        if (optionIndex < 0 || optionIndex >= static_cast<int>(dispOptions.size())) {
            return;
        }
        const auto& opt = dispOptions[optionIndex];
        if (opt.isMore) {
            openConstructionDialog(page + 1);
            return;
        }
        if (opt.isPrev) {
            openConstructionDialog(page - 1);
            return;
        }
        if (opt.projectIndex < 0) {
            return;
        }

        if (!_gameState || _colonyIndex < 0 || _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
            return;
        }
        auto& colony = _gameState->getColonies()[_colonyIndex];
        colony.buildingInProduction = static_cast<uint8_t>(opt.projectIndex);
    });

    _activeDialog = std::move(dlg);
}

void ColonyScreen::promptRushBuyDialog() {
    if (!_gameState || _colonyIndex < 0 || _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) return;
    auto& col = _gameState->getColonies()[_colonyIndex];
    if (col.buildingInProduction == 255) return;

    int cost = Colony::calculateRushBuyCost(col, _gameState, _gameData.get());
    if (cost <= 0) return;

    int humanNation = _gameState->getHumanPlayerIndex();
    if (humanNation < 0 || humanNation >= Colonize::NUM_NATIONS) {
        humanNation = col.nation;
    }
    uint32_t treasury = _gameState->getGold(static_cast<Colonize::Nation>(humanNation));
    std::string projName = Colony::getProjectName(col.buildingInProduction, _gameData.get());

    auto populatePlaceholders = [&](Dialog* dlg) {
        if (!dlg) return;
        dlg->setPlaceholder("%STRING0", projName);
        dlg->setPlaceholder("@STRING0", projName);
        dlg->setPlaceholder("%string0", projName);
        dlg->setPlaceholder("@string0", projName);
        dlg->setPlaceholder("%NUMBER0$", std::to_string(cost));
        dlg->setPlaceholder("%NUMBER0", std::to_string(cost));
        dlg->setPlaceholder("%$NUMBER0", std::to_string(cost));
        dlg->setPlaceholder("%NUMBER1$", std::to_string(treasury));
        dlg->setPlaceholder("%NUMBER1", std::to_string(treasury));
        dlg->setPlaceholder("%$NUMBER1", std::to_string(treasury));
    };

    if (treasury < static_cast<uint32_t>(cost)) {
        auto dlg = getDialogManager() ? getDialogManager()->createDialog("BUYME0") : nullptr;
        if (!dlg) {
            DialogSpec spec;
            spec.name = "BUYME0";
            spec.lines = {"Cost to complete %STRING0: %NUMBER0$.", "^Treasury: %NUMBER1$."};
            if (getDialogManager()) {
                dlg = getDialogManager()->createDialog(spec);
            } else {
                dlg = std::make_unique<Dialog>(spec);
            }
        }
        if (dlg) {
            populatePlaceholders(dlg.get());
            dlg->setOptionActivatedCallback([this](Dialog& /*dialog*/, int /*optionIndex*/) {
                _activeDialog.reset();
            });
            _activeDialog = std::move(dlg);
        }
    } else {
        auto dlg = getDialogManager() ? getDialogManager()->createDialog("BUYME1") : nullptr;
        if (!dlg) {
            DialogSpec spec;
            spec.name = "BUYME1";
            spec.lines = {"Cost to complete %STRING0: %NUMBER0$.", "^Treasury: %NUMBER1$."};
            spec.options = {{"Never mind."}, {"Complete it."}};
            spec.defaultOption = 2;
            if (getDialogManager()) {
                dlg = getDialogManager()->createDialog(spec);
            } else {
                dlg = std::make_unique<Dialog>(spec);
            }
        }
        if (dlg) {
            populatePlaceholders(dlg.get());
            dlg->setSelectedIndex(1);
            dlg->setOptionActivatedCallback([this](Dialog& /*dialog*/, int optionIndex) {
                if (optionIndex == 1) { // Complete it.
                    if (_gameState && _colonyIndex >= 0 && _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
                        auto& colony = _gameState->getColonies()[_colonyIndex];
                        Colony::rushBuyConstruction(colony, *_gameState, _gameData.get());
                    }
                }
                _activeDialog.reset();
            });
            _activeDialog = std::move(dlg);
        }
    }
}

bool ColonyScreen::isBarrierAt(int vx, int vy, const BuildingLayout& layout) const {
    return (vx >= layout.fortification.x && vx < layout.fortification.x + 73 &&
            vy >= layout.fortification.y && vy < layout.fortification.y + 18);
}

void ColonyScreen::handleWarehouseBinCitizenInteraction(int bin, int citizenIdx) {
    if (!_gameState || _colonyIndex < 0 || _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) return;
    auto& col = _gameState->getColonies()[_colonyIndex];
    if (citizenIdx < 0 || citizenIdx >= static_cast<int>(col.population)) return;

    if (bin == 15 && Colony::canArmSoldier(col, citizenIdx)) {
        Colony::armSoldier(col, *_gameState, citizenIdx);
        _activeUnitType = ActiveUnitType::MilitaryUnit;
        auto mil = getColonyMilitaryUnitIndices(col);
        _selectedMilitaryUnitIndex = mil.empty() ? 0 : static_cast<int>(mil.size() - 1);
    } else if ((bin == 14 || bin == 13) && Colony::canEquipPioneer(col, citizenIdx)) {
        Colony::equipPioneer(col, *_gameState, citizenIdx);
        _activeUnitType = ActiveUnitType::MilitaryUnit;
        auto mil = getColonyMilitaryUnitIndices(col);
        _selectedMilitaryUnitIndex = mil.empty() ? 0 : static_cast<int>(mil.size() - 1);
    }
}

void ColonyScreen::handleMoveColonistToBarrier(int citizenIdx) {
    if (!_gameState || _colonyIndex < 0 || _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) return;
    auto& col = _gameState->getColonies()[_colonyIndex];
    if (citizenIdx < 0 || citizenIdx >= static_cast<int>(col.population)) return;

    // Check stockade / fort / fortress restriction: cannot reduce population below 3
    if (!Colony::canRemoveColonistToBarrier(col)) {
        promptKeepStockadeDialog();
        return;
    }

    openBarrierProfessionDialog(citizenIdx);
}

void ColonyScreen::openBarrierProfessionDialog(int citizenIndex) {
    if (!_gameState || _colonyIndex < 0 || _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
        return;
    }
    auto& colony = _gameState->getColonies()[_colonyIndex];
    if (citizenIndex < 0 || citizenIndex >= static_cast<int>(colony.population)) {
        return;
    }

    uint8_t currentProf = colony.profession[citizenIndex];
    uint8_t currentOcc = colony.occupation[citizenIndex];

    std::string expertTitle = "Free Colonists";
    std::string currentOccName = "Colonist";
    if (_gameData) {
        int profLookup = (currentProf == 28) ? 19 : currentProf;
        if (const auto* pInfo = _gameData->getProfessionByIndex(profLookup)) {
            if (!pInfo->expertTitle.empty()) {
                expertTitle = pInfo->expertTitle;
            }
        }
        if (const auto* occInfo = _gameData->getProfessionByIndex(currentOcc)) {
            if (!occInfo->name.empty()) {
                currentOccName = occInfo->name;
            }
        }
    }

    std::string titlePrefix = getLabel("CTITLE", 8, "Select a Profession for");
    if (!titlePrefix.empty() && titlePrefix.back() != ' ') {
        titlePrefix += " ";
    }
    std::string dialogTitle = titlePrefix + expertTitle + " (" + currentOccName + "):";

    DialogSpec spec;
    spec.name = "SELECT_BARRIER_PROFESSION";
    spec.lines.push_back(dialogTitle);
    spec.smallFont = true;
    spec.width = 194;

    std::string colonistName = "Colonist";
    std::string pioneerName = "Pioneer";
    std::string soldierName = "Soldier";
    std::string scoutName = "Scout";
    std::string dragoonName = "Dragoon";

    std::string toolsName = "Tools";
    std::string musketsName = "Muskets";
    std::string horsesName = "Horses";

    if (_gameData) {
        if (const auto* p19 = _gameData->getProfessionByIndex(19)) colonistName = p19->name;
        if (const auto* p20 = _gameData->getProfessionByIndex(20)) pioneerName = p20->name;
        if (const auto* p21 = _gameData->getProfessionByIndex(21)) soldierName = p21->name;
        if (const auto* p22 = _gameData->getProfessionByIndex(22)) scoutName = p22->name;
        if (const auto* p23 = _gameData->getProfessionByIndex(23)) dragoonName = p23->name;

        if (const auto* cTools = _gameData->getCargoByIndex(static_cast<int>(Colonize::CargoType::Tools))) toolsName = cTools->name;
        if (const auto* cMuskets = _gameData->getCargoByIndex(static_cast<int>(Colonize::CargoType::Muskets))) musketsName = cMuskets->name;
        if (const auto* cHorses = _gameData->getCargoByIndex(static_cast<int>(Colonize::CargoType::Horses))) horsesName = cHorses->name;
    }

    const int16_t stockTools = colony.stock[static_cast<int>(Colonize::CargoType::Tools)];
    const int16_t stockMuskets = colony.stock[static_cast<int>(Colonize::CargoType::Muskets)];
    const int16_t stockHorses = colony.stock[static_cast<int>(Colonize::CargoType::Horses)];

    // Option 0: Current Profession (stay at current assignment)
    {
        DialogSpec::Option opt;
        opt.text = currentOccName;
        opt.enabled = true;
        spec.options.push_back(opt);
    }

    // Option 1: Colonist (release to map)
    {
        DialogSpec::Option opt;
        opt.text = colonistName;
        opt.enabled = true;
        spec.options.push_back(opt);
    }

    // Option 2: Pioneer (multiples of 20 tools up to 100)
    int pioneerTools = std::min(100, (stockTools / 20) * 20);
    {
        DialogSpec::Option opt;
        opt.text = pioneerName;
        if (pioneerTools >= 20) {
            opt.rightText = "(" + std::to_string(pioneerTools) + " " + toolsName + ")";
            opt.enabled = true;
        } else {
            opt.rightText = "(100 " + toolsName + ")";
            opt.enabled = false;
        }
        spec.options.push_back(opt);
    }

    // Option 3: Soldier (50 Muskets)
    {
        DialogSpec::Option opt;
        opt.text = soldierName;
        opt.rightText = "(50 " + musketsName + ")";
        opt.enabled = (stockMuskets >= 50);
        spec.options.push_back(opt);
    }

    // Option 4: Scout (50 Horses)
    {
        DialogSpec::Option opt;
        opt.text = scoutName;
        opt.rightText = "(50 " + horsesName + ")";
        opt.enabled = (stockHorses >= 50);
        spec.options.push_back(opt);
    }

    // Option 5: Dragoon (50 Muskets) (50 Horses)
    {
        DialogSpec::Option opt;
        opt.text = dragoonName;
        opt.rightText = "(50 " + musketsName + ") (50 " + horsesName + ")";
        opt.enabled = (stockMuskets >= 50 && stockHorses >= 50);
        spec.options.push_back(opt);
    }

    // Option 6: Footer with (F1 for Help) on right
    {
        DialogSpec::Option opt;
        opt.text = "";
        opt.rightText = getLabel("LABELS", 204, "(F1 for Help)");
        opt.rightTextColor = getColor(PaletteIndex::GoldEmphasis);
        opt.enabled = false;
        spec.options.push_back(opt);
    }

    spec.defaultOption = 1; // 1-indexed: Option 0 selected by default (stay in colony)

    auto dlg = std::make_unique<Dialog>(spec);
    dlg->useSmallFont(true);
    dlg->setSelectedIndex(0);

    dlg->setOptionActivatedCallback([this, citizenIndex, pioneerTools](Dialog& /*d*/, int optionIndex) {
        if (!_gameState || _colonyIndex < 0 || _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
            _activeDialog.reset();
            return;
        }
        auto& col = _gameState->getColonies()[_colonyIndex];
        if (citizenIndex < 0 || citizenIndex >= static_cast<int>(col.population)) {
            _activeDialog.reset();
            return;
        }

        if (optionIndex == 0) {
            // Stay at current assignment in colony
            _activeDialog.reset();
            return;
        }

        if (col.population == 1) {
            promptAbandonColonyDialog(citizenIndex, optionIndex, pioneerTools);
            return;
        }

        if (optionIndex == 1) {
            Colony::removeColonistToMap(col, *_gameState, citizenIndex);
        } else if (optionIndex == 2) {
            Colony::equipPioneer(col, *_gameState, citizenIndex, pioneerTools);
        } else if (optionIndex == 3) {
            Colony::armSoldier(col, *_gameState, citizenIndex);
        } else if (optionIndex == 4) {
            Colony::equipScout(col, *_gameState, citizenIndex);
        } else if (optionIndex == 5) {
            Colony::armDragoon(col, *_gameState, citizenIndex);
        }

        auto outsideUnits = getColonyMilitaryUnitIndices(col);
        _activeUnitType = ActiveUnitType::MilitaryUnit;
        _selectedMilitaryUnitIndex = outsideUnits.empty() ? 0 : static_cast<int>(outsideUnits.size() - 1);
        _focusTarget = FocusTarget::SettlementSentry;
        _activeViewMode = 1;
        if (_selectedCitizenIndex >= col.population) {
            _selectedCitizenIndex = std::max(0, static_cast<int>(col.population) - 1);
        }

        _activeDialog.reset();
    });

    _activeDialog = std::move(dlg);
}

void ColonyScreen::promptAbandonColonyDialog(int citizenIdx, int optionIndex, int pioneerTools) {
    if (!_gameState || _colonyIndex < 0 || _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) return;
    const auto& col = _gameState->getColonies()[_colonyIndex];

    auto dlg = getDialogManager() ? getDialogManager()->createDialog("ABANDON") : nullptr;
    if (!dlg) {
        DialogSpec spec;
        spec.name = "ABANDON";
        spec.lines = {
            "Shall we indeed {abandon} our %STRING0 colony,",
            "Your Excellency, forfeiting all of our hard work",
            "here?"
        };
        spec.options = {
            {"Yes, it is God's will."},
            {"Never! That would be folly."}
        };
        if (getDialogManager()) {
            dlg = getDialogManager()->createDialog(spec);
        } else {
            dlg = std::make_unique<Dialog>(spec);
        }
    }
    if (dlg) {
        dlg->setPortraitAsset("MSS5.SS");
        dlg->setPlaceholder("%STRING0", std::string(col.name));
        dlg->setOptionActivatedCallback([this, citizenIdx, optionIndex, pioneerTools](Dialog& /*dialog*/, int opt) {
            if (opt == 0) { // Yes, it is God's will.
                if (_gameState && _colonyIndex >= 0 && _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
                    auto& col = _gameState->getColonies()[_colonyIndex];
                    if (optionIndex == 1) {
                        Colony::removeColonistToMap(col, *_gameState, citizenIdx);
                    } else if (optionIndex == 2) {
                        Colony::equipPioneer(col, *_gameState, citizenIdx, pioneerTools);
                    } else if (optionIndex == 3) {
                        Colony::armSoldier(col, *_gameState, citizenIdx);
                    } else if (optionIndex == 4) {
                        Colony::equipScout(col, *_gameState, citizenIdx);
                    } else if (optionIndex == 5) {
                        Colony::armDragoon(col, *_gameState, citizenIdx);
                    } else {
                        Colony::abandonColony(_colonyIndex, *_gameState, citizenIdx);
                    }
                    if (_colonyIndex < static_cast<int>(_gameState->getColonies().size()) &&
                        _gameState->getColonies()[_colonyIndex].population == 0) {
                        _gameState->getColonies().erase(_gameState->getColonies().begin() + _colonyIndex);
                    }
                    _pendingPopScreen = true;
                }
            }
            _activeDialog.reset();
        });
        _activeDialog = std::move(dlg);
    }
}

void ColonyScreen::promptKeepStockadeDialog() {
    auto dlg = getDialogManager() ? getDialogManager()->createDialog("KEEPSTOCKADE") : nullptr;
    if (!dlg) {
        DialogSpec spec;
        spec.name = "KEEPSTOCKADE";
        spec.lines = {
            "We cannot voluntarily reduce below {three} the population of a colony",
            "that has a stockade, fort, or fortress."
        };
        spec.options = {{"OK"}};
        if (getDialogManager()) {
            dlg = getDialogManager()->createDialog(spec);
        } else {
            dlg = std::make_unique<Dialog>(spec);
        }
    }
    if (dlg) {
        dlg->setOptionActivatedCallback([this](Dialog& /*dialog*/, int /*optionIndex*/) {
            _activeDialog.reset();
        });
        _activeDialog = std::move(dlg);
    }
}

bool ColonyScreen::checkAndPromptIndianLandDialog(int offsetIdx, int draggedCitizen, int draggedOutsideUnit) {
    if (!_gameState || _colonyIndex < 0 || _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
        return false;
    }
    auto& col = _gameState->getColonies()[_colonyIndex];
    int dx = 0, dy = 0;
    Colony::getOffsetFromTileIndex(offsetIdx, dx, dy);
    int tx = col.x + dx;
    int ty = col.y + dy;
    if (tx < 0 || tx >= Colonize::MAP_WIDTH || ty < 0 || ty >= Colonize::MAP_HEIGHT) {
        return false;
    }

    const uint8_t l2 = _gameState->getTile(2, tx, ty).full;
    const int owner = (l2 >> 4) & 0x0F;
    bool isIndianLand = false;
    int tribeIndex = -1;

    if (owner >= 4 && owner <= 11) {
        isIndianLand = true;
        tribeIndex = owner - 4;
    } else if (owner > 11) {
        for (const auto& tribe : _gameState->getTribes()) {
            if (tribe.population > 0 && std::abs(tribe.x - tx) <= 1 && std::abs(tribe.y - ty) <= 1) {
                isIndianLand = true;
                tribeIndex = (tribe.nation >= 4) ? (tribe.nation - 4) : tribe.nation;
                break;
            }
        }
    }

    // Founding Father exemption: Peter Minuit (Father 2) or Paul Revere (Father 12)
    const bool hasExemption = (_gameState->getFoundingFatherOwner(2) == col.nation ||
                               _gameState->getFoundingFatherOwner(12) == col.nation);

    if (!isIndianLand || hasExemption) {
        return false;
    }

    std::string tribeName = "Indian";
    if (getGameData() && tribeIndex >= 0 && tribeIndex < static_cast<int>(getGameData()->getTribes().size())) {
        tribeName = getGameData()->getTribes()[tribeIndex].singularName;
    }

    int aggr = 0;
    if (tribeIndex >= 0 && tribeIndex < 8) {
        const auto* rel = _gameState->getIndianRelations(tribeIndex);
        if (rel) {
            aggr = rel->aggr[col.nation].aggr;
        }
    }

    int compensation = 100 + aggr;
    if (compensation < 50) compensation = 50;

    int alarmLevel = std::clamp(aggr / 25, 0, 3);
    std::string portraitAsset = "IND" + std::to_string(std::clamp(tribeIndex, 0, 7)) + "A" + std::to_string(alarmLevel) + ".SS";

    auto dlg = getDialogManager() ? getDialogManager()->createDialog("INDIANLAND") : nullptr;
    if (!dlg) {
        DialogSpec spec;
        spec.name = "INDIANLAND";
        spec.width = 190;
        spec.lines = {
            "\"You are trespassing on {%STRING0 land}.",
            "We patiently ask that you leave immediately.\""
        };
        spec.options = {
            {"\"Very well, we shall respect your wishes.\""},
            {"\"We offer you {%NUMBER1$} for this land.\""},
            {"\"You are mistaken; this is OUR land now!\""}
        };
        dlg = std::make_unique<Dialog>(spec);
    }

    dlg->setPortraitAsset(portraitAsset);
    dlg->setPlaceholder("%STRING0", tribeName);
    dlg->setPlaceholder("%NUMBER1", std::to_string(compensation));

    dlg->setOptionActivatedCallback([this, offsetIdx, draggedCitizen, draggedOutsideUnit, tx, ty, tribeIndex, portraitAsset, compensation](Dialog&, int optionIndex) {
        auto& colonies = _gameState->getColonies();
        if (_colonyIndex < 0 || _colonyIndex >= static_cast<int>(colonies.size())) {
            _activeDialog.reset();
            return;
        }
        auto& colony = colonies[_colonyIndex];
        auto colonyNation = static_cast<Colonize::Nation>(colony.nation);

        if (optionIndex == 0) {
            // First choice: cancel drag-drop, colonist stays where they were
            _activeDialog.reset();
        } else if (optionIndex == 1) {
            // Second choice: offer compensation
            uint32_t gold = _gameState->getGold(colonyNation);
            if (gold >= static_cast<uint32_t>(compensation)) {
                _gameState->setGold(colonyNation, gold - compensation);

                // Clear Indian claim in layer 2 and assign to colony nation
                auto t2 = _gameState->getTile(2, tx, ty);
                t2.full = (t2.full & 0x0F) | (static_cast<uint8_t>(colony.nation) << 4);
                _gameState->setTile(2, tx, ty, t2);

                if (draggedCitizen >= 0 && draggedCitizen < static_cast<int>(colony.population)) {
                    Colony colonyModel(colony, *_gameState, _gameData.get());
                    if (!colonyModel.isTileWorked(offsetIdx) || colonyModel.getWorkerCitizenIndex(offsetIdx) != draggedCitizen) {
                        Colony::assignToTile(colony, offsetIdx, draggedCitizen, *_gameState, _gameData.get());
                        _focusTarget = FocusTarget::MiniMapTile;
                        _selectedCitizenIndex = draggedCitizen;
                    }
                } else if (draggedOutsideUnit >= 0) {
                    if (Colony::canAddUnitToColony(colony, draggedOutsideUnit, *_gameState)) {
                        int newIdx = Colony::addUnitToColony(colony, *_gameState, draggedOutsideUnit);
                        if (newIdx >= 0) {
                            Colony::assignToTile(colony, offsetIdx, newIdx, *_gameState, _gameData.get());
                            _activeUnitType = ActiveUnitType::Citizen;
                            _selectedCitizenIndex = newIdx;
                            _focusTarget = FocusTarget::MiniMapTile;
                        }
                    }
                }

                // Show follow-up @INDIANBRIBE Indian message box
                auto bribeDlg = getDialogManager() ? getDialogManager()->createDialog("INDIANBRIBE") : nullptr;
                if (!bribeDlg) {
                    DialogSpec spec;
                    spec.name = "INDIANBRIBE";
                    spec.width = 190;
                    spec.lines = { "\"Very well, we withdraw our objection.\"" };
                    spec.options = { {"OK"} };
                    bribeDlg = std::make_unique<Dialog>(spec);
                }
                bribeDlg->setPortraitAsset(portraitAsset);
                bribeDlg->setOptionActivatedCallback([this](Dialog&, int) {
                    _activeDialog.reset();
                });
                _activeDialog = std::move(bribeDlg);
            } else {
                // Not enough treasury -> @NOTENOUGH treasury advisor message box
                auto notEnoughDlg = getDialogManager() ? getDialogManager()->createDialog("NOTENOUGH") : nullptr;
                if (!notEnoughDlg) {
                    DialogSpec spec;
                    spec.name = "NOTENOUGH";
                    spec.width = 190;
                    spec.lines = {
                        "\"Sadly, your treasury ({%NUMBER0$}) is not large enough to",
                        "back your promise.\""
                    };
                    spec.options = { {"OK"} };
                    notEnoughDlg = std::make_unique<Dialog>(spec);
                }
                notEnoughDlg->setPortraitAsset("MSS2.SS");
                notEnoughDlg->setPlaceholder("%NUMBER0", std::to_string(gold));
                notEnoughDlg->setOptionActivatedCallback([this](Dialog&, int) {
                    _activeDialog.reset();
                });
                _activeDialog = std::move(notEnoughDlg);
            }
        } else if (optionIndex == 2) {
            // Third choice: OUR land now! Clear claim, move colonist, increase tribe alarm
            auto t2 = _gameState->getTile(2, tx, ty);
            t2.full = (t2.full & 0x0F) | (static_cast<uint8_t>(colony.nation) << 4);
            _gameState->setTile(2, tx, ty, t2);

            if (draggedCitizen >= 0 && draggedCitizen < static_cast<int>(colony.population)) {
                Colony colonyModel(colony, *_gameState, _gameData.get());
                if (!colonyModel.isTileWorked(offsetIdx) || colonyModel.getWorkerCitizenIndex(offsetIdx) != draggedCitizen) {
                    Colony::assignToTile(colony, offsetIdx, draggedCitizen, *_gameState, _gameData.get());
                    _focusTarget = FocusTarget::MiniMapTile;
                    _selectedCitizenIndex = draggedCitizen;
                }
            } else if (draggedOutsideUnit >= 0) {
                if (Colony::canAddUnitToColony(colony, draggedOutsideUnit, *_gameState)) {
                    int newIdx = Colony::addUnitToColony(colony, *_gameState, draggedOutsideUnit);
                    if (newIdx >= 0) {
                        Colony::assignToTile(colony, offsetIdx, newIdx, *_gameState, _gameData.get());
                        _activeUnitType = ActiveUnitType::Citizen;
                        _selectedCitizenIndex = newIdx;
                        _focusTarget = FocusTarget::MiniMapTile;
                    }
                }
            }

            if (tribeIndex >= 0 && tribeIndex < 8) {
                auto* rel = _gameState->getIndianRelations(tribeIndex);
                if (rel) {
                    int curAggr = rel->aggr[colony.nation].aggr;
                    rel->aggr[colony.nation].aggr = static_cast<uint8_t>(std::min(100, curAggr + 20));
                }
            }

            _activeDialog.reset();
        }
    });

    _activeDialog = std::move(dlg);
    return true;
}

void ColonyScreen::openSelectProfessionDialog(int citizenIndex, int page) {
    if (!_gameState || _colonyIndex < 0 || _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
        return;
    }
    auto& colony = _gameState->getColonies()[_colonyIndex];
    if (citizenIndex < 0 || citizenIndex >= static_cast<int>(colony.population)) {
        return;
    }

    uint8_t currentProf = colony.profession[citizenIndex];
    uint8_t currentOcc = colony.occupation[citizenIndex];

    std::string expertTitle = "Free Colonists";
    std::string currentOccName = "Colonist";
    if (_gameData) {
        if (const auto* pInfo = _gameData->getProfessionByIndex(currentProf)) {
            if (!pInfo->expertTitle.empty()) {
                expertTitle = pInfo->expertTitle;
            }
        }
        if (const auto* occInfo = _gameData->getProfessionByIndex(currentOcc)) {
            if (!occInfo->name.empty()) {
                currentOccName = occInfo->name;
            }
        }
    }

    std::string titlePrefix = getLabel("CTITLE", 8, "Select a Profession for");
    if (!titlePrefix.empty() && titlePrefix.back() != ' ') {
        titlePrefix += " ";
    }
    std::string dialogTitle = titlePrefix + expertTitle + " (" + currentOccName + "):";

    DialogSpec spec;
    spec.name = "SELECT_PROFESSION";
    spec.lines.push_back(dialogTitle);
    spec.smallFont = true; // Use small font (FONTTINY.FF)
    spec.width = 194;

    // Check if citizen is working an outdoor tile currently
    int currentWorkedTile = -1;
    for (int t = 0; t < 8; ++t) {
        if (colony.tiles[t] == citizenIndex) {
            currentWorkedTile = t;
            break;
        }
    }

    struct ProfessionEntry {
        uint8_t occupation;
        std::string name;
        std::string rightText;
    };
    std::vector<ProfessionEntry> allJobs;

    // 1. Outdoor jobs (0..8)
    for (uint8_t job = 0; job <= 8; ++job) {
        std::string jobName;
        std::string cargoName;
        if (_gameData) {
            if (const auto* pInfo = _gameData->getProfessionByIndex(job)) {
                jobName = pInfo->name;
            }
            Colonize::CargoType cType = Colony::getCargoForJob(job);
            if (job == 8) {
                cargoName = getLabel("LABELS", 0, "Fish");
            } else if (const auto* cInfo = _gameData->getCargoByIndex(static_cast<int>(cType))) {
                cargoName = cInfo->name;
            }
        }
        if (jobName.empty()) {
            jobName = "Profession " + std::to_string(job);
        }

        int currentYield = 0;
        if (currentWorkedTile >= 0) {
            currentYield = Colony::calculatePotentialWorkedTileYield(colony, currentWorkedTile, job, currentProf, *_gameState, _gameData.get()).count;
        }
        int maxYield = 0;
        for (int t = 0; t < 8; ++t) {
            int ty = Colony::calculatePotentialWorkedTileYield(colony, t, job, currentProf, *_gameState, _gameData.get()).count;
            maxYield = std::max(maxYield, ty);
        }

        std::string right = std::to_string(currentYield) + "/" + std::to_string(maxYield) + " " + cargoName;
        allJobs.push_back({job, jobName, right});
    }

    // 2. Indoor jobs (built buildings only)
    struct IndoorDef {
        uint8_t occupation;
        int cargoIndex;
        bool isBuilt;
    };
    IndoorDef indoorDefs[] = {
        {9,  9,  colony.buildings.rumDistillersHouse > 0},
        {10, 10, colony.buildings.tobacconistsHouse > 0},
        {11, 11, colony.buildings.weaversHouse > 0},
        {12, 12, colony.buildings.furTradersHouse > 0},
        {13, 16, colony.buildings.carpentersShop > 0},
        {14, 14, colony.buildings.blacksmithsHouse > 0},
        {15, 15, colony.buildings.armory > 0},
        {16, 17, colony.buildings.church > 0},
        {17, 18, colony.buildings.townHall > 0},
        {18, -1, colony.buildings.schoolhouse > 0}
    };

    for (const auto& ind : indoorDefs) {
        if (!ind.isBuilt) continue;
        std::string jobName;
        std::string cargoName;
        if (_gameData) {
            if (const auto* pInfo = _gameData->getProfessionByIndex(ind.occupation)) {
                jobName = pInfo->name;
            }
            if (ind.cargoIndex >= 0) {
                if (const auto* cInfo = _gameData->getCargoByIndex(ind.cargoIndex)) {
                    cargoName = cInfo->name;
                }
            }
        }
        std::string right;
        if (ind.occupation == 18) {
            right = "";
        } else {
            int prod = Colony::calculateIndoorWorkerProduction(colony, ind.occupation, currentProf, *_gameState, _gameData.get());
            right = std::to_string(prod) + " " + cargoName;
        }
        allJobs.push_back({ind.occupation, jobName, right});
    }

    constexpr size_t kMaxJobsPerPage = 16;
    bool needsPagination = (allJobs.size() > kMaxJobsPerPage);

    struct DisplayedOption {
        uint8_t occupation;
        bool isMore = false;
        bool isPrev = false;
    };
    std::vector<DisplayedOption> dispOptions;

    size_t startIdx = (needsPagination && page > 0) ? kMaxJobsPerPage : 0;
    size_t endIdx = (needsPagination && page == 0) ? std::min(allJobs.size(), kMaxJobsPerPage) : allJobs.size();

    int defaultIdx = 0;
    for (size_t i = startIdx; i < endIdx; ++i) {
        DialogSpec::Option opt;
        opt.text = allJobs[i].name;
        opt.rightText = allJobs[i].rightText;
        spec.options.push_back(opt);
        dispOptions.push_back({allJobs[i].occupation, false, false});

        if (allJobs[i].occupation == currentOcc) {
            defaultIdx = static_cast<int>(dispOptions.size() - 1);
        }
    }

    if (needsPagination) {
        if (page == 0) {
            DialogSpec::Option opt;
            opt.text = getLabel("CTITLE", 6, "(More)");
            opt.rightText = getLabel("LABELS", 204, "(F1 for Help)");
            opt.rightTextColor = getColor(PaletteIndex::GoldEmphasis);
            spec.options.push_back(opt);
            dispOptions.push_back({255, true, false});
        } else {
            DialogSpec::Option opt;
            opt.text = "(Previous)";
            opt.rightText = getLabel("LABELS", 204, "(F1 for Help)");
            opt.rightTextColor = getColor(PaletteIndex::GoldEmphasis);
            spec.options.push_back(opt);
            dispOptions.push_back({255, false, true});
        }
    }

    spec.defaultOption = defaultIdx + 1;

    auto dlg = std::make_shared<Dialog>(spec);
    dlg->useSmallFont(true);
    dlg->setSelectedIndex(defaultIdx);

    dlg->setOptionActivatedCallback([this, citizenIndex, dispOptions, page](Dialog& /*d*/, int optionIndex) {
        if (optionIndex < 0 || optionIndex >= static_cast<int>(dispOptions.size())) {
            return;
        }
        const auto& opt = dispOptions[optionIndex];
        if (opt.isMore) {
            openSelectProfessionDialog(citizenIndex, page + 1);
            return;
        }
        if (opt.isPrev) {
            openSelectProfessionDialog(citizenIndex, page - 1);
            return;
        }

        if (!_gameState || _colonyIndex < 0 || _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
            return;
        }
        auto& colony = _gameState->getColonies()[_colonyIndex];
        if (citizenIndex < 0 || citizenIndex >= static_cast<int>(colony.population)) {
            return;
        }

        uint8_t selectedJob = opt.occupation;
        if (selectedJob <= 8) {
            // Raw resource producing job
            int currentTile = -1;
            for (int t = 0; t < 8; ++t) {
                if (colony.tiles[t] == citizenIndex) {
                    currentTile = t;
                    break;
                }
            }

            if (currentTile >= 0) {
                int dx = 0, dy = 0;
                Colony::getOffsetFromTileIndex(currentTile, dx, dy);
                uint8_t l0 = _gameState ? _gameState->getTile(0, colony.x + dx, colony.y + dy).full : 0;
                bool isWater = (l0 & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
                if (isWater) {
                    colony.occupation[citizenIndex] = 8; // Colonist assigned to a sea/lake tile must be a fisherman
                } else if (selectedJob == 8) {
                    int bestWaterTile = -1;
                    int bestYield = -1;
                    for (int t = 0; t < 8; ++t) {
                        if (colony.tiles[t] == -1) {
                            int tdx = 0, tdy = 0;
                            Colony::getOffsetFromTileIndex(t, tdx, tdy);
                            uint8_t tl0 = _gameState ? _gameState->getTile(0, colony.x + tdx, colony.y + tdy).full : 0;
                            if ((tl0 & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea) {
                                int yCount = Colony::calculatePotentialWorkedTileYield(colony, t, 8, colony.profession[citizenIndex], *_gameState, _gameData.get()).count;
                                if (yCount > bestYield) {
                                    bestYield = yCount;
                                    bestWaterTile = t;
                                }
                            }
                        }
                    }
                    if (bestWaterTile >= 0) {
                        Colony::assignToTile(colony, bestWaterTile, citizenIndex, *_gameState, _gameData.get());
                    } else {
                        colony.occupation[citizenIndex] = selectedJob;
                    }
                } else {
                    colony.occupation[citizenIndex] = selectedJob;
                }
                _focusTarget = FocusTarget::MiniMapTile;
            } else {
                // Colonist moves to best unworked tile or first available unworked tile
                int bestTile = -1;
                int bestYield = -1;
                const bool hasExemption = (_gameState && (_gameState->getFoundingFatherOwner(2) == colony.nation || _gameState->getFoundingFatherOwner(12) == colony.nation));
                for (int t = 0; t < 8; ++t) {
                    if (colony.tiles[t] == -1) {
                        if (!hasExemption && _gameState) {
                            int tdx = 0, tdy = 0;
                            Colony::getOffsetFromTileIndex(t, tdx, tdy);
                            int tx = colony.x + tdx;
                            int ty = colony.y + tdy;
                            if (tx >= 0 && tx < Colonize::MAP_WIDTH && ty >= 0 && ty < Colonize::MAP_HEIGHT) {
                                const uint8_t l2 = _gameState->getTile(2, tx, ty).full;
                                const int owner = (l2 >> 4) & 0x0F;
                                if (owner >= 4 && owner <= 11) {
                                    continue;
                                }
                            }
                        }
                        int yCount = Colony::calculatePotentialWorkedTileYield(colony, t, selectedJob, colony.profession[citizenIndex], *_gameState, _gameData.get()).count;
                        if (yCount > bestYield) {
                            bestYield = yCount;
                            bestTile = t;
                        }
                    }
                }
                if (bestTile >= 0) {
                    Colony::assignToTile(colony, bestTile, citizenIndex, *_gameState, _gameData.get());
                    colony.occupation[citizenIndex] = selectedJob;
                    _focusTarget = FocusTarget::MiniMapTile;
                } else {
                    colony.occupation[citizenIndex] = selectedJob;
                    _focusTarget = FocusTarget::GrassCitizen;
                }
            }
        } else {
            // Indoor job in building
            for (int t = 0; t < 8; ++t) {
                if (colony.tiles[t] == citizenIndex) {
                    colony.tiles[t] = -1;
                }
            }
            Colony::assignToBuilding(colony, citizenIndex, selectedJob);
            _focusTarget = FocusTarget::SettlementBuilding;
        }
        _selectedCitizenIndex = citizenIndex;
        _activeUnitType = ActiveUnitType::Citizen;
    });

    _activeDialog = std::move(dlg);
}

} // namespace Viceroy
