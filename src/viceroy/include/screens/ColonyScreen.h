#pragma once

#include "Screen.h"
#include "GameState.h"
#include "widgets/TerrainBlender.h"
#include "widgets/colony/ColonyTopBarWidget.h"
#include "widgets/colony/ColonyLotWidget.h"
#include "widgets/colony/ColonySurroundingsWidget.h"
#include "widgets/colony/ColonyMiddleSectionWidget.h"
#include "widgets/colony/ColonyWarehouseWidget.h"
#include "colonize/SaveGame.h"
#include <vector>
#include <string>

namespace Viceroy {

class Colony;
struct CachedSpriteSheet;

struct BuildingPos {
    int x = 0;
    int y = 0;
};

struct BuildingLayout {
    BuildingPos townHall;
    BuildingPos weaversHouse;
    BuildingPos tobacconistsHouse;
    BuildingPos rumDistillersHouse;
    BuildingPos furTradersHouse;
    BuildingPos carpentersShop;
    BuildingPos blacksmithsHouse;
    BuildingPos church;
    BuildingPos schoolhouse;
    BuildingPos armory;
    BuildingPos warehouse;
    BuildingPos stables;
    BuildingPos customHouse;
    BuildingPos printingPress;
    BuildingPos fortification;
    BuildingPos docks;
};

/**
 * ColonyScreen: authentic Sid Meier's Colonization colony view.
 * Matches the classic 320x200 DOS layout:
 * - Top Bar: Colony name, season, year, gold amount + gold coin icon
 * - Settlement Lot (left): Parchment ground (PARCH.SS), buildings (BUILDING.SS),
 *   river/shoreline (if coastal), trees/hills, bell atop Town Hall, gate fence & stationed unit
 * - Surrounding Lands (right): Centered 72x72 mini-map (WOODTILE.SS background),
 *   worked tiles with green borders & colonist miner, Indian totem pole on native land
 * - Middle Section: Scenic COLONY.PIK slice with rebel vs loyalist sentiments,
 *   working colonists on grass, harbor pier "No Ships In Port" with staging crates,
 *   net surplus production icons, and 3 view toggle buttons
 * - Warehouse Bar: 16 cargo bins with stock quantities & highlight, red 'E' Exit button
 */
class ColonyScreen : public Screen {
public:
    static constexpr int kCargoSlotStartX = 128;
    static constexpr int kCargoSlotY = 165;
    static constexpr int kCargoSlotSpacing = 12;

    ColonyScreen(GameState* gameState, int colonyIndex);
    ~ColonyScreen() override = default;

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;

    int getColonyIndex() const { return _colonyIndex; }
    void selectColony(int colonyIndex);
    void nextColony();
    void previousColony();

    // Colony cycling list access
    const std::vector<int>& getPlayerColonyIndices() const { return _playerColonyIndices; }

    bool isCoastalColony(const Colonize::ColonyData& colony) const;
    int getBuildingLayoutIndex(int colonyIdx, const Colonize::ColonyData& colony) const;
    const BuildingLayout& getBuildingLayout(int layoutIdx) const;

    enum class ActiveUnitType {
        Citizen,
        MilitaryUnit
    };

    enum class FocusTarget {
        None,
        GrassCitizen,
        MiniMapTile,
        SettlementBuilding,
        GrassSoldier,
        SettlementSentry,
        MilitaryTabUnit
    };

    ActiveUnitType getActiveUnitType() const { return _activeUnitType; }
    void setActiveUnitType(ActiveUnitType type) { _activeUnitType = type; }

    FocusTarget getFocusTarget() const { return _focusTarget; }
    void setFocusTarget(FocusTarget target) { _focusTarget = target; }

    int getSelectedMilitaryUnitIndex() const { return _selectedMilitaryUnitIndex; }
    void setSelectedMilitaryUnitIndex(int idx) { _selectedMilitaryUnitIndex = idx; }

    std::vector<int> getColonyMilitaryUnitIndices(const Colonize::ColonyData& colony) const;
    SDL_Rect getBuildingRectForOccupation(uint8_t occupation, const BuildingLayout& layout) const;
    SDL_Color getFlashColor() const;

    static SDL_Rect calculateUnitBoundingBox(int spriteX, int spriteY, int spriteW, int spriteH,
                                             bool hasShadow = true, int shadowOffset = 2,
                                             const SDL_Rect* orderBadgeRect = nullptr,
                                             int padX = 1, int padY = 1);

    int getSelectedCargoBin() const { return _selectedCargoBin; }
    void setSelectedCargoBin(int bin) { _selectedCargoBin = bin; }
    static SDL_Rect getStockBinRect(int binIndex) {
        return SDL_Rect{binIndex * 19, 179, 20, 21};
    }

    int getSelectedCitizenIndex() const { return _selectedCitizenIndex; }
    void setSelectedCitizenIndex(int index) { _selectedCitizenIndex = index; }

    int getActiveViewMode() const { return _activeViewMode; }
    void setActiveViewMode(int mode) { _activeViewMode = mode; }

    int getSelectedDockUnitIndex() const { return _selectedDockUnitIndex; }
    void setSelectedDockUnitIndex(int idx) { _selectedDockUnitIndex = idx; }

    std::string getLabel(const std::string& section, size_t index, const std::string& fallback = "") const;

    // Child widget accessors
    ColonyTopBarWidget& getTopBarWidget() { return _topBarWidget; }
    const ColonyTopBarWidget& getTopBarWidget() const { return _topBarWidget; }
    ColonyLotWidget& getLotWidget() { return _lotWidget; }
    const ColonyLotWidget& getLotWidget() const { return _lotWidget; }
    ColonySurroundingsWidget& getSurroundingsWidget() { return _surroundingsWidget; }
    const ColonySurroundingsWidget& getSurroundingsWidget() const { return _surroundingsWidget; }
    ColonyMiddleSectionWidget& getMiddleSectionWidget() { return _middleSectionWidget; }
    const ColonyMiddleSectionWidget& getMiddleSectionWidget() const { return _middleSectionWidget; }
    ColonyWarehouseWidget& getWarehouseWidget() { return _warehouseWidget; }
    const ColonyWarehouseWidget& getWarehouseWidget() const { return _warehouseWidget; }

    friend class ColonyTopBarWidget;
    friend class ColonyLotWidget;
    friend class ColonySurroundingsWidget;
    friend class ColonyMiddleSectionWidget;
    friend class ColonyWarehouseWidget;

private:
    void updatePlayerColonyList();
    void renderTopBar(SDL_Renderer* renderer, const Colonize::ColonyData& colony, float scaleX, float scaleY);
    void renderSettlementLot(SDL_Renderer* renderer, const Colonize::ColonyData& colony, float scaleX, float scaleY);
    void renderSurroundingLandsMiniMap(SDL_Renderer* renderer, const Colonize::ColonyData& colony, const Colony& colonyModel, float scaleX, float scaleY);
    void renderMiddleSection(SDL_Renderer* renderer, const Colonize::ColonyData& colony, const Colony& colonyModel, float scaleX, float scaleY);
    void renderWarehouseBar(SDL_Renderer* renderer, const Colonize::ColonyData& colony, float scaleX, float scaleY);
    void renderDividers(SDL_Renderer* renderer, float scaleX, float scaleY);

    std::string getBuildingName(uint8_t buildingId) const;
    std::string getProfessionName(uint8_t professionId) const;
    std::string getOccupationName(uint8_t occupationId) const;
    std::string getTerrainName(uint8_t terrainByte) const;
    std::vector<int> getColonyDockUnitIndices(const Colonize::ColonyData& colony) const;
    int getStationedUnitIndex(const Colonize::ColonyData& colony) const;
    int getCitizenSpriteIndex(uint8_t profession) const;
    int getUnitCargoCapacity(uint8_t unitType) const;
    std::string getShipOrWagonName(uint8_t unitType) const;
    bool isShipOrWagon(uint8_t unitType) const;
    void drawMiniBoat(SDL_Renderer* renderer, int vx, int vy, float scaleX, float scaleY);

    ColonyTopBarWidget _topBarWidget;
    ColonyLotWidget _lotWidget;
    ColonySurroundingsWidget _surroundingsWidget;
    ColonyMiddleSectionWidget _middleSectionWidget;
    ColonyWarehouseWidget _warehouseWidget;

    GameState* _gameState = nullptr;
    int _colonyIndex = -1;
    std::vector<int> _playerColonyIndices;
    int _selectedCargoBin = 0;
    int _selectedCitizenIndex = 0;
    int _selectedDockUnitIndex = 0;
    int _selectedMilitaryUnitIndex = 0;
    ActiveUnitType _activeUnitType = ActiveUnitType::Citizen;
    FocusTarget _focusTarget = FocusTarget::GrassCitizen;
    int _activeViewMode = 0; // 0=Building, 1=Musket, 2=Hammer
    TerrainBlender _terrainBlender;
    std::shared_ptr<const CachedSpriteSheet> _iconsSheet;
};

} // namespace Viceroy

