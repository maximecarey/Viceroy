#pragma once

#include "Screen.h"
#include "GameState.h"
#include "colonize/SaveGame.h"
#include "widgets/Dialog.h"
#include "rendering/UnitRenderer.h"
#include <vector>
#include <string>
#include <functional>
#include <memory>

namespace Viceroy {

/**
 * Drag and drop source in Europe Screen.
 */
enum class EuropeDragSource {
    None,
    DockColonist,
    ShipCargoHold,
    WarehouseBin,
    ExpectedSoonShip,
    BoundForAmericaShip,
    DockedShip
};

enum class EuropeFocusArea {
    Ship,
    DockColonist
};

enum class EuropeActionButton {
    None,
    Recruit,
    Purchase,
    Train
};

/**
 * Interactive European Port Screen (Epic 3).
 * Authentic MicroProse Colonization 320x200 layout:
 * - Top Bar: European port name, nation, treasury gold, tax rate, net trading gain
 * - Box 1: "Bound for America" (left) - ships sailing towards the New World
 * - Box 2: "Expected Soon" (center) - ships sailing towards Europe
 * - Box 3: Harbor Basin (center-right) - docked ships and 6 wooden cargo hold slots
 * - Docks / Pier: Immigrants waiting on the wharf (recruitment, arming, boarding)
 * - Warehouse Trading Depot: 16 commodity bins with dynamic bid/ask prices and boycott status
 * - Action hotkeys & buttons: Recruit (R), Purchase (P), Train (T), Exit (E/ESC)
 */
class EuropeScreen : public Screen {
public:
    static constexpr int kHoldStartX = 147;
    static constexpr int kHoldY = 165;
    static constexpr int kHoldW = 10;
    static constexpr int kHoldH = 12;
    static constexpr int kHoldSpacing = 12;

    static constexpr int kWarehouseY = 179;
    static constexpr int kBinWidth = 19;
    static constexpr int kExitButtonX = 304;

    explicit EuropeScreen(GameState* gameState = nullptr, std::function<void()> onClose = nullptr);
    ~EuropeScreen() override;

    void onEnter() override;
    void onPopped() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    ScreenResult update(float deltaTime) override;
    void render(SDL_Renderer* renderer) override;
    bool supportsWindowedSubScreen() const override { return true; }
    bool wantsTextInput() const override { return _activeDialog && _activeDialog->hasFocusedTextInput(); }

    GameState* getGameState() const { return _gameState; }
    void setGameState(GameState* state) { _gameState = state; }

    int getSelectedShipIndex() const { return _selectedShipIndex; }
    void selectShip(int unitIndex);

    int getSelectedCargoHold() const { return _selectedCargoHold; }
    void selectCargoHold(int holdSlot) { _selectedCargoHold = holdSlot; }

    int getSelectedCargoBin() const { return _selectedCargoBin; }
    void selectCargoBin(int binIndex) { _selectedCargoBin = binIndex; }

    // Dialog openers
    void openTooManyUnitsDialog();
    void openRecruitDialog();
    void openPurchaseDialog();
    void openTrainDialog();
    void openArmColonistDialog(int colonistUnitIndex);
    void openShipOptionsDialog(int shipUnitIndex);
    void openSailToAmericaDialog(int shipUnitIndex);
    std::vector<int> getPendingBoardingUnits(int shipUnitIndex) const;
    void boardSentryUnitsOntoDepartingShip(int shipUnitIndex);
    const Colonize::GameData& resolveGameData() const;
    void openBoycottBackTaxesDialog(Colonize::CargoType cargo);
    void openBuyPartialDialog(int cargoIndex);
    void openSellPartialDialog(int holdSlot);

    // Trading actions
    bool buyCommodity(int cargoIndex, int amount);
    bool sellCommodity(int holdSlot, int amount);
    void sellAllCargo();
    void loadFullCommodity(int cargoIndex);

    // Queries
    std::vector<int> getDockedShipIndices() const;
    std::vector<int> getExpectedSoonShipIndices() const;
    std::vector<int> getBoundForAmericaShipIndices() const;
    std::vector<int> getDockColonistIndices() const;

    int getBidPrice(Colonize::CargoType cargo) const;
    int getAskPrice(Colonize::CargoType cargo) const;
    bool isBoycotted(Colonize::CargoType cargo) const;

    const Dialog* getActiveDialog() const { return _activeDialog.get(); }
    Dialog* getActiveDialog() { return _activeDialog.get(); }
    EuropeActionButton getPressedActionButton() const {
        return _activeDialog ? _pressedActionButton : EuropeActionButton::None;
    }

    bool isDragging() const { return _isDragging; }
    EuropeDragSource getDragSource() const { return _dragSource; }
    int getDragSourceIndex() const { return _dragSourceIndex; }

    void setTopBarMessage(const std::string& msg, uint8_t paletteIdx, float duration = kTopBarMessageDuration);
    const std::string& getTopBarMessage() const { return _topBarMessage; }
    uint8_t getTopBarMessageColor() const { return _topBarMessageColor; }
    float getTopBarMessageTimer() const { return _topBarMessageTimer; }

    static SDL_Rect getHoldRect(int slot);
    static SDL_Rect getCommodityBinRect(int binIndex);
    static SDL_Rect getExitButtonRect();
    static SDL_Rect getRecruitButtonRect() { return SDL_Rect{281, 89, 37, 9}; }
    static SDL_Rect getPurchaseButtonRect() { return SDL_Rect{281, 100, 37, 9}; }
    static SDL_Rect getTrainButtonRect() { return SDL_Rect{281, 111, 37, 9}; }
    static SDL_Rect getBoundForAmericaBoxRect();
    static SDL_Rect getExpectedSoonBoxRect();
    static SDL_Rect getHarborBoxRect();
    static SDL_Rect getDocksRect();

private:
    GameState* _gameState = nullptr;
    std::function<void()> _onClose;

    EuropeFocusArea _focusArea = EuropeFocusArea::Ship;
    int _selectedShipIndex = -1;
    int _selectedCargoHold = 0;
    int _selectedCargoBin = 0;
    int _selectedDockColonist = -1;
    bool _selectedDockColonistWasActive = false;

    int _lastNetTransaction = 0;
    bool _pendingPopScreen = false;
    bool _ignoreDialogMouseUp = false;

    static constexpr float kTopBarMessageDuration = 3.5f;
    std::string _topBarMessage;
    uint8_t _topBarMessageColor = PaletteIndex::TopBarMessageGold;
    float _topBarMessageTimer = 0.0f;

    std::string getCMessageLabel(int index) const;

    // Drag and drop state
    bool _isDragging = false;
    EuropeDragSource _dragSource = EuropeDragSource::None;
    int _dragSourceIndex = -1;
    int _dragStartX = 0;
    int _dragStartY = 0;
    int _dragCurrentX = 0;
    int _dragCurrentY = 0;

    std::unique_ptr<Dialog> _activeDialog;
    uint64_t _activeDialogToken = 0;
    EuropeActionButton _pressedActionButton = EuropeActionButton::None;
    void setActiveDialog(std::unique_ptr<Dialog> dlg);
    void closeActiveDialog();

    ScreenResult handleKeyDown(const SDL_KeyboardEvent& key);
    ScreenResult handleMouseDown(int vx, int vy, uint8_t button);
    ScreenResult handleMouseUp(int vx, int vy, uint8_t button);

    void renderHeader(SDL_Renderer* renderer, float sx, float sy);
    void renderTransitBoxes(SDL_Renderer* renderer, float sx, float sy);
    void renderHarborBasin(SDL_Renderer* renderer, float sx, float sy);
    void renderDockColonists(SDL_Renderer* renderer, float sx, float sy);
    void renderActionButtons(SDL_Renderer* renderer, float sx, float sy);
    void renderWarehouseBins(SDL_Renderer* renderer, float sx, float sy);
    void renderDraggedItem(SDL_Renderer* renderer, float sx, float sy);

    void handleDrop(int vx, int vy);
    int findFirstEmptyHold(const Colonize::UnitData& ship) const;

    UnitRenderer _unitRenderer;
};

} // namespace Viceroy
