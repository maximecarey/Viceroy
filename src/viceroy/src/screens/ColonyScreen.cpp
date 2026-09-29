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
constexpr int kCargoSlotStartX = 128;
constexpr int kCargoSlotY = 165;
constexpr int kCargoSlotSpacing = 12;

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
    : _gameState(gameState)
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

            // 7. Click on 3x3 mini-map worked tiles (vx in 224..295, vy in 33..104)
            if (vx >= 224 && vx < 296 && vy >= 33 && vy < 105) {
                int dx = (vx - 224) / 24 - 1;
                int dy = (vy - 33) / 24 - 1;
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

    renderTopBar(renderer, colony, scaleX, scaleY);
    renderSettlementLot(renderer, colony, scaleX, scaleY);
    renderSurroundingLandsMiniMap(renderer, colony, colonyModel, scaleX, scaleY);
    renderMiddleSection(renderer, colony, colonyModel, scaleX, scaleY);
    renderWarehouseBar(renderer, colony, scaleX, scaleY);
}

void ColonyScreen::renderTopBar(SDL_Renderer* renderer, const Colonize::ColonyData& colony, float scaleX, float scaleY) {
    // Top Bar (0, 0, 320, 7) on tiled WOODTILE.SS background
    fillTiledRect(SDL_Rect{0, 0, 320, 6}, "WOODTILE.SS", 0);

    const SDL_Color brownBorder = getColor(PaletteIndex::BrownBorder);
    const SDL_Color greenCol = getColor(PaletteIndex::TextGreen);

    // 1px dividing line at y = 6
    SDL_Rect divRect{
        0,
        static_cast<int>(std::lround(6.0f * scaleY)),
        static_cast<int>(std::lround(320.0f * scaleX)),
        static_cast<int>(std::max(1L, std::lround(1.0f * scaleY)))
    };
    SDL_SetRenderDrawColor(renderer, brownBorder.r, brownBorder.g, brownBorder.b, brownBorder.a);
    SDL_RenderFillRect(renderer, &divRect);

    // Season and Year from GameState
    std::string seasonStr = "Spring";
    int year = 1531;
    if (_gameState) {
        seasonStr = _gameState->isAutumn() ? "Autumn" : "Spring";
        year = _gameState->getYear();
    }

    int humanNation = _gameState ? _gameState->getHumanPlayerIndex() : colony.nation;
    if (humanNation < 0) humanNation = colony.nation;
    uint32_t gold = _gameState ? _gameState->getGold(static_cast<Colonize::Nation>(humanNation)) : 0;

    std::string title = std::string(colony.name) + ".  " + seasonStr + ", " + std::to_string(year) + ".  Gold: " + std::to_string(gold);
    int titleW = measureText(title, FontType::Tiny);
    int totalBlockW = titleW + 8; // 3px space + 5px coin
    int startX = 160 - totalBlockW / 2;
    int startY = 1; // Vertically centered in top bar (y=0 top padding, y=1..5 font, y=6 divider)

    // Green text centered across the entire screen horizontally and vertically in top bar
    drawTextVirtual(title, startX, startY, greenCol, FontType::Tiny, TextAlign::Left);

    // Draw gold coin icon immediately after gold text vertically centered at startY
    int coinX = startX + titleW + 3;
    int coinY = startY;
    // Outer border
    drawFilledRect(SDL_Rect{coinX, coinY, 5, 5}, getColor(PaletteIndex::BrownSelection));
    // Inner gold fill
    drawFilledRect(SDL_Rect{coinX + 1, coinY + 1, 3, 3}, getColor(PaletteIndex::CoinGold));
    // Highlight pixel
    drawFilledRect(SDL_Rect{coinX + 1, coinY + 1, 1, 1}, getColor(PaletteIndex::GoldHighlight));
    // Shadow pixel
    drawFilledRect(SDL_Rect{coinX + 3, coinY + 3, 1, 1}, getColor(PaletteIndex::CoinShadow));

    // Left and Right cycling arrows
    if (_playerColonyIndices.size() > 1) {
        drawTextVirtual("<", 6, startY, greenCol, FontType::Tiny, TextAlign::Left);
        drawTextVirtual(">", 312, startY, greenCol, FontType::Tiny, TextAlign::Right);
    }
}

void ColonyScreen::renderSettlementLot(SDL_Renderer* renderer, const Colonize::ColonyData& colony, float scaleX, float scaleY) {
    // 1. Tiled PARCH.SS background across (0, 7, 199, 121)
    fillTiledRect(SDL_Rect{0, 7, 199, 121}, "PARCH.SS", 0);

    const int layoutIdx = getBuildingLayoutIndex(_colonyIndex, colony);
    const auto& layout = getBuildingLayout(layoutIdx);

    // 2. Scenery elements: rolling hills and tree clusters
    if (layoutIdx == 0) {
        // Rolling hill with two trees (Sprite 43, 44x22)
        // 1. To the left of the tobacconist's house
        drawSprite(renderer, "BUILDING.SS", 43, 6, 14, scaleX, scaleY);

        // 2. Above the carpenter's shop
        drawSprite(renderer, "BUILDING.SS", 43, 10, 76, scaleX, scaleY);

        // 3. Between the fur trader's house and the river
        drawSprite(renderer, "BUILDING.SS", 43, 128, 53, scaleX, scaleY);

        // Tree clusters (Sprite 44, 23x27)
        drawSprite(renderer, "BUILDING.SS", 44, 8, 41, scaleX, scaleY);
        drawSprite(renderer, "BUILDING.SS", 44, 37, 45, scaleX, scaleY);

        // Dense tree cluster between carpenter's shop and fence/river (Sprite 42, 53x37)
        drawSprite(renderer, "BUILDING.SS", 42, 66, 87, scaleX, scaleY);
    } else {
        drawSprite(renderer, "BUILDING.SS", 43, 12, 17, scaleX, scaleY);
        drawSprite(renderer, "BUILDING.SS", 43, 140, 59, scaleX, scaleY);
        drawSprite(renderer, "BUILDING.SS", 44, 10, 43, scaleX, scaleY);
    }

    // 3. River and Docks in bottom right corner (x=123, y=56, 75x48)
    if (isCoastalColony(colony)) {
        drawSprite(renderer, "BUILDING.SS", 45, layout.docks.x, layout.docks.y, scaleX, scaleY);
        if (colony.buildings.docks > 0) {
            size_t dockSprite = 6 + std::min<size_t>(2, colony.buildings.docks - 1);
            drawSprite(renderer, "BUILDING.SS", dockSprite, layout.docks.x, layout.docks.y, scaleX, scaleY);
        }
    }

    // 4. Buildings from BUILDING.SS
    // Town Hall (Sprite 9, 53x37)
    if (colony.buildings.townHall > 0) {
        drawSprite(renderer, "BUILDING.SS", 9, layout.townHall.x, layout.townHall.y, scaleX, scaleY);
        // Belfry bell icon for passive Liberty Bell generation when no statesman is assigned
        bool hasStatesman = false;
        for (int i = 0; i < colony.population; ++i) {
            if (colony.occupation[i] == 17) {
                hasStatesman = true;
                break;
            }
        }
        if (!hasStatesman) {
            drawSprite(renderer, "ICONS.SS", 62, layout.townHall.x + 13, layout.townHall.y + 2, scaleX, scaleY);
        }
    }

    // Weaver's House / Shop / Mill (Sprite 21..23, 23x27)
    if (colony.buildings.weaversHouse > 0) {
        size_t sp = 21 + std::min<size_t>(2, colony.buildings.weaversHouse - 1);
        drawSprite(renderer, "BUILDING.SS", sp, layout.weaversHouse.x, layout.weaversHouse.y, scaleX, scaleY);
    }

    // Fur Trader's House / Post / Trapper (Sprite 32..34, 23x27)
    if (colony.buildings.furTradersHouse > 0) {
        size_t sp = 32 + std::min<size_t>(2, colony.buildings.furTradersHouse - 1);
        drawSprite(renderer, "BUILDING.SS", sp, layout.furTradersHouse.x, layout.furTradersHouse.y, scaleX, scaleY);
    }

    // Blacksmith's House / Shop / Iron Works (Sprite 39..41, 23x27)
    if (colony.buildings.blacksmithsHouse > 0) {
        size_t sp = 39 + std::min<size_t>(2, colony.buildings.blacksmithsHouse - 1);
        drawSprite(renderer, "BUILDING.SS", sp, layout.blacksmithsHouse.x, layout.blacksmithsHouse.y, scaleX, scaleY);
    }

    // Rum Distiller's House / Distillery / Factory (Sprite 27..29, 23x27)
    if (colony.buildings.rumDistillersHouse > 0) {
        size_t sp = 27 + std::min<size_t>(2, colony.buildings.rumDistillersHouse - 1);
        drawSprite(renderer, "BUILDING.SS", sp, layout.rumDistillersHouse.x, layout.rumDistillersHouse.y, scaleX, scaleY);
    }

    // Tobacconist's House / Shop / Factory (Sprite 24..26, 23x27)
    if (colony.buildings.tobacconistsHouse > 0) {
        size_t sp = 24 + std::min<size_t>(2, colony.buildings.tobacconistsHouse - 1);
        drawSprite(renderer, "BUILDING.SS", sp, layout.tobacconistsHouse.x, layout.tobacconistsHouse.y, scaleX, scaleY);
    }

    // Carpenter's Shop / Lumber Mill (Sprite 35..36, 44x22)
    if (colony.buildings.carpentersShop > 0) {
        size_t sp = 35 + std::min<size_t>(1, colony.buildings.carpentersShop - 1);
        drawSprite(renderer, "BUILDING.SS", sp, layout.carpentersShop.x, layout.carpentersShop.y, scaleX, scaleY);
    }

    // Church / Cathedral (Sprite 37..38, 53x37)
    if (colony.buildings.church > 0) {
        size_t sp = (colony.buildings.church == 1) ? 37 : 38;
        drawSprite(renderer, "BUILDING.SS", sp, layout.church.x, layout.church.y, scaleX, scaleY);
    }

    // Schoolhouse / College / University (Sprite 12..14, 44x22)
    if (colony.buildings.schoolhouse > 0) {
        size_t sp = 12 + std::min<size_t>(2, colony.buildings.schoolhouse - 1);
        drawSprite(renderer, "BUILDING.SS", sp, layout.schoolhouse.x, layout.schoolhouse.y, scaleX, scaleY);
    }

    // Armory / Magazine / Arsenal (Sprite 3..5, 44x22)
    if (colony.buildings.armory > 0) {
        size_t sp = 3 + std::min<size_t>(2, colony.buildings.armory - 1);
        drawSprite(renderer, "BUILDING.SS", sp, layout.armory.x, layout.armory.y, scaleX, scaleY);
    }

    // Warehouse / Expansion (Sprite 15, 47, 44x22)
    if (colony.buildings.warehouse > 0) {
        size_t sp = (colony.buildings.warehouse == 1) ? 15 : 47;
        drawSprite(renderer, "BUILDING.SS", sp, layout.warehouse.x, layout.warehouse.y, scaleX, scaleY);
    }

    // Stables (Sprite 46, 44x22)
    if (colony.buildings.stables > 0) {
        drawSprite(renderer, "BUILDING.SS", 46, layout.stables.x, layout.stables.y, scaleX, scaleY);
    }

    // Custom House (Sprite 18, 23x27)
    if (colony.buildings.customHouse > 0) {
        drawSprite(renderer, "BUILDING.SS", 18, layout.customHouse.x, layout.customHouse.y, scaleX, scaleY);
    }

    // Printing Press / Newspaper (Sprite 19..20, 23x27)
    if (colony.buildings.printingPress > 0) {
        size_t sp = (colony.buildings.printingPress == 1) ? 19 : 20;
        drawSprite(renderer, "BUILDING.SS", sp, layout.printingPress.x, layout.printingPress.y, scaleX, scaleY);
    }

    // 5. Fortification / Wooden Fence Gate (Sprite 16, 0, 1, 2, 73x18)
    size_t fortSprite = 16; // Wooden fence with gate opening
    if (colony.buildings.stockade == 1) fortSprite = 0;
    else if (colony.buildings.stockade == 2) fortSprite = 1;
    else if (colony.buildings.stockade >= 3) fortSprite = 2;
    drawSprite(renderer, "BUILDING.SS", fortSprite, layout.fortification.x, layout.fortification.y, scaleX, scaleY);

    // 6. Outside Stationed Garrison Unit (standing in gate opening)
    auto militaryUnits = getColonyMilitaryUnitIndices(colony);
    if (!militaryUnits.empty() && _gameState) {
        int displayUnitIdx = 0;
        if (_activeUnitType == ActiveUnitType::MilitaryUnit && _selectedMilitaryUnitIndex >= 0 && _selectedMilitaryUnitIndex < static_cast<int>(militaryUnits.size())) {
            displayUnitIdx = _selectedMilitaryUnitIndex;
        }
        const auto& unit = _gameState->getUnits()[militaryUnits[displayUnitIdx]];
        int unitSprite = EntityRenderer::getUnitSpriteIndex(unit);
        int sentryX = layout.fortification.x + 34;
        int sentryY = layout.fortification.y + 3;
        // Sentry unit drawn in front of fence with authentic 2px drop-shadow
        drawSpriteShadow(renderer, "ICONS.SS", unitSprite, sentryX, sentryY, 2, scaleX, scaleY);

        if (_activeUnitType == ActiveUnitType::MilitaryUnit) {
            auto iconsSS = _iconsSheet ? _iconsSheet : (_assetManager ? _assetManager->loadSpriteSheet("ICONS.SS") : nullptr);
            int sW = 8, sH = 16;
            if (iconsSS && iconsSS->data && unitSprite >= 0 && static_cast<size_t>(unitSprite) < iconsSS->data->getSpriteCount()) {
                sW = iconsSS->data->getSprite(static_cast<size_t>(unitSprite)).getWidth();
                sH = iconsSS->data->getSprite(static_cast<size_t>(unitSprite)).getHeight();
            }
            SDL_Color rectColor = (_focusTarget == FocusTarget::SettlementSentry) ? getFlashColor() : getColor(PaletteIndex::SelectionGreen);
            SDL_Rect sentryRect = calculateUnitBoundingBox(sentryX, sentryY, sW, sH, true, 2, nullptr);
            drawStrokedRect(sentryRect, rectColor, 1, true);
        }
    }

    // 7. Indoor workplace of selected colonist (if not working an outdoor tile)
    if (_activeUnitType == ActiveUnitType::Citizen &&
        _selectedCitizenIndex >= 0 &&
        _selectedCitizenIndex < static_cast<int>(colony.population)) {
        bool workingOutside = false;
        for (int t = 0; t < 8; ++t) {
            if (colony.tiles[t] == _selectedCitizenIndex) {
                workingOutside = true;
                break;
            }
        }
        if (!workingOutside) {
            SDL_Rect bRect = getBuildingRectForOccupation(colony.occupation[_selectedCitizenIndex], layout);
            if (bRect.w > 0 && bRect.h > 0) {
                SDL_Color rectColor = (_focusTarget == FocusTarget::SettlementBuilding) ? getFlashColor() : getColor(PaletteIndex::SelectionGreen);
                drawStrokedRect(bRect, rectColor, 1, true);
            }
        }
    }

    // 7. Divider lines
    const SDL_Color brownBorder = getColor(PaletteIndex::BrownBorder);
    SDL_Rect vDiv{
        static_cast<int>(std::lround(199.0f * scaleX)),
        static_cast<int>(std::lround(7.0f * scaleY)),
        static_cast<int>(std::max(1L, std::lround(1.0f * scaleX))),
        static_cast<int>(std::lround(121.0f * scaleY))
    };
    SDL_SetRenderDrawColor(renderer, brownBorder.r, brownBorder.g, brownBorder.b, brownBorder.a);
    SDL_RenderFillRect(renderer, &vDiv);

    SDL_Rect hDiv{
        0,
        static_cast<int>(std::lround(127.0f * scaleY)),
        static_cast<int>(std::lround(320.0f * scaleX)),
        static_cast<int>(std::max(1L, std::lround(1.0f * scaleY)))
    };
    SDL_RenderFillRect(renderer, &hDiv);
}

void ColonyScreen::renderSurroundingLandsMiniMap(SDL_Renderer* renderer, const Colonize::ColonyData& colony, const Colony& colonyModel, float scaleX, float scaleY) {
    // 1. WOODTILE.SS tiled background (199..319, 7..127)
    fillTiledRect(SDL_Rect{199, 7, 121, 121}, "WOODTILE.SS", 0);

    // 2. Centered 72x72 mini-map box (224..295, 32..103)
    const SDL_Color blackCol = getColor(PaletteIndex::Black);
    const SDL_Color greenBorder = getColor(PaletteIndex::SelectionGreen);

    // 1px black outline around mini-map
    SDL_Rect frameRect{
        static_cast<int>(std::lround(223.0f * scaleX)),
        static_cast<int>(std::lround(31.0f * scaleY)),
        static_cast<int>(std::lround(74.0f * scaleX)),
        static_cast<int>(std::lround(74.0f * scaleY))
    };
    SDL_SetRenderDrawColor(renderer, blackCol.r, blackCol.g, blackCol.b, blackCol.a);
    SDL_RenderDrawRect(renderer, &frameRect);

    // 3. Render 3x3 tiles (each 24x24)
    // Lambda to render a row of yields evenly spaced and top-aligned
    auto renderRowYields = [&](int yieldCount, size_t yieldSprite, int xStart, int targetRight, int yPos) {
        if (yieldCount <= 0) return;
        int spacing = (yieldCount > 1) ? std::max(1, (targetRight - xStart) / (yieldCount - 1)) : 0;
        for (int k = 0; k < yieldCount; ++k) {
            int x = (yieldCount == 1) ? xStart : (xStart + k * spacing);
            drawSprite(renderer, "ICONS.SS", yieldSprite, x, yPos, scaleX, scaleY);
        }
    };

    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            const int tx = colony.x + dx;
            const int ty = colony.y + dy;
            const int px = 224 + (dx + 1) * 24;
            const int py = 33 + (dy + 1) * 24;

            SDL_Rect tileDst{
                static_cast<int>(std::lround(px * scaleX)),
                static_cast<int>(std::lround(py * scaleY)),
                static_cast<int>(std::lround(24.0f * scaleX)),
                static_cast<int>(std::lround(24.0f * scaleY))
            };

            // Render map tile with full authentic rendering pipeline (base, blending, shorelines, features, improvements, prime resources, roads)
            if (_gameState && _assetManager && tx >= 0 && tx < Colonize::MAP_WIDTH && ty >= 0 && ty < Colonize::MAP_HEIGHT) {
                TileRenderer::renderTile(renderer, *_assetManager, *_gameState, _terrainBlender, tx, ty, tileDst);
            }

            // Indian land: Native Totem Pole icon on unworked Indian-claimed tiles without prime resources
            if (_gameState && (dx != 0 || dy != 0)) {
                int offsetIdx = getTileIndexFromOffset(dx, dy);
                if (offsetIdx < 0 || !colonyModel.isTileWorked(offsetIdx)) {
                    uint8_t l0Byte = _gameState->getTile(0, tx, ty).full;
                    bool isWater = (l0Byte & 0x10) != 0 && (l0Byte & 0x08) != 0;
                    if (!isWater) {
                        bool isIndianClaimed = false;
                        for (const auto& tribe : _gameState->getTribes()) {
                            if (tribe.population > 0 && std::abs(tribe.x - tx) <= 1 && std::abs(tribe.y - ty) <= 1) {
                                isIndianClaimed = true;
                                break;
                            }
                        }
                        if (isIndianClaimed) {
                            int primeRes = TileRenderer::getResourceSpriteIndex(*_gameState, tx, ty);
                            if (primeRes < 0) {
                                drawSprite(renderer, "ICONS.SS", 108, px + 8, py + 4, scaleX, scaleY);
                            }
                        }
                    }
                }
            }

            // Center Tile (Colony itself)
            if (dx == 0 && dy == 0) {
                auto centerYields = colonyModel.calculateCenterTileYield();
                for (size_t i = 0; i < centerYields.size(); ++i) {
                    int yieldCount = centerYields[i].count;
                    size_t yieldSprite = centerYields[i].spriteIndex;
                    if (yieldCount > 0) {
                        int yPos = (i == 0) ? (py + 2) : (py + 11);
                        int targetRight = (i == 0) ? (px + 17) : (px + 16);
                        renderRowYields(yieldCount, yieldSprite, px + 2, targetRight, yPos);
                    }
                }
            } else {
                // Surrounding worked tiles
                int offsetIdx = getTileIndexFromOffset(dx, dy);
                if (offsetIdx >= 0 && offsetIdx < 8 && colonyModel.isTileWorked(offsetIdx)) {
                    auto tileYield = colonyModel.calculateWorkedTileYield(offsetIdx);
                    int yieldCount = tileYield.count;
                    size_t yieldSprite = tileYield.spriteIndex;

                    // 1. Resource yields top-aligned at py + 1, spanning from px + 1 to px + 15 across the tile
                    if (yieldCount > 0) {
                        renderRowYields(yieldCount, yieldSprite, px + 1, px + 15, py + 1);
                    }

                    // 2. Colonist worker sprite drawn AFTER resources, aligned with bottom of tile (py + 9), with 2px drop shadow
                    int citizenIdx = colonyModel.getWorkerCitizenIndex(offsetIdx);
                    int workerSprite = 100;
                    if (citizenIdx >= 0 && citizenIdx < 32) {
                        workerSprite = getCitizenSpriteIndex(colony.profession[citizenIdx]);
                    }
                    drawSpriteShadow(renderer, "ICONS.SS", workerSprite, px + 14, py + 9, 2, scaleX, scaleY);

                    // 3. Bright green border around worked tile ONLY if the corresponding colonist is active and selected
                    if (_activeUnitType == ActiveUnitType::Citizen && citizenIdx >= 0 && citizenIdx == _selectedCitizenIndex) {
                        SDL_Color rectColor = (_focusTarget == FocusTarget::MiniMapTile) ? getFlashColor() : greenBorder;
                        drawStrokedRect(SDL_Rect{px, py, 24, 24}, rectColor, 1, true);
                    }
                }
            }
        }
    }
}

void ColonyScreen::renderMiddleSection(SDL_Renderer* renderer, const Colonize::ColonyData& colony, const Colony& colonyModel, float scaleX, float scaleY) {
    // Render COLONY.PIK scenic top slice (0, 0, 320, 58) to (0, 128, 320, 58)
    if (_assetManager) {
        auto pik = _assetManager->loadPicture("COLONY.PIK");
        if (pik && pik->texture) {
            SDL_Rect srcRect{0, 0, 320, 58};
            SDL_Rect dstRect{
                0,
                static_cast<int>(std::lround(128.0f * scaleY)),
                static_cast<int>(std::lround(320.0f * scaleX)),
                static_cast<int>(std::lround(58.0f * scaleY))
            };
            SDL_RenderCopy(renderer, pik->texture, &srcRect, &dstRect);
        }
    }

    const SDL_Color whiteCol = getColor(PaletteIndex::White);
    const SDL_Color lightBlueCol = getColor(PaletteIndex::LightBlue);
    const SDL_Color greenBorder = getColor(PaletteIndex::SelectionGreen);
    const SDL_Color inactiveBorder = getColor(PaletteIndex::InactiveBorder);

    // 1. Left Box (x = 0..119): Sentiment & Colonists
    // Rebel Sentiment (Betsy Ross Flag + 8% (0))
    uint32_t rebels = colony.rebelDividend;
    uint32_t divisor = colony.rebelDivisor;
    int solPct = (divisor > 0) ? static_cast<int>(rebels * 100 / divisor) : 0;
    solPct = std::clamp(solPct, 0, 100);
    int rebelColonists = (colony.population * solPct) / 100;

    drawSprite(renderer, "ICONS.SS", 123, 2, 132, scaleX, scaleY); // Rebel Flag at x=2
    std::string rebelStr = std::to_string(solPct) + "% (" + std::to_string(rebelColonists) + ")";
    drawTextVirtual(rebelStr, 19, 133, whiteCol, FontType::Tiny, TextAlign::Left);

    // Loyalist Sentiment (Crown + 92% (1))
    int loyalPct = 100 - solPct;
    int loyalCount = std::max(0, static_cast<int>(colony.population) - rebelColonists);
    std::string crownStr = std::to_string(loyalPct) + "% (" + std::to_string(loyalCount) + ")";
    drawTextVirtual(crownStr, 100, 133, whiteCol, FontType::Tiny, TextAlign::Right);
    drawSprite(renderer, "ICONS.SS", 124, 104, 132, scaleX, scaleY); // Crown at x=104

    // Working Colonists on grass
    int citizenSlot = 0;
    auto iconsSS = _iconsSheet ? _iconsSheet : (_assetManager ? _assetManager->loadSpriteSheet("ICONS.SS") : nullptr);
    for (int i = 0; i < static_cast<int>(colony.population); ++i) {
        int colonistX = 2 + citizenSlot * 12;
        int colonistY = 143;
        int colonistSprite = getCitizenSpriteIndex(colony.profession[i]);

        drawSprite(renderer, "ICONS.SS", colonistSprite, colonistX, colonistY, scaleX, scaleY);

        int sW = 6, sH = 16;
        if (iconsSS && iconsSS->data && colonistSprite >= 0 && static_cast<size_t>(colonistSprite) < iconsSS->data->getSpriteCount()) {
            sW = iconsSS->data->getSprite(static_cast<size_t>(colonistSprite)).getWidth();
            sH = iconsSS->data->getSprite(static_cast<size_t>(colonistSprite)).getHeight();
        }

        if (_activeUnitType == ActiveUnitType::Citizen && i == _selectedCitizenIndex) {
            SDL_Color rectColor = (_focusTarget == FocusTarget::GrassCitizen) ? getFlashColor() : greenBorder;
            drawStrokedRect(SDL_Rect{colonistX - 1, colonistY, sW + 2, sH}, rectColor, 1, true);
        }
        citizenSlot++;
    }

    // Stationed soldier(s) on grass (raised by 1px to y = 142)
    auto militaryUnits = getColonyMilitaryUnitIndices(colony);
    int milSlot = 0;
    for (size_t m = 0; m < militaryUnits.size(); ++m) {
        int soldierX = 2 + (citizenSlot + milSlot) * 12 + 3;
        if (soldierX + 12 > 120) break;
        int soldierY = 143;
        const auto& unit = _gameState->getUnits()[militaryUnits[m]];
        int unitSprite = EntityRenderer::getUnitSpriteIndex(unit);

        drawSprite(renderer, "ICONS.SS", unitSprite, soldierX, soldierY, scaleX, scaleY);

        int sW = 8, sH = 16;
        if (iconsSS && iconsSS->data && unitSprite >= 0 && static_cast<size_t>(unitSprite) < iconsSS->data->getSpriteCount()) {
            sW = iconsSS->data->getSprite(static_cast<size_t>(unitSprite)).getWidth();
            sH = iconsSS->data->getSprite(static_cast<size_t>(unitSprite)).getHeight();
        }

        if (_activeUnitType == ActiveUnitType::MilitaryUnit && static_cast<int>(m) == _selectedMilitaryUnitIndex) {
            SDL_Color rectColor = (_focusTarget == FocusTarget::GrassSoldier) ? getFlashColor() : greenBorder;
            drawStrokedRect(SDL_Rect{soldierX - 1, soldierY, sW + 2, sH}, rectColor, 1, true);
        }
        milSlot++;
    }

    // Per-turn colony production icons at y = 162
    int totalFood = colonyModel.calculateGrossFoodProduction();

    int nextProdX = 4;
    for (int k = 0; k < totalFood; ++k) {
        int foodX = 4 + (k / 2) * 19 + (k % 2) * 7;
        drawSprite(renderer, "ICONS.SS", 22, foodX, 162, scaleX, scaleY);
        nextProdX = std::max(nextProdX, foodX + 12);
    }
    if (totalFood > 0) {
        nextProdX = 4 + ((totalFood + 1) / 2) * 19;
    }

    // Crosses: calculated dynamically via colonyModel
    int crossCount = colonyModel.calculateCrossProduction();
    for (int c = 0; c < crossCount; ++c) {
        drawSprite(renderer, "ICONS.SS", 56, nextProdX, 162, scaleX, scaleY); // Cross
        nextProdX += 14;
    }

    // Liberty Bells: calculated dynamically via colonyModel
    int bellCount = colonyModel.calculateBellProduction();
    for (int b = 0; b < bellCount; ++b) {
        drawSprite(renderer, "ICONS.SS", 62, nextProdX, 162, scaleX, scaleY); // Liberty Bell
        nextProdX += 14;
    }

    // 2. Middle Box (x = 120..205): Harbor Pier, Dock Units & Cargo Holds
    auto dockUnits = getColonyDockUnitIndices(colony);
    if (dockUnits.empty()) {
        std::string noShipsText = getLabel("MISC", 11, "No Ships In Port");
        drawTextVirtual(noShipsText, 163, 132, lightBlueCol, FontType::Tiny, TextAlign::Center);
        // All 6 cargo bays on the pier are unavailable (wooden crates with diagonal X, Sprite 122)
        for (int s = 0; s < 6; ++s) {
            drawSprite(renderer, "ICONS.SS", 122, kCargoSlotStartX + s * kCargoSlotSpacing, kCargoSlotY, scaleX, scaleY);
        }
    } else {
        if (_selectedDockUnitIndex < 0 || _selectedDockUnitIndex >= static_cast<int>(dockUnits.size())) {
            _selectedDockUnitIndex = 0;
        }
        const auto& activeUnit = _gameState->getUnits()[dockUnits[_selectedDockUnitIndex]];
        std::string loadingPrefix = getLabel("MISC", 23, "Loading");
        std::string loadingText = loadingPrefix + ": " + getShipOrWagonName(activeUnit.type);
        drawTextVirtual(loadingText, 163, 132, lightBlueCol, FontType::Tiny, TextAlign::Center);

        // Flashing selection rectangle (White <-> SelectionGreen every second)
        uint32_t ticks = SDL_GetTicks();
        bool flashWhite = ((ticks / 500) % 2) == 0;
        SDL_Color flashColor = flashWhite ? whiteCol : greenBorder;

        // Render large dock icons (up to 4)
        int curShipX = kDockStartX;
        int maxDock = std::min<int>(kMaxDockShips, static_cast<int>(dockUnits.size()));
        auto iconsSS = _iconsSheet ? _iconsSheet : (_assetManager ? _assetManager->loadSpriteSheet("ICONS.SS") : nullptr);
        for (int i = 0; i < maxDock; ++i) {
            const auto& u = _gameState->getUnits()[dockUnits[i]];
            int spriteIdx = EntityRenderer::getUnitSpriteIndex(u);
            int spriteW = 14;
            int spriteH = 16;
            if (iconsSS && iconsSS->data && spriteIdx >= 0 && static_cast<size_t>(spriteIdx) < iconsSS->data->getSpriteCount()) {
                spriteW = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getWidth();
                spriteH = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getHeight();
            }

            // Draw unit sprite
            drawSprite(renderer, "ICONS.SS", spriteIdx, curShipX, kDockStartY, scaleX, scaleY);

            const Colonize::Palette* pal = _assetManager ? _assetManager->getDefaultPalette().get() : nullptr;
            SDL_Color nationColor = EntityRenderer::getUnitNationColor(u, pal, _gameData.get());
            SDL_Color blackCol = getColor(PaletteIndex::Black);
            int badgeX = curShipX + 5;
            int badgeY = 145;
            if (static_cast<Colonize::UnitType>(u.type) == Colonize::UnitType::WagonTrain) {
                badgeX = curShipX + 6;
                badgeY = 147;
            }
            drawFilledRect(SDL_Rect{badgeX, badgeY, 7, 4}, blackCol);
            drawFilledRect(SDL_Rect{badgeX + 1, badgeY + 1, 5, 2}, nationColor);

            // Flashing selection border if selected
            if (i == _selectedDockUnitIndex) {
                drawStrokedRect(SDL_Rect{curShipX - 1, kDockStartY - 1, spriteW + 2, spriteH + 2}, flashColor, 1, true);
            }

            curShipX += spriteW + 1;
        }

        // Render overflow units (index >= 4) as 3x4 mini boat icons
        if (dockUnits.size() > kMaxDockShips) {
            int boatX = kMiniBoatStartX;
            int boatY = kMiniBoatStartY;
            for (size_t i = kMaxDockShips; i < dockUnits.size(); ++i) {
                if (boatY > kMiniBoatStartY + 2 * kMiniBoatStepY) break;
                drawMiniBoat(renderer, boatX, boatY, scaleX, scaleY);
                if (static_cast<int>(i) == _selectedDockUnitIndex) {
                    drawStrokedRect(SDL_Rect{boatX - 1, boatY - 1, 5, 6}, flashColor, 1, true);
                }
                boatX += kMiniBoatStepX;
                if (boatX + 3 > kMiniBoatMaxX) {
                    boatX = kMiniBoatStartX;
                    boatY += kMiniBoatStepY;
                }
            }
        }

        // Render 6 cargo spots on pier (w = 10, h = 12)
        int capacity = getUnitCargoCapacity(activeUnit.type);
        for (int s = 0; s < 6; ++s) {
            int slotX = kCargoSlotStartX + s * kCargoSlotSpacing;
            int slotY = kCargoSlotY;
            if (s >= capacity) {
                // Unavailable cargo hold: Sprite 122 (wooden crate with diagonal X)
                drawSprite(renderer, "ICONS.SS", 122, slotX, slotY, scaleX, scaleY);
            } else {
                // Available cargo hold
                uint8_t qty = activeUnit.cargoHold[s];
                if (qty > 0) {
                    uint8_t cargoType = activeUnit.getCargoItem(s);
                    size_t resSprite = (qty >= 100) ? (22 + cargoType) : (38 + cargoType);
                    drawSprite(renderer, "ICONS.SS", resSprite, slotX + 1, slotY, scaleX, scaleY);
                }
            }
        }
    }

    // 3. Right Box (x = 206..303):
    if (_activeViewMode == 1) {
        // Second tab on the lower right section: Military units list
        std::string unitsPresentText = getLabel("CMISC", 1, "Units Present");
        drawTextVirtual(unitsPresentText, 255, 132, lightBlueCol, FontType::Tiny, TextAlign::Center);

        auto militaryUnits = getColonyMilitaryUnitIndices(colony);
        const Colonize::Palette* pal = _assetManager ? _assetManager->getDefaultPalette().get() : nullptr;
        const SDL_Color blackCol = getColor(PaletteIndex::Black);

        // First row of units bottom-aligned to y = 174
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

            // Draw unit order badge (black outer border + nation color background + order glyph)
            SDL_Color nationColor = EntityRenderer::getUnitNationColor(u, pal, _gameData.get());
            int badgeX = isWide ? (unitSpriteX + sW - 7) : (unitSpriteX + sW - 1);
            int badgeY = isWide ? 158 : 165;
            int badgeW = 7;
            int badgeH = 9;
            SDL_Rect badgeRect{badgeX, badgeY, badgeW, badgeH};

            int padX = isWide ? 0 : 1;
            SDL_Rect unitRect = calculateUnitBoundingBox(unitSpriteX, unitSpriteY, sW, sH, true, 2, &badgeRect, padX, 1);

            // Check if unit conflicts with mode switcher (at x >= 304)
            if (unitRect.x + unitRect.w > 304) {
                break;
            }

            // Draw unit sprite with authentic 2px drop-shadow
            drawSpriteShadow(renderer, "ICONS.SS", spriteIdx, unitSpriteX, unitSpriteY, 2, scaleX, scaleY);

            drawFilledRect(badgeRect, blackCol);
            drawFilledRect(SDL_Rect{badgeX + 1, badgeY + 1, badgeW - 2, badgeH - 2}, nationColor);

            char orderChar = EntityRenderer::getUnitOrderShortcut(u.order, _gameData.get());
            if (orderChar == '\0' || orderChar == ' ') orderChar = '-';
            drawTextVirtual(std::string(1, orderChar), badgeX + 4, badgeY + 2, blackCol, FontType::Tiny, TextAlign::Center);

            // Selection rectangle encompassing sprite, shadow, and order badge
            if (_activeUnitType == ActiveUnitType::MilitaryUnit && static_cast<int>(m) == _selectedMilitaryUnitIndex) {
                SDL_Color rectColor = (_focusTarget == FocusTarget::MilitaryTabUnit) ? getFlashColor() : greenBorder;
                drawStrokedRect(unitRect, rectColor, 1, true);
            }

            // Exactly 1px space between units
            curX = unitRect.x + unitRect.w + 1;
        }

        // Second row of overflow units scaled down 2.5x without orders, bottom-aligned to y = 156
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

            drawSpriteScaled(renderer, "ICONS.SS", spriteIdx, overflowX, miniY, miniW, miniH, scaleX, scaleY);

            if (_activeUnitType == ActiveUnitType::MilitaryUnit && static_cast<int>(m) == _selectedMilitaryUnitIndex) {
                SDL_Color rectColor = (_focusTarget == FocusTarget::MilitaryTabUnit) ? getFlashColor() : greenBorder;
                drawStrokedRect(SDL_Rect{overflowX - 1, miniY - 1, miniW + 2, miniH + 2}, rectColor, 1, true);
            }

            overflowX += miniW + 2;
        }
    } else {
        // Net Surplus Production Icons
        auto deltas = colonyModel.calculateTurnProduction();
        int curSurplusX = 212;
        for (int c = 1; c < 16; ++c) { // Exclude Food (c=0)
            int prod = deltas[c];
            if (prod > 0) {
                size_t spriteIdx = 22 + c;
                for (int k = 0; k < prod; ++k) {
                    drawSprite(renderer, "ICONS.SS", spriteIdx, curSurplusX, 136, scaleX, scaleY);
                    curSurplusX += 12;
                }
                curSurplusX += 2; // Extra gap between commodity types
            }
        }
    }

    // 4. Far-Right Buttons (x = 304..319)
    auto drawModeButton = [&](int btnY, size_t iconIdx, bool isActive) {
        SDL_Rect btnRect{
            static_cast<int>(std::lround(305.0f * scaleX)),
            static_cast<int>(std::lround(btnY * scaleY)),
            static_cast<int>(std::lround(14.0f * scaleX)),
            static_cast<int>(std::lround(14.0f * scaleY))
        };
        // 3D button border
        if (isActive) {
            SDL_SetRenderDrawColor(renderer, greenBorder.r, greenBorder.g, greenBorder.b, greenBorder.a);
        } else {
            SDL_SetRenderDrawColor(renderer, inactiveBorder.r, inactiveBorder.g, inactiveBorder.b, inactiveBorder.a);
        }
        SDL_RenderDrawRect(renderer, &btnRect);
        drawSprite(renderer, "ICONS.SS", iconIdx, 305, btnY, scaleX, scaleY);
    };

    drawModeButton(132, 67, _activeViewMode == 0); // Building
    drawModeButton(149, 68, _activeViewMode == 1); // Musket
    drawModeButton(166, 69, _activeViewMode == 2); // Tools/Hammer
}

void ColonyScreen::renderWarehouseBar(SDL_Renderer* renderer, const Colonize::ColonyData& colony, float scaleX, float scaleY) {
    // Render COLONY.PIK warehouse slice (0, 58, 320, 14) to (0, 186, 320, 14)
    if (_assetManager) {
        auto pik = _assetManager->loadPicture("COLONY.PIK");
        if (pik && pik->texture) {
            SDL_Rect srcRect{0, 58, 320, 14};
            SDL_Rect dstRect{
                0,
                static_cast<int>(std::lround(186.0f * scaleY)),
                static_cast<int>(std::lround(320.0f * scaleX)),
                static_cast<int>(std::lround(14.0f * scaleY))
            };
            SDL_RenderCopy(renderer, pik->texture, &srcRect, &dstRect);
        }
    }

    const SDL_Color whiteCol = getColor(PaletteIndex::White);
    const SDL_Color goldCol = getColor(PaletteIndex::StockYellow);
    const SDL_Color blueCol = getColor(PaletteIndex::StockBlue);
    const SDL_Color darkRedCol = getColor(PaletteIndex::DarkRed);
    const SDL_Color greenBorder = getColor(PaletteIndex::SelectionGreen);

    int capacity = Colony::getWarehouseCapacity(colony);
    auto iconsSS = _iconsSheet ? _iconsSheet : (_assetManager ? _assetManager->loadSpriteSheet("ICONS.SS") : nullptr);

    // 16 cargo bins at x = 0..303
    for (int i = 0; i < 16; ++i) {
        const int binX = i * 19;
        const int16_t stockQty = colony.stock[i];

        // Active bin green selection outline with scaled stroke framing the cell
        if (i == _selectedCargoBin) {
            drawStrokedRect(getStockBinRect(i), greenBorder, 1, true);
        }

        // Cargo commodity icon: always use colored version, even if stock == 0
        size_t spriteIdx = 22 + i;
        int iconW = 10;
        if (iconsSS && iconsSS->data && spriteIdx < iconsSS->data->getSpriteCount()) {
            iconW = iconsSS->data->getSprite(spriteIdx).getWidth();
        }
        int iconX = binX + (20 - iconW) / 2;
        drawSprite(renderer, "ICONS.SS", spriteIdx, iconX, 181, scaleX, scaleY);

        // Quantity text: centered in bottom middle of cell (y = 194)
        std::string s = std::to_string(stockQty);
        int textW = measureText(s, FontType::Tiny);
        int textX = binX + (20 - textW) / 2;
        const int textY = 194;

        if (stockQty > capacity) {
            // Above stocking capability: entire number is dark red
            drawTextVirtual(s, textX, textY, darkRedCol, FontType::Tiny, TextAlign::Left);
        } else if (stockQty >= 100) {
            // Multiple of 100: first digit is yellow, remainder is dark blue
            std::string firstDigit = s.substr(0, 1);
            std::string remainder = s.substr(1);
            drawTextVirtual(firstDigit, textX, textY, goldCol, FontType::Tiny, TextAlign::Left);
            int firstW = measureText(firstDigit, FontType::Tiny);
            drawTextVirtual(remainder, textX + firstW, textY, blueCol, FontType::Tiny, TextAlign::Left);
        } else {
            // Stock < 100 (including 0): dark blue
            drawTextVirtual(s, textX, textY, blueCol, FontType::Tiny, TextAlign::Left);
        }
    }

    // Slot 17 (Exit button at x = 304..319)
    drawTextVirtual("Exit", 312, 187, whiteCol, FontType::Tiny, TextAlign::Center);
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
