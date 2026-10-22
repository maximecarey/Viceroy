#include "screens/ColonyScreen.h"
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
constexpr int kDockStartY = 146;
constexpr int kMaxDockShips = 4;
constexpr int kMiniBoatStartX = 124;
constexpr int kMiniBoatStartY = 139;
constexpr int kMiniBoatMaxX = 201;
constexpr int kMiniBoatStepX = 4;
constexpr int kMiniBoatStepY = 5;

// 4 authentic building layout variants
static const BuildingLayout kBuildingLayouts[4] = {
    // Layout 0: Matches Isabella reference screenshot exactly (+1px DOS top offset)
    {
        /* townHall */        { 87, 12 },
        /* weaversHouse */    { 67, 55 },
        /* tobacconistsHouse*/{ 56, 14 },
        /* rumDistillers */   { 145, 16 },
        /* furTradersHouse */ { 96, 54 },
        /* carpentersShop */  { 15, 103 },
        /* blacksmithsHouse */{ 173, 19 },
        /* church */          { 50, 15 },
        /* schoolhouse */     { 15, 55 },
        /* armory */          { 170, 57 },
        /* warehouse */       { 15, 17 },
        /* stables */         { 68, 97 },
        /* customHouse */     { 140, 17 },
        /* printingPress */   { 64, 25 },
        /* fortification */   { 123, 107 },
        /* docks */           { 123, 56 }
    },
    // Layout 1
    {
        /* townHall */        { 77, 7 },
        /* weaversHouse */    { 133, 16 },
        /* tobacconistsHouse*/{ 64, 56 },
        /* rumDistillers */   { 68, 27 },
        /* furTradersHouse */ { 92, 56 },
        /* carpentersShop */  { 35, 15 },
        /* blacksmithsHouse */{ 166, 18 },
        /* church */          { 45, 56 },
        /* schoolhouse */     { 12, 56 },
        /* armory */          { 168, 56 },
        /* warehouse */       { 12, 16 },
        /* stables */         { 70, 96 },
        /* customHouse */     { 130, 20 },
        /* printingPress */   { 100, 20 },
        /* fortification */   { 126, 110 },
        /* docks */           { 124, 80 }
    },
    // Layout 2
    {
        /* townHall */        { 92, 14 },
        /* weaversHouse */    { 60, 22 },
        /* tobacconistsHouse*/{ 102, 58 },
        /* rumDistillers */   { 72, 58 },
        /* furTradersHouse */ { 136, 20 },
        /* carpentersShop */  { 20, 96 },
        /* blacksmithsHouse */{ 168, 22 },
        /* church */          { 16, 20 },
        /* schoolhouse */     { 16, 58 },
        /* armory */          { 166, 60 },
        /* warehouse */       { 16, 20 },
        /* stables */         { 64, 96 },
        /* customHouse */     { 136, 18 },
        /* printingPress */   { 60, 22 },
        /* fortification */   { 126, 110 },
        /* docks */           { 124, 80 }
    },
    // Layout 3
    {
        /* townHall */        { 84, 12 },
        /* weaversHouse */    { 50, 26 },
        /* tobacconistsHouse*/{ 92, 54 },
        /* rumDistillers */   { 62, 54 },
        /* furTradersHouse */ { 140, 14 },
        /* carpentersShop */  { 18, 100 },
        /* blacksmithsHouse */{ 170, 18 },
        /* church */          { 14, 16 },
        /* schoolhouse */     { 14, 54 },
        /* armory */          { 168, 54 },
        /* warehouse */       { 14, 16 },
        /* stables */         { 66, 94 },
        /* customHouse */     { 138, 14 },
        /* printingPress */   { 56, 24 },
        /* fortification */   { 126, 110 },
        /* docks */           { 124, 80 }
    }
};

} // namespace

ColonyScreen::ColonyScreen(GameState* gameState, int colonyIndex)
    : _topBarWidget(*this)
    , _lotWidget(*this)
    , _surroundingsWidget(*this)
    , _middleSectionWidget(*this)
    , _warehouseWidget(*this)
    , _gameState(gameState)
    , _colonyIndex(colonyIndex) {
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
    switch (static_cast<Colonize::UnitType>(unitType)) {
        case Colonize::UnitType::WagonTrain: return 2;
        case Colonize::UnitType::Caravel:    return 2;
        case Colonize::UnitType::Merchantman: return 4;
        case Colonize::UnitType::Galleon:    return 6;
        case Colonize::UnitType::Privateer:  return 2;
        case Colonize::UnitType::Frigate:    return 4;
        case Colonize::UnitType::ManOWar:    return 6;
        default: return 0;
    }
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
    if (std::string(colony.name) == "Isabella") return 0;
    return (colonyIdx >= 0) ? (colonyIdx % 4) : 0;
}

const BuildingLayout& ColonyScreen::getBuildingLayout(int layoutIdx) const {
    int idx = std::clamp(layoutIdx, 0, 3);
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

int ColonyScreen::getStationedUnitIndex(const Colonize::ColonyData& colony) const {
    auto indices = getColonyMilitaryUnitIndices(colony);
    return indices.empty() ? -1 : indices[0];
}

SDL_Rect ColonyScreen::getBuildingRectForOccupation(uint8_t occupation, const BuildingLayout& layout) const {
    switch (occupation) {
        case 9:  // Preacher (Church)
            return SDL_Rect{layout.church.x, layout.church.y, 53, 37};
        case 10: // Statesman (Town Hall)
        case 17: // Statesman (Town Hall)
            return SDL_Rect{layout.townHall.x, layout.townHall.y, 53, 37};
        case 11: // Carpenter (Carpenters Shop)
            return SDL_Rect{layout.carpentersShop.x, layout.carpentersShop.y, 44, 22};
        case 12: // Blacksmith (Blacksmiths House)
            return SDL_Rect{layout.blacksmithsHouse.x, layout.blacksmithsHouse.y, 23, 27};
        case 13: // Gunsmith (Armory)
        case 18: // Armory Work
            return SDL_Rect{layout.armory.x, layout.armory.y, 44, 22};
        case 14: // Distiller (Rum Distillers House)
            return SDL_Rect{layout.rumDistillersHouse.x, layout.rumDistillersHouse.y, 23, 27};
        case 15: // Weaver (Weavers House)
            return SDL_Rect{layout.weaversHouse.x, layout.weaversHouse.y, 23, 27};
        case 16: // Tobacconist (Tobacconists House)
        case 2:  // Tobacco Planter (when indoor)
            return SDL_Rect{layout.tobacconistsHouse.x, layout.tobacconistsHouse.y, 23, 27};
        case 19: // Teacher (Schoolhouse)
            return SDL_Rect{layout.schoolhouse.x, layout.schoolhouse.y, 44, 22};
        case 8:  // Fisherman (Docks)
            return SDL_Rect{layout.docks.x, layout.docks.y, 75, 48};
        default:
            return SDL_Rect{0, 0, 0, 0};
    }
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
    if (profession <= 26) return 81 + profession; // Specialist
    return 100; // Free Colonist fallback
}

ScreenResult ColonyScreen::handleEvent(const SDL_Event& event) {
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

            default:
                break;
        }
        return ScreenResult::Continue;
    }

    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        const float sx = getScaleX();
        const float sy = getScaleY();
        if (sx <= 0.0f || sy <= 0.0f) return ScreenResult::Continue;

        const int vx = static_cast<int>(event.button.x / sx);
        const int vy = static_cast<int>(event.button.y / sy);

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

        // 4. Click on warehouse cargo bins (y in 179..199, vx < 304)
        if (vy >= 179 && vy <= 199 && vx < 304) {
            _selectedCargoBin = std::clamp(vx / 19, 0, 15);
            return ScreenResult::Continue;
        }

        // 5. Click on 3 view mode buttons (vx in 304..319)
        if (vx >= 304 && vx <= 319) {
            if (vy >= 130 && vy <= 147) {
                _activeViewMode = 0;
                return ScreenResult::Continue;
            } else if (vy >= 148 && vy <= 164) {
                _activeViewMode = 1;
                return ScreenResult::Continue;
            } else if (vy >= 165 && vy <= 182) {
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

            // 6. Click on grass area (colonists and stationed soldiers at x in 2..121, y in 140..161)
            if (vx >= 2 && vx <= 121 && vy >= 140 && vy <= 161) {
                int citizenSlot = 0;
                for (int i = 0; i < static_cast<int>(col.population); ++i) {
                    int colonistX = 2 + citizenSlot * 12;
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
                        return ScreenResult::Continue;
                    }
                    citizenSlot++;
                }

                int milSlot = 0;
                for (size_t m = 0; m < militaryUnits.size(); ++m) {
                    int soldierX = 2 + (citizenSlot + milSlot) * 12 + 3;
                    if (soldierX + 12 > 120) break;
                    int soldierY = 143;
                    const auto& unit = _gameState->getUnits()[militaryUnits[m]];
                    int unitSprite = EntityRenderer::getUnitSpriteIndex(unit);
                    int sW = 8, sH = 16;
                    if (iconsSS && iconsSS->data && unitSprite >= 0 && static_cast<size_t>(unitSprite) < iconsSS->data->getSpriteCount()) {
                        sW = iconsSS->data->getSprite(static_cast<size_t>(unitSprite)).getWidth();
                        sH = iconsSS->data->getSprite(static_cast<size_t>(unitSprite)).getHeight();
                    }
                    if (vx >= soldierX - 1 && vx <= soldierX + sW + 1 && vy >= soldierY - 1 && vy <= soldierY + sH + 1) {
                        _activeUnitType = ActiveUnitType::MilitaryUnit;
                        _selectedMilitaryUnitIndex = static_cast<int>(m);
                        _focusTarget = FocusTarget::GrassSoldier;
                        _activeViewMode = 1;
                        return ScreenResult::Continue;
                    }
                    milSlot++;
                }
            }

            // 7. Click on 3x3 mini-map worked tiles (vx in 224..295, vy in 32..103)
            if (vx >= 224 && vx < 296 && vy >= 32 && vy < 104) {
                int dx = (vx - 224) / 24 - 1;
                int dy = (vy - 32) / 24 - 1;
                if (dx != 0 || dy != 0) {
                    int offsetIdx = getTileIndexFromOffset(dx, dy);
                    Colony colonyModel(const_cast<Colonize::ColonyData&>(col), *_gameState, _gameData.get());
                    if (offsetIdx >= 0 && offsetIdx < 8 && colonyModel.isTileWorked(offsetIdx)) {
                        int cIdx = colonyModel.getWorkerCitizenIndex(offsetIdx);
                        if (cIdx >= 0 && cIdx < static_cast<int>(col.population)) {
                            _activeUnitType = ActiveUnitType::Citizen;
                            _selectedCitizenIndex = cIdx;
                            _focusTarget = FocusTarget::MiniMapTile;
                            return ScreenResult::Continue;
                        }
                    }
                }
            }

            // 8. Click on Settlement Lot (vx in 0..199, vy in 7..127)
            if (vx >= 0 && vx < 199 && vy >= 7 && vy < 127) {
                // Check Sentry unit at gate opening first
                if (!militaryUnits.empty()) {
                    int sentryX = layout.fortification.x + 34;
                    int sentryY = layout.fortification.y + 3;
                    int displayUnitIdx = 0;
                    if (_activeUnitType == ActiveUnitType::MilitaryUnit && _selectedMilitaryUnitIndex >= 0 && _selectedMilitaryUnitIndex < static_cast<int>(militaryUnits.size())) {
                        displayUnitIdx = _selectedMilitaryUnitIndex;
                    }
                    const auto& unit = _gameState->getUnits()[militaryUnits[displayUnitIdx]];
                    int unitSprite = EntityRenderer::getUnitSpriteIndex(unit);
                    int sW = 8, sH = 16;
                    if (iconsSS && iconsSS->data && unitSprite >= 0 && static_cast<size_t>(unitSprite) < iconsSS->data->getSpriteCount()) {
                        sW = iconsSS->data->getSprite(static_cast<size_t>(unitSprite)).getWidth();
                        sH = iconsSS->data->getSprite(static_cast<size_t>(unitSprite)).getHeight();
                    }
                    SDL_Rect sentryRect = calculateUnitBoundingBox(sentryX, sentryY, sW, sH, true, 2, nullptr);
                    if (vx >= sentryRect.x && vx < sentryRect.x + sentryRect.w &&
                        vy >= sentryRect.y && vy < sentryRect.y + sentryRect.h) {
                        _activeUnitType = ActiveUnitType::MilitaryUnit;
                        _selectedMilitaryUnitIndex = displayUnitIdx;
                        _focusTarget = FocusTarget::SettlementSentry;
                        _activeViewMode = 1;
                        return ScreenResult::Continue;
                    }
                }

                // Check indoor buildings where citizens work
                for (int i = 0; i < static_cast<int>(col.population); ++i) {
                    bool workingOutside = false;
                    for (int t = 0; t < 8; ++t) {
                        if (col.tiles[t] == i) {
                            workingOutside = true;
                            break;
                        }
                    }
                    if (!workingOutside) {
                        SDL_Rect bRect = getBuildingRectForOccupation(col.occupation[i], layout);
                        if (bRect.w > 0 && bRect.h > 0) {
                            if (vx >= bRect.x && vx < bRect.x + bRect.w && vy >= bRect.y && vy < bRect.y + bRect.h) {
                                _activeUnitType = ActiveUnitType::Citizen;
                                _selectedCitizenIndex = i;
                                _focusTarget = FocusTarget::SettlementBuilding;
                                return ScreenResult::Continue;
                            }
                        }
                    }
                }
            }

            // 9. Click on Military Units in Tab 1 (vx in 206..303, vy in 128..179 when _activeViewMode == 1)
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
                    int badgeX = isWide ? (unitSpriteX + sW - 7) : (unitSpriteX + sW - 1);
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
                        return ScreenResult::Continue;
                    }
                    overflowX += miniW + 2;
                }
            }

            // 10. Click on present ships / wagon trains in harbor
            auto dockUnits = getColonyDockUnitIndices(col);
            if (!dockUnits.empty()) {
                auto iconsSS = _iconsSheet ? _iconsSheet : (_assetManager ? _assetManager->loadSpriteSheet("ICONS.SS") : nullptr);
                int curShipX = kDockStartX;
                int maxDock = std::min<int>(kMaxDockShips, static_cast<int>(dockUnits.size()));
                for (int i = 0; i < maxDock; ++i) {
                    const auto& u = _gameState->getUnits()[dockUnits[i]];
                    int spriteIdx = EntityRenderer::getUnitSpriteIndex(u);
                    int spriteW = 16;
                    if (iconsSS && iconsSS->data && spriteIdx >= 0 && static_cast<size_t>(spriteIdx) < iconsSS->data->getSpriteCount()) {
                        spriteW = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getWidth();
                    }
                    if (vx >= curShipX && vx < curShipX + spriteW && vy >= kDockStartY && vy <= kDockStartY + 16) {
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
                    curShipX += spriteW + 1;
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

            // 11. Click on pier cargo spots (disembark passenger unit if present)
            if (vx >= kCargoSlotStartX && vx < kCargoSlotStartX + 6 * kCargoSlotSpacing &&
                vy >= kCargoSlotY && vy <= kCargoSlotY + 14) {
                auto dockUnits = getColonyDockUnitIndices(col);
                if (!dockUnits.empty() && _selectedDockUnitIndex >= 0 && _selectedDockUnitIndex < static_cast<int>(dockUnits.size())) {
                    int shipIdx = dockUnits[_selectedDockUnitIndex];
                    int slot = (vx - kCargoSlotStartX) / kCargoSlotSpacing;
                    if (_gameData && slot >= 0 && slot < 6) {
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
    _lotWidget.render(renderer, colony, scaleX, scaleY);
    _surroundingsWidget.render(renderer, colony, colonyModel, scaleX, scaleY);
    _middleSectionWidget.render(renderer, colony, colonyModel, scaleX, scaleY);
    _warehouseWidget.render(renderer, colony, scaleX, scaleY);
    renderDividers(renderer, scaleX, scaleY);
}

void ColonyScreen::renderTopBar(SDL_Renderer* renderer, const Colonize::ColonyData& colony, float scaleX, float scaleY) {
    _topBarWidget.render(renderer, colony, scaleX, scaleY);
}

void ColonyScreen::renderSettlementLot(SDL_Renderer* renderer, const Colonize::ColonyData& colony, float scaleX, float scaleY) {
    _lotWidget.render(renderer, colony, scaleX, scaleY);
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

    // 1. Horizontal bar below top bar (y = 6)
    SDL_Rect topDiv{
        0,
        static_cast<int>(std::lround(6.0f * scaleY)),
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

    // 3. Horizontal bar separating upper sections and lower section (y = 127)
    SDL_Rect midDiv{
        0,
        static_cast<int>(std::lround(127.0f * scaleY)),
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
    static const char* kOccupations[] = {
        "Farming", "Sugar Planting", "Tobacco Planting", "Cotton Planting",
        "Fur Trapping", "Lumberjacking", "Ore Mining", "Silver Mining",
        "Fishing", "Preaching", "Statesman", "Carpentry",
        "Blacksmithing", "Gunsmithing", "Distilling", "Weaving",
        "Tobacconist", "Fur Trading", "Armory Work", "Teaching"
    };
    if (occupationId < sizeof(kOccupations) / sizeof(kOccupations[0])) {
        return kOccupations[occupationId];
    }
    return "Labor (" + std::to_string(occupationId) + ")";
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

} // namespace Viceroy
