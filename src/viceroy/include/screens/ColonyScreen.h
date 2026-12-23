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
#include <functional>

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
    SDL_Point slotCoords[15] = {};
    bool slotBuilt[15] = {};
    bool hasDynamicSlots = false;
};

struct IndoorWorkerSpot {
    int citizenIndex = -1;
    uint8_t occupation = 0;
    int x = 0;
    int y = 0;
    int w = 6;
    int h = 16;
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
    static constexpr float kChangeButtonFlashInterval = 1.0f / 3.0f;

    ColonyScreen(GameState* gameState, int colonyIndex, int initialViewMode = -1, std::function<void()> onClose = nullptr, int initialGateUnitGlobalIndex = -1);
    ~ColonyScreen() override = default;

    void onEnter() override;
    void onPopped() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    ScreenResult update(float deltaTime) override;
    void render(SDL_Renderer* renderer) override;
    bool supportsWindowedSubScreen() const override { return true; }
    bool wantsTextInput() const override { return _activeDialog && _activeDialog->hasFocusedTextInput(); }

    int getColonyIndex() const { return _colonyIndex; }
    void selectColony(int colonyIndex);
    void setSelectedGateUnitByGlobalIndex(int globalUnitIndex);
    void nextColony();
    void previousColony();

    // Colony cycling list access
    const std::vector<int>& getPlayerColonyIndices() const { return _playerColonyIndices; }

    bool isCoastalColony(const Colonize::ColonyData& colony) const;
    int getBuildingLayoutIndex(int colonyIdx, const Colonize::ColonyData& colony) const;
    void setLayoutOverride(int layout) { _layoutOverride = layout; }
    int getLayoutOverride() const { return _layoutOverride; }
    const BuildingLayout& getBuildingLayout(int layoutIdx) const;
    BuildingLayout getColonyBuildingLayout(int colonyIdx, const Colonize::ColonyData& colony) const;
    std::vector<IndoorWorkerSpot> getIndoorWorkerSpots(const Colonize::ColonyData& colony) const;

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
        MilitaryTabUnit,
        DockCarrier
    };

    ActiveUnitType getActiveUnitType() const { return _activeUnitType; }
    void setActiveUnitType(ActiveUnitType type) { _activeUnitType = type; }

    FocusTarget getFocusTarget() const { return _focusTarget; }
    void setFocusTarget(FocusTarget target) { _focusTarget = target; }

    int getSelectedMilitaryUnitIndex() const { return _selectedMilitaryUnitIndex; }
    void setSelectedMilitaryUnitIndex(int idx) { _selectedMilitaryUnitIndex = idx; }

    struct GateUnitInfo {
        enum class Kind { OutsideUnit, UnassignedCitizen };
        Kind kind;
        int index;           // index into militaryUnits (for OutsideUnit), or citizenIndex (for UnassignedCitizen)
        int globalUnitIndex; // for OutsideUnit: index in gameState->getUnits(); for Citizen: -1
        int spriteIndex;
    };

    static bool isBarrierSentryEligible(uint8_t unitType);
    static SDL_Point getGateUnitPosition(int unitIndex, int totalGateUnits, const BuildingLayout& layout);
    int getStationedUnitIndex(const Colonize::ColonyData& colony) const;
    std::vector<int> getColonyMilitaryUnitIndices(const Colonize::ColonyData& colony) const;
    std::vector<GateUnitInfo> getGateUnits(const Colonize::ColonyData& colony) const;
    std::vector<int> getColonyDockUnitIndices(const Colonize::ColonyData& colony) const;
    SDL_Rect getBuildingRectForOccupation(uint8_t occupation, const BuildingLayout& layout) const;
    SDL_Color getFlashColor() const;
    bool isChangeButtonFlashInverted() const;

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

    bool isAlwaysShowingNumbers() const {
        return _gameState ? _gameState->isColonyNumberModeEnabled() : _alwaysShowNumbers;
    }
    void setAlwaysShowNumbers(bool val) {
        _alwaysShowNumbers = val;
        if (_gameState) {
            _gameState->setColonyNumberModeEnabled(val);
        }
    }

    int getSelectedDockUnitIndex() const { return _selectedDockUnitIndex; }
    void setSelectedDockUnitIndex(int idx) { _selectedDockUnitIndex = idx; }

    int getSelectedCarrierSlot() const { return _selectedCarrierSlot; }
    void setSelectedCarrierSlot(int slot) { _selectedCarrierSlot = slot; }

    int getDraggedOutsideUnitIndex() const { return _draggedOutsideUnitIndex; }
    int getDraggedCitizenIndex() const { return _draggedCitizenIndex; }
    int getDraggedCargoBin() const { return _draggedCargoBin; }
    int getDraggedCarrierSlot() const { return _draggedCarrierSlot; }

    bool transferCargoToCarrier(Colonize::ColonyData& colony, int cargoBin, int carrierUnitIndex, int targetSlot = -1, int customAmount = -1);
    bool unloadCargoFromCarrier(Colonize::ColonyData& colony, int carrierUnitIndex, int slot, int customAmount = -1);
    bool tryUnloadCargoFromCarrier(Colonize::ColonyData& colony, int carrierUnitIndex, int slot, int customAmount = -1);
    void promptWarehouseFullDialog(Colonize::ColonyData& colony, int carrierUnitIndex, int slot, uint8_t item, uint8_t amt, int cap);
    void promptHowMuchLoadDialog(int cargoBin, int carrierUnitIndex);
    void promptHowMuchUnloadDialog(int carrierUnitIndex, int slot);
    void loadMostValuableCargo();
    void unloadAllFromSelectedCarrier();

    std::string getLabel(const std::string& section, size_t index, const std::string& fallback = "") const;

    void openSelectProfessionDialog(int citizenIndex, int page = 0);
    void openSelectProfessionDialogForOutsideUnit(int unitIndex, int page = 0);
    void openBarrierProfessionDialog(int citizenIndex);
    void openOutsideUnitProfessionDialog(int unitIndex);
    void handleMoveColonistToBarrier(int citizenIdx);
    void openConstructionDialog(int page = 0);
    void promptColonyUnitOrdersDialog(int unitIndex);
    void promptShipOrdersDialog(int carrierUnitIndex);
    void promptCustomHouseDialog();
    void promptRenameColonyDialog();
    void promptTooManyUnitsDialog();
    const std::shared_ptr<Dialog>& getActiveDialog() const { return _activeDialog; }
    bool hasActiveDialog() const { return _activeDialog != nullptr; }
    void closeActiveDialog();

    struct HoverHint {
        std::string text;
        SDL_Rect targetRect{0, 0, 0, 0};
        bool valid() const { return !text.empty() && targetRect.w > 0 && targetRect.h > 0; }
    };
    HoverHint getHoverHintAt(int vx, int vy, const Colonize::ColonyData& colony) const;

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
    void renderSettlementLot(SDL_Renderer* renderer, const Colonize::ColonyData& colony, const Colony& colonyModel, float scaleX, float scaleY);
    void renderSurroundingLandsMiniMap(SDL_Renderer* renderer, const Colonize::ColonyData& colony, const Colony& colonyModel, float scaleX, float scaleY);
    void renderMiddleSection(SDL_Renderer* renderer, const Colonize::ColonyData& colony, const Colony& colonyModel, float scaleX, float scaleY);
    void renderWarehouseBar(SDL_Renderer* renderer, const Colonize::ColonyData& colony, float scaleX, float scaleY);
    void renderDividers(SDL_Renderer* renderer, float scaleX, float scaleY);
    void renderHoverHint(SDL_Renderer* renderer, const Colonize::ColonyData& colony, float scaleX, float scaleY);

    std::string getBuildingName(uint8_t buildingId) const;
    std::string getProfessionName(uint8_t professionId) const;
    std::string getOccupationName(uint8_t occupationId) const;
    std::string getTerrainName(uint8_t terrainByte) const;
    int getCitizenSpriteIndex(uint8_t profession) const;
    int getUnitCargoCapacity(uint8_t unitType) const;
    std::string getShipOrWagonName(uint8_t unitType) const;
    bool isShipOrWagon(uint8_t unitType) const;
    void drawMiniBoat(SDL_Renderer* renderer, int vx, int vy, float scaleX, float scaleY);

    ScreenResult handleKeyDown(const SDL_KeyboardEvent& keyEvent);
    ScreenResult handleMouseDown(int vx, int vy, uint8_t button);
    ScreenResult handleMouseDrop(int vx, int vy, int draggedCitizen, int draggedOutsideUnit,
                                 int draggedCargo, int draggedCarrierSlot, int draggedCarrierUnit);
    ScreenResult handleCargoDrop(int vx, int vy, int draggedCargo, Colonize::ColonyData& col);
    ScreenResult handleCitizenDrop(int vx, int vy, int draggedCitizen, Colonize::ColonyData& col, const BuildingLayout& layout);
    ScreenResult handleOutsideUnitDrop(int vx, int vy, int draggedOutsideUnit, Colonize::ColonyData& col, const BuildingLayout& layout);
    ScreenResult handleClickWithoutDrag(int draggedCitizen, int draggedOutsideUnit,
                                        int draggedCargo, int draggedCarrierSlot, int draggedCarrierUnit);

    void promptClearSpecialtyDialog(int citizenIndex);
    void promptRushBuyDialog();
    bool isBarrierAt(int vx, int vy, const BuildingLayout& layout) const;
    void promptAbandonColonyDialog(int citizenIdx, int optionIndex = 1, int pioneerTools = 100);
    void promptKeepStockadeDialog();
    void openInColonyProfessionDialog(int citizenIndex, int outsideUnitIndex, int page);
    std::string getOutsideUnitRoleName(uint8_t unitType) const;
    void handleWarehouseBinCitizenInteraction(int bin, int citizenIdx);
    bool checkAndPromptIndianLandDialog(int offsetIdx, int draggedCitizen, int draggedOutsideUnit = -1);

    void onGlobalUnitRemoved(int removedIndex);
    void setActiveDialog(std::shared_ptr<Dialog> dlg);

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
    int _selectedCarrierSlot = 0;
    int _selectedMilitaryUnitIndex = 0;
    ActiveUnitType _activeUnitType = ActiveUnitType::Citizen;
    FocusTarget _focusTarget = FocusTarget::GrassCitizen;
    int _initialGateUnitGlobalIndex = -1;
    std::vector<int> _customMilitaryUnitOrder;
    std::vector<int> _customDockUnitOrder;
    int _activeViewMode = 0; // 0=Resource Output, 1=Units Present, 2=Building (Make)
    int _layoutOverride = -1;
    bool _alwaysShowNumbers = false; // Toggled by 'N' key in colony screen
    float _changeFlashElapsed = 0.0f;
    TerrainBlender _terrainBlender;
    std::shared_ptr<const CachedSpriteSheet> _iconsSheet;
    std::shared_ptr<Dialog> _activeDialog;
    uint64_t _activeDialogToken = 0;
    bool _ignoreDialogMouseUp = false;

    // Drag-and-drop state
    bool _isDragging = false;
    int _draggedCitizenIndex = -1;
    int _draggedOutsideUnitIndex = -1;
    int _draggedCargoBin = -1;
    int _draggedCarrierSlot = -1;
    int _draggedCarrierUnitIdx = -1;
    int _dragStartX = 0;
    int _dragStartY = 0;
    int _dragCurrentX = 0;
    int _dragCurrentY = 0;
    int _mouseX = -1;
    int _mouseY = -1;
    bool _pendingPopScreen = false;
    std::function<void()> _onClose;
};

} // namespace Viceroy

