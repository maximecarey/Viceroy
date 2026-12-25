#include "screens/ColonyScreen.h"
#include "AssetManager.h"
#include "EntityRenderer.h"
#include "FontManager.h"
#include "LabelManager.h"
#include "PaletteConstants.h"
#include "colonize/GameData.h"
#include "colonize/PhysSprites.h"
#include "colonize/SpriteIndex.h"
#include "game/MovementSystem.h"
#include "game/NativeSystem.h"
#include "game/TradeRouteSystem.h"
#include "game/UnitActionSystem.h"
#include "models/Colony.h"
#include "rendering/TileRenderer.h"
#include "widgets/Dialog.h"
#include "widgets/SidePanelWidget.h"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <unordered_set>
#include <cstring>

namespace Viceroy {

namespace {

// Map (dx, dy) in -1..1 to 8-tile index, -1 if center (0, 0)
static int getTileIndexFromOffset(int dx, int dy) {
  return Colony::getTileIndexFromOffset(dx, dy);
}

// Layout constants for harbor dock units, overflow mini-boats, and cargo bay
// slots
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
    {/* townHall */ {87, 12},
     /* weaversHouse */ {67, 54},
     /* tobacconistsHouse*/ {56, 13},
     /* rumDistillers */ {145, 15},
     /* furTradersHouse */ {96, 53},
     /* carpentersShop */ {15, 102},
     /* blacksmithsHouse */ {173, 18},
     /* church */ {50, 15},
     /* schoolhouse */ {15, 55},
     /* armory */ {170, 56},
     /* warehouse */ {15, 17},
     /* stables */ {68, 97},
     /* customHouse */ {140, 17},
     /* printingPress */ {64, 25},
     /* fortification */ {123, 106},
     /* docks */ {123, 55}},
    // Layout 1: Recife layout (Town Hall bottom-left, Dense trees top-center)
    {/* townHall */ {66, 87},
     /* weaversHouse */ {37, 45},
     /* tobacconistsHouse*/ {173, 18},
     /* rumDistillers */ {67, 54},
     /* furTradersHouse */ {10, 41},
     /* carpentersShop */ {10, 76},
     /* blacksmithsHouse */ {96, 53},
     /* church */ {45, 15},
     /* schoolhouse */ {15, 55},
     /* armory */ {170, 55},
     /* warehouse */ {15, 17},
     /* stables */ {68, 97},
     /* customHouse */ {140, 17},
     /* printingPress */ {64, 25},
     /* fortification */ {123, 106},
     /* docks */ {123, 55}},
    // Layout 2: Trois-Rivières layout
    {/* townHall */ {66, 87},
     /* weaversHouse */ {37, 45},
     /* tobacconistsHouse*/ {173, 18},
     /* rumDistillers */ {145, 15},
     /* furTradersHouse */ {8, 41},
     /* carpentersShop */ {128, 53},
     /* blacksmithsHouse */ {56, 13},
     /* church */ {45, 15},
     /* schoolhouse */ {15, 55},
     /* armory */ {170, 55},
     /* warehouse */ {15, 17},
     /* stables */ {10, 76},
     /* customHouse */ {140, 17},
     /* printingPress */ {64, 25},
     /* fortification */ {123, 106},
     /* docks */ {123, 55}},
    // Layout 3: Vlissingen layout
    {/* townHall */ {66, 87},
     /* weaversHouse */ {173, 18},
     /* tobacconistsHouse*/ {96, 53},
     /* rumDistillers */ {56, 13},
     /* furTradersHouse */ {37, 45},
     /* carpentersShop */ {6, 14},
     /* blacksmithsHouse */ {8, 41},
     /* church */ {45, 15},
     /* schoolhouse */ {15, 55},
     /* armory */ {170, 55},
     /* warehouse */ {10, 76},
     /* stables */ {68, 97},
     /* customHouse */ {140, 17},
     /* printingPress */ {64, 25},
     /* fortification */ {123, 106},
     /* docks */ {123, 55}},
    // Layout 4: New Amsterdam layout
    {/* townHall */ {66, 87},
     /* weaversHouse */ {37, 45},
     /* tobacconistsHouse*/ {173, 18},
     /* rumDistillers */ {67, 54},
     /* furTradersHouse */ {8, 41},
     /* carpentersShop */ {128, 53},
     /* blacksmithsHouse */ {145, 15},
     /* church */ {87, 12},
     /* schoolhouse */ {15, 77},
     /* armory */ {6, 14},
     /* warehouse */ {15, 17},
     /* stables */ {10, 102},
     /* customHouse */ {140, 17},
     /* printingPress */ {64, 25},
     /* fortification */ {123, 106},
     /* docks */ {123, 55}},
    // Layout 5: Roanoke layout (Save 7)
    {/* townHall */ {66, 87},
     /* weaversHouse */ {37, 45},
     /* tobacconistsHouse*/ {145, 15},
     /* rumDistillers */ {56, 13},
     /* furTradersHouse */ {96, 53},
     /* carpentersShop */ {15, 102},
     /* blacksmithsHouse */ {173, 18},
     /* church */ {87, 12},
     /* schoolhouse */ {10, 76},
     /* armory */ {6, 14},
     /* warehouse */ {128, 53},
     /* stables */ {68, 97},
     /* customHouse */ {170, 55},
     /* printingPress */ {64, 25},
     /* fortification */ {123, 106},
     /* docks */ {123, 55}}};

} // namespace

ColonyScreen::ColonyScreen(GameState *gameState, int colonyIndex,
                           int initialViewMode, std::function<void()> onClose,
                           int initialGateUnitGlobalIndex)
    : _topBarWidget(*this), _lotWidget(*this), _surroundingsWidget(*this),
      _middleSectionWidget(*this), _warehouseWidget(*this),
      _gameState(gameState), _colonyIndex(colonyIndex),
      _initialGateUnitGlobalIndex(initialGateUnitGlobalIndex),
      _onClose(std::move(onClose)) {
  if (initialViewMode >= 0) {
    _activeViewMode = initialViewMode;
  }
  setBackgroundTiledSprite("WOODTILE.SS", 0);
  updatePlayerColonyList();
}

void ColonyScreen::updatePlayerColonyList() {
  _playerColonyIndices.clear();
  if (!_gameState)
    return;

  const int humanNation = _gameState->getHumanPlayerIndex();
  const auto &colonies = _gameState->getColonies();
  for (int i = 0; i < static_cast<int>(colonies.size()); ++i) {
    if (humanNation < 0 ||
        colonies[i].nation == static_cast<uint8_t>(humanNation)) {
      _playerColonyIndices.push_back(i);
    }
  }

  // Ensure valid colonyIndex
  if (std::find(_playerColonyIndices.begin(), _playerColonyIndices.end(),
                _colonyIndex) == _playerColonyIndices.end()) {
    if (!_playerColonyIndices.empty()) {
      _colonyIndex = _playerColonyIndices[0];
    }
  }
}

void ColonyScreen::onPopped() {
  _mouseX = -1;
  _mouseY = -1;
  if (_onClose) {
    auto cb = std::move(_onClose);
    _onClose = nullptr;
    cb();
  }
}

void ColonyScreen::setActiveDialog(std::shared_ptr<Dialog> dlg) {
  ++_activeDialogToken;
  _activeDialog = std::move(dlg);
}

void ColonyScreen::closeActiveDialog() {
  ++_activeDialogToken;
  _activeDialog.reset();
}

void ColonyScreen::onGlobalUnitRemoved(int removedIndex) {
  auto shiftVec = [removedIndex](std::vector<int> &vec) {
    for (auto it = vec.begin(); it != vec.end();) {
      if (*it == removedIndex) {
        it = vec.erase(it);
      } else {
        if (*it > removedIndex) {
          --(*it);
        }
        ++it;
      }
    }
  };
  shiftVec(_customMilitaryUnitOrder);
  shiftVec(_customDockUnitOrder);
  if (_initialGateUnitGlobalIndex == removedIndex) {
    _initialGateUnitGlobalIndex = -1;
  } else if (_initialGateUnitGlobalIndex > removedIndex) {
    --_initialGateUnitGlobalIndex;
  }
}

void ColonyScreen::selectColony(int colonyIndex) {
  if (!_gameState)
    return;
  if (colonyIndex >= 0 &&
      colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
    _colonyIndex = colonyIndex;
    _customMilitaryUnitOrder.clear();
    _customDockUnitOrder.clear();
    _selectedDockUnitIndex = 0;
    _selectedCitizenIndex = 0;
    _selectedMilitaryUnitIndex = 0;
    _activeUnitType = ActiveUnitType::Citizen;
    _focusTarget = FocusTarget::GrassCitizen;
    _changeFlashElapsed = 0.0f;
    _mouseX = -1;
    _mouseY = -1;
  }
}

void ColonyScreen::nextColony() {
  if (_playerColonyIndices.empty())
    return;
  auto it = std::find(_playerColonyIndices.begin(), _playerColonyIndices.end(),
                      _colonyIndex);
  if (it == _playerColonyIndices.end()) {
    _colonyIndex = _playerColonyIndices[0];
  } else {
    size_t nextIdx = (std::distance(_playerColonyIndices.begin(), it) + 1) %
                     _playerColonyIndices.size();
    _colonyIndex = _playerColonyIndices[nextIdx];
  }
  _selectedDockUnitIndex = 0;
  _selectedCitizenIndex = 0;
  _selectedMilitaryUnitIndex = 0;
  _activeUnitType = ActiveUnitType::Citizen;
  _focusTarget = FocusTarget::GrassCitizen;
  _changeFlashElapsed = 0.0f;
}

void ColonyScreen::previousColony() {
  if (_playerColonyIndices.empty())
    return;
  auto it = std::find(_playerColonyIndices.begin(), _playerColonyIndices.end(),
                      _colonyIndex);
  if (it == _playerColonyIndices.end()) {
    _colonyIndex = _playerColonyIndices.back();
  } else {
    size_t curIdx = std::distance(_playerColonyIndices.begin(), it);
    size_t prevIdx = (curIdx + _playerColonyIndices.size() - 1) %
                     _playerColonyIndices.size();
    _colonyIndex = _playerColonyIndices[prevIdx];
  }
  _selectedDockUnitIndex = 0;
  _selectedCitizenIndex = 0;
  _selectedMilitaryUnitIndex = 0;
  _activeUnitType = ActiveUnitType::Citizen;
  _focusTarget = FocusTarget::GrassCitizen;
  _changeFlashElapsed = 0.0f;
}

void ColonyScreen::onEnter() {
  Screen::onEnter();
  updatePlayerColonyList();
  _mouseX = -1;
  _mouseY = -1;
  _selectedDockUnitIndex = 0;
  _selectedCarrierSlot = 0;
  _selectedCitizenIndex = 0;
  _selectedMilitaryUnitIndex = 0;
  _activeUnitType = ActiveUnitType::Citizen;
  _focusTarget = FocusTarget::GrassCitizen;

  if (_initialGateUnitGlobalIndex >= 0 && _gameState && _colonyIndex >= 0 &&
      _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
    const auto &col = _gameState->getColonies()[_colonyIndex];
    auto gateUnits = getGateUnits(col);
    for (size_t i = 0; i < gateUnits.size(); ++i) {
      if (gateUnits[i].globalUnitIndex == _initialGateUnitGlobalIndex) {
        _activeUnitType = ActiveUnitType::MilitaryUnit;
        _selectedMilitaryUnitIndex = gateUnits[i].index;
        _focusTarget = FocusTarget::SettlementSentry;
        break;
      }
    }
    _initialGateUnitGlobalIndex = -1;
  }

  if (_assetManager) {
    _assetManager->loadPicture("COLONY.PIK");
    _assetManager->loadSpriteSheet("PARCH.SS");
    _assetManager->loadSpriteSheet("BUILDING.SS");
    _assetManager->loadSpriteSheet("BDARK.SS");
    _assetManager->loadSpriteSheet("WOODTILE.SS");
    _iconsSheet = _assetManager->loadSpriteSheet("ICONS.SS");
    _assetManager->loadSpriteSheet("TERRAIN.SS");
    _assetManager->loadSpriteSheet("PHYS0.SS");
    if (_gameState) {
      _assetManager->updateWaterColorCycle(
          0.0f, _gameState->isWaterColorCyclingEnabled());
    }
  }

  if (_gameState && !_activeDialog && _colonyIndex >= 0 &&
      _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
    const auto &col = _gameState->getColonies()[static_cast<size_t>(_colonyIndex)];
    const auto *gd = getGameData() ? getGameData().get() : _gameState->getGameData();
    auto tryTutorial =
        [&](int id, const std::unordered_map<std::string, std::string> &ph = {}) {
          auto dlg = createTutorialDialog(*_gameState, id, ph);
          if (!dlg) {
            return false;
          }
          dlg->setOptionActivatedCallback(
              [this](Dialog &, int) { closeActiveDialog(); });
          setActiveDialog(std::move(dlg));
          return true;
        };
    auto cargoName = [gd](int idx) -> std::string {
      return (gd && idx >= 0 && idx < static_cast<int>(gd->getCargos().size()))
                 ? gd->getCargos()[static_cast<size_t>(idx)].name
                 : "";
    };

    bool shown = false;
    if (col.population >= 1) {
      const int c0 = static_cast<int>(Colony::getCargoForJob(col.occupation[0]));
      const int c1 = (c0 == 5) ? 0 : 5;
      shown = tryTutorial(
          4, {{"%STRING0", cargoName(c0)}, {"%STRING1", cargoName(c1)}});
    }
    if (!shown && gd) {
      for (const auto &u : _gameState->getUnits()) {
        if (u.type != 0xFF && u.owner == col.nation &&
            !u.isInEuropeOrTransit() && u.x == col.x && u.y == col.y &&
            MovementSystem::isNavalUnit(*gd, u.type)) {
          shown = tryTutorial(12, {{"%STRING0", std::string(col.name)}});
          break;
        }
      }
    }
    if (!shown && gd) {
      const auto prod = Colony::calculateTurnProduction(col, *_gameState, gd);
      if (prod[0] < 0) {
        shown = tryTutorial(16);
      }
    }
    if (!shown && col.population >= 3 && col.buildings.stockade == 0) {
      shown = tryTutorial(7, {{"%STRING0", std::string(col.name)}});
    }
    if (!shown) {
      for (int i = 0; i < static_cast<int>(col.population) && i < 32; ++i) {
        if (col.profession[i] ==
            static_cast<uint8_t>(Colonize::Profession::IndianConvert)) {
          shown = tryTutorial(19);
          break;
        }
      }
    }
  }
}

ScreenResult ColonyScreen::update(float deltaTime) {
  if (_gameState && _assetManager) {
    _assetManager->updateWaterColorCycle(
        deltaTime, _gameState->isWaterColorCyclingEnabled());
  }
  _changeFlashElapsed += std::max(0.0f, deltaTime);
  while (_changeFlashElapsed >= 2.0f * kChangeButtonFlashInterval) {
    _changeFlashElapsed -= 2.0f * kChangeButtonFlashInterval;
  }
  return ScreenResult::Continue;
}

bool ColonyScreen::isCoastalColony(const Colonize::ColonyData &colony) const {
  if (!_gameState)
    return false;
  return Colony::isCoastal(colony, *_gameState);
}

bool ColonyScreen::isShipOrWagon(uint8_t unitType) const {
  const Colonize::GameData *gd =
      _gameData ? _gameData.get()
                : (_gameState ? _gameState->getGameData() : nullptr);
  return Colony::isCarrierUnit(unitType, gd);
}

int ColonyScreen::getUnitCargoCapacity(uint8_t unitType) const {
  const Colonize::GameData *gd =
      _gameData ? _gameData.get()
                : (_gameState ? _gameState->getGameData() : nullptr);
  return Colony::getCarrierCargoCapacity(unitType, gd);
}

bool ColonyScreen::transferCargoToCarrier(Colonize::ColonyData &colony,
                                          int cargoBin, int carrierUnitIndex,
                                          int targetSlot, int customAmount) {
  if (!_gameState)
    return false;
  const Colonize::GameData *gd =
      _gameData ? _gameData.get() : _gameState->getGameData();
  return Colony::transferCargoToCarrier(colony, *_gameState, cargoBin,
                                        carrierUnitIndex, targetSlot, gd,
                                        customAmount);
}

bool ColonyScreen::unloadCargoFromCarrier(Colonize::ColonyData &colony,
                                          int carrierUnitIndex, int slot,
                                          int customAmount) {
  if (!_gameState)
    return false;
  const Colonize::GameData *gd =
      _gameData ? _gameData.get() : _gameState->getGameData();
  return Colony::unloadCargoFromCarrier(colony, *_gameState, carrierUnitIndex,
                                        slot, gd, customAmount);
}

bool ColonyScreen::tryUnloadCargoFromCarrier(Colonize::ColonyData &colony,
                                             int carrierUnitIndex, int slot,
                                             int customAmount) {
  if (!_gameState)
    return false;
  if (carrierUnitIndex < 0 ||
      carrierUnitIndex >= static_cast<int>(_gameState->getUnits().size())) {
    return false;
  }
  const auto *carrier = _gameState->getUnit(carrierUnitIndex);
  if (!carrier || carrier->type == 0xFF || slot < 0 ||
      slot >= carrier->getActiveCommodityHoldCount()) {
    return false;
  }
  if (carrier->cargoHold[slot] == 0) {
    return false;
  }

  uint8_t item = carrier->getCargoItem(slot);
  uint8_t amt = (customAmount > 0)
                    ? static_cast<uint8_t>(
                          std::min<int>(carrier->cargoHold[slot], customAmount))
                    : carrier->cargoHold[slot];
  int cap = Colony::getWarehouseCapacity(colony);

  // Food (item == 0) is exempt from warehouse capacity limits per
  // FUN_2810_0000:0x2A6A8
  if (item != 0 && item < 16 && (colony.stock[item] + amt > cap)) {
    promptWarehouseFullDialog(colony, carrierUnitIndex, slot, item, amt, cap);
    return false;
  }

  return unloadCargoFromCarrier(colony, carrierUnitIndex, slot, customAmount);
}

void ColonyScreen::promptWarehouseFullDialog(Colonize::ColonyData &colony,
                                             int carrierUnitIndex, int slot,
                                             uint8_t item, uint8_t amt,
                                             int cap) {
  auto dlg = getDialogManager()
                 ? getDialogManager()->createDialog("WAREHOUSEFULL")
                 : nullptr;
  if (dlg) {
    const Colonize::GameData *gd =
        _gameData ? _gameData.get()
                  : (_gameState ? _gameState->getGameData() : nullptr);
    std::string cargoName = (gd && item < gd->getCargos().size())
                                ? gd->getCargos()[item].name
                                : "Goods";

        dlg->setPortraitAsset(getAdvisorAsset(AdvisorType::Colony));
        dlg->setPlaceholder("%STRING0", std::string(colony.name));
        dlg->setPlaceholder("%NUMBER0", std::to_string(colony.stock[item]));
        dlg->setPlaceholder("%STRING1", cargoName);
        dlg->setPlaceholder("%NUMBER1", std::to_string(cap));
        dlg->setPlaceholder("%NUMBER2", std::to_string(amt));

    dlg->setOptionActivatedCallback([this, carrierUnitIndex, slot, amt](
                                        Dialog & /*dialog*/, int optionIndex) {
      if (optionIndex == 1) { // Unload the %STRING1 anyway.
        if (_gameState && _colonyIndex >= 0 &&
            _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
          auto &col = _gameState->getColonies()[_colonyIndex];
          unloadCargoFromCarrier(col, carrierUnitIndex, slot, amt);
        }
      }
      closeActiveDialog();
    });
    _ignoreDialogMouseUp = true;
    setActiveDialog(std::move(dlg));
  }
}

void ColonyScreen::promptColonyUnitOrdersDialog(int unitIndex) {
  if (!_gameState || unitIndex < 0 ||
      unitIndex >= static_cast<int>(_gameState->getUnits().size()))
    return;
  auto &u = _gameState->getUnits()[unitIndex];
  if (u.type == 0xFF)
    return;

  std::string unitName = "Unit";
  const Colonize::GameData *gd =
      _gameData ? _gameData.get()
                : (_gameState ? _gameState->getGameData() : nullptr);
  if (gd && u.type < gd->getUnits().size()) {
    unitName = gd->getUnits()[u.type].name;
  }

  DialogSpec spec;
  spec.name = "COLONYUNIT";
  spec.width = 190;

  std::string titleTemplate = "Options for {%STRING0%STRING1}:";
  if (getDialogManager()) {
    if (const auto *entry = getDialogManager()->getEntry("COLONYUNIT")) {
      if (!entry->lines.empty()) {
        titleTemplate = entry->lines[0].getFormattedText();
      }
    }
  }
  std::string title = titleTemplate;
  size_t p0 = title.find("%STRING0");
  if (p0 != std::string::npos)
    title.replace(p0, 8, unitName);
  size_t p1 = title.find("%STRING1");
  if (p1 != std::string::npos)
    title.replace(p1, 8, "");
  spec.lines.push_back(title);

  std::vector<std::string> optLabels;
  if (getDialogManager()) {
    if (const auto *entry = getDialogManager()->getEntry("UNITOPTIONS")) {
      if (entry->lines.size() >= 5) {
        for (size_t i = 0; i < 5 && i < entry->lines.size(); ++i) {
          optLabels.push_back(entry->lines[i].getFormattedText());
        }
      }
    }
  }
  if (optLabels.empty()) {
    optLabels = {"Move to front.", "Clear orders.", "Sentry / Board ship.",
                 "Fortify.", "No changes."};
  }

  bool isFirst = false;
  if (_colonyIndex >= 0 &&
      _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
    auto mil =
        getColonyMilitaryUnitIndices(_gameState->getColonies()[_colonyIndex]);
    if (!mil.empty() && mil.front() == unitIndex) {
      isFirst = true;
    }
  }

  // Option 0: Move to front.
  DialogSpec::Option opt0;
  opt0.text = optLabels[0];
  opt0.enabled = !isFirst;
  spec.options.push_back(opt0);

  // Option 1: Clear orders.
  DialogSpec::Option opt1;
  opt1.text = optLabels[1];
  opt1.enabled = (u.order != 0);
  spec.options.push_back(opt1);

  // Option 2: Sentry / Board ship.
  DialogSpec::Option opt2;
  opt2.text = optLabels[2];
  opt2.enabled = (u.order != 1);
  spec.options.push_back(opt2);

  // Option 3: Fortify.
  DialogSpec::Option opt3;
  opt3.text = optLabels[3];
  opt3.enabled = (u.order != 5 && u.order != 6);
  spec.options.push_back(opt3);

  // Option 4: No changes.
  DialogSpec::Option opt4;
  opt4.text = optLabels[4];
  opt4.enabled = true;
  spec.options.push_back(opt4);

  auto dlg =
      getDialogManager() ? getDialogManager()->createDialog(spec) : nullptr;
  if (dlg) {
    dlg->setOptionActivatedCallback([this, unitIndex](Dialog & /*dialog*/,
                                                      int optionIndex) {
      if (!_gameState || unitIndex < 0 ||
          unitIndex >= static_cast<int>(_gameState->getUnits().size())) {
        closeActiveDialog();
        return;
      }
      auto &unit = _gameState->getUnits()[unitIndex];
      if (optionIndex == 0) { // Move to front
        if (_colonyIndex >= 0 &&
            _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
          auto mil = getColonyMilitaryUnitIndices(
              _gameState->getColonies()[_colonyIndex]);
          _customMilitaryUnitOrder.clear();
          _customMilitaryUnitOrder.push_back(unitIndex);
          for (int m : mil) {
            if (m != unitIndex)
              _customMilitaryUnitOrder.push_back(m);
          }
          _selectedMilitaryUnitIndex = 0;
          _gameState->setActiveUnitIndex(unitIndex);
        }
      } else if (optionIndex == 1) { // Clear orders
        unit.order = UnitActionSystem::kOrderNone;
        unit.setGotoTarget(0, 0);
        unit.setGoToEurope(false);
      } else if (optionIndex == 2) { // Sentry / Board ship
        unit.setGotoTarget(0, 0);
        unit.setGoToEurope(false);
        bool boarded = false;
        if (_gameData && _colonyIndex >= 0 &&
            _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
          auto dockUnits =
              getColonyDockUnitIndices(_gameState->getColonies()[_colonyIndex]);
          for (int shipIdx : dockUnits) {
            if (MovementSystem::boardUnitOntoShip(*_gameState, *_gameData,
                                                  unitIndex, shipIdx)) {
              boarded = true;
              break;
            }
          }
        }
        if (!boarded) {
          unit.order = UnitActionSystem::kOrderSentry; // Sentry
        }
      } else if (optionIndex == 3) { // Fortify
        unit.setGotoTarget(0, 0);
        unit.setGoToEurope(false);
        unit.order = UnitActionSystem::kOrderFortify; // Fortify
      }
      closeActiveDialog();
    });
    _ignoreDialogMouseUp = true;
    setActiveDialog(std::move(dlg));
  }
}

void ColonyScreen::promptShipOrdersDialog(int carrierUnitIndex) {
  if (!_gameState || carrierUnitIndex < 0 ||
      carrierUnitIndex >= static_cast<int>(_gameState->getUnits().size()))
    return;
  auto &u = _gameState->getUnits()[carrierUnitIndex];
  if (u.type == 0xFF)
    return;

  std::string shipName = getShipOrWagonName(u.type);

  DialogSpec spec;
  spec.name = "COLONYUNIT";
  spec.width = 190;

  std::string titleTemplate = "Options for {%STRING0%STRING1}:";
  if (getDialogManager()) {
    if (const auto *entry = getDialogManager()->getEntry("COLONYUNIT")) {
      if (!entry->lines.empty()) {
        titleTemplate = entry->lines[0].getFormattedText();
      }
    }
  }
  std::string title = titleTemplate;
  size_t p0 = title.find("%STRING0");
  if (p0 != std::string::npos)
    title.replace(p0, 8, shipName);
  size_t p1 = title.find("%STRING1");
  if (p1 != std::string::npos)
    title.replace(p1, 8, "");
  spec.lines.push_back(title);

  std::vector<std::string> optLabels = {
      "Move to front.",    "Clear orders.",
      "Sentry.",           "Anchor in harbor (\"Fortify\").",
      "Unload all cargo.", "No changes."};
  if (getDialogManager()) {
    if (const auto *entry = getDialogManager()->getEntry("SHIPOPTIONS")) {
      if (entry->lines.size() >= 6) {
        optLabels.clear();
        for (size_t i = 0; i < 6 && i < entry->lines.size(); ++i) {
          optLabels.push_back(entry->lines[i].getFormattedText());
        }
      }
    }
  }

  bool isFirst = false;
  if (_colonyIndex >= 0 &&
      _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
    auto dock =
        getColonyDockUnitIndices(_gameState->getColonies()[_colonyIndex]);
    if (!dock.empty() && dock.front() == carrierUnitIndex) {
      isFirst = true;
    }
  }

  bool hasCargo = (u.getActiveCommodityHoldCount() > 0);

  // Option 0: Move to front.
  DialogSpec::Option opt0;
  opt0.text = optLabels[0];
  opt0.enabled = !isFirst;
  spec.options.push_back(opt0);

  // Option 1: Clear orders.
  DialogSpec::Option opt1;
  opt1.text = optLabels[1];
  opt1.enabled = (u.order != 0);
  spec.options.push_back(opt1);

  // Option 2: Sentry.
  DialogSpec::Option opt2;
  opt2.text = optLabels[2];
  opt2.enabled = (u.order != 1);
  spec.options.push_back(opt2);

  // Option 3: Anchor in harbor ("Fortify").
  DialogSpec::Option opt3;
  opt3.text = optLabels[3];
  opt3.enabled = (u.order != UnitActionSystem::kOrderFortify &&
                  u.order != UnitActionSystem::kOrderFortified);
  spec.options.push_back(opt3);

  // Option 4: Unload all cargo.
  DialogSpec::Option opt4;
  opt4.text = optLabels[4];
  opt4.enabled = hasCargo;
  spec.options.push_back(opt4);

  // Option 5: No changes.
  DialogSpec::Option opt5;
  opt5.text = optLabels[5];
  opt5.enabled = true;
  spec.options.push_back(opt5);

  auto dlg =
      getDialogManager() ? getDialogManager()->createDialog(spec) : nullptr;
  if (dlg) {
    dlg->setOptionActivatedCallback([this, carrierUnitIndex](
                                        Dialog & /*dialog*/, int optionIndex) {
      if (!_gameState || carrierUnitIndex < 0 ||
          carrierUnitIndex >= static_cast<int>(_gameState->getUnits().size())) {
        closeActiveDialog();
        return;
      }
      auto &ship = _gameState->getUnits()[carrierUnitIndex];
      if (optionIndex == 0) { // Move to front
        if (_colonyIndex >= 0 &&
            _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
          auto dock =
              getColonyDockUnitIndices(_gameState->getColonies()[_colonyIndex]);
          _customDockUnitOrder.clear();
          _customDockUnitOrder.push_back(carrierUnitIndex);
          for (int d : dock) {
            if (d != carrierUnitIndex)
              _customDockUnitOrder.push_back(d);
          }
          _selectedDockUnitIndex = 0;
        }
      } else if (optionIndex == 1) { // Clear orders
        ship.order = UnitActionSystem::kOrderNone;
        ship.setGotoTarget(0, 0);
        ship.setGoToEurope(false);
      } else if (optionIndex == 2) { // Sentry
        ship.order = UnitActionSystem::kOrderSentry;
        ship.setGotoTarget(0, 0);
        ship.setGoToEurope(false);
      } else if (optionIndex == 3) { // Anchor in harbor ("Fortify")
        ship.order = UnitActionSystem::kOrderFortify;
        ship.setGotoTarget(0, 0);
        ship.setGoToEurope(false);
      } else if (optionIndex == 4) { // Unload all cargo
        closeActiveDialog();
        if (_gameState && _colonyIndex >= 0 &&
            _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
          auto &col = _gameState->getColonies()[_colonyIndex];
          for (int s = ship.getActiveCommodityHoldCount() - 1; s >= 0; --s) {
            if (ship.cargoHold[s] > 0) {
              tryUnloadCargoFromCarrier(col, carrierUnitIndex, s);
              if (_activeDialog) {
                break;
              }
            }
          }
        }
        return;
      }
      closeActiveDialog();
    });
    _ignoreDialogMouseUp = true;
    setActiveDialog(std::move(dlg));
  }
}

void ColonyScreen::promptCustomHouseDialog() {
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size()))
    return;
  auto &col = _gameState->getColonies()[_colonyIndex];

  DialogSpec spec;
  spec.name = "CUSTOM";
  spec.width = 190;
  spec.checkbox = true;
  spec.smallFont = true;
  spec.compactOptionSpacing = true;

  const Colonize::GameData *gd =
      _gameData ? _gameData.get()
                : (_gameState ? _gameState->getGameData() : nullptr);
  std::string promptText;
  if (getDialogManager()) {
    if (const auto *entry = getDialogManager()->getEntry("CUSTOM")) {
      if (!entry->lines.empty()) {
        promptText = entry->lines[0].getFormattedText();
      }
    }
  }
  if (promptText.empty() && gd) {
    if (const auto *entry = gd->getGameEntry("CUSTOM")) {
      if (!entry->lines.empty()) {
        promptText = entry->lines[0].getFormattedText();
      }
    }
  }
  spec.lines.push_back(promptText);
  uint16_t customHouseBits = 0;
  std::memcpy(&customHouseBits, &col.customHouse, sizeof(uint16_t));

  for (int i = 0; i < 16; ++i) {
    DialogSpec::Option opt;
    std::string cargoName;
    if (gd && i < static_cast<int>(gd->getCargos().size())) {
      cargoName = gd->getCargos()[i].name;
    }
    opt.text = cargoName;
    opt.checked = ((customHouseBits >> i) & 1) != 0;
    opt.enabled = true;
    spec.options.push_back(opt);
  }

  auto dlg =
      getDialogManager() ? getDialogManager()->createDialog(spec) : nullptr;
  if (dlg) {
    dlg->keepOpen(true);
    dlg->setOptionActivatedCallback([this](Dialog &dialog,
                                           int /*optionIndex*/) {
      if (!_gameState || _colonyIndex < 0 ||
          _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
        return;
      }
      auto &colony = _gameState->getColonies()[_colonyIndex];
      uint16_t newBits = 0;
      const auto &opts = dialog.getOptions();
      for (size_t i = 0; i < opts.size() && i < 16; ++i) {
        if (opts[i].checked) {
          newBits |= (1 << i);
        }
      }
      std::memcpy(&colony.customHouse, &newBits, sizeof(uint16_t));
    });
    _ignoreDialogMouseUp = true;
    setActiveDialog(std::move(dlg));
  }
}

void ColonyScreen::promptRenameColonyDialog() {
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size()))
    return;
  const auto &col = _gameState->getColonies()[_colonyIndex];

  auto dlg = getDialogManager()
                 ? getDialogManager()->createDialog("RENAMECOLONY")
                 : nullptr;
  if (dlg) {
    dlg->setInputText(col.name);
    dlg->setOptionActivatedCallback([this](Dialog &dialog,
                                           int /*optionIndex*/) {
      if (!_gameState || _colonyIndex < 0 ||
          _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
        closeActiveDialog();
        return;
      }
      std::string newName = dialog.getInputText();
      while (!newName.empty() &&
             std::isspace(static_cast<unsigned char>(newName.front()))) {
        newName.erase(newName.begin());
      }
      while (!newName.empty() &&
             std::isspace(static_cast<unsigned char>(newName.back()))) {
        newName.pop_back();
      }
      if (!newName.empty()) {
        auto &colony = _gameState->getColonies()[_colonyIndex];
        std::strncpy(colony.name, newName.c_str(), sizeof(colony.name) - 1);
        colony.name[sizeof(colony.name) - 1] = '\0';
      }
      closeActiveDialog();
    });
    _ignoreDialogMouseUp = true;
    setActiveDialog(std::move(dlg));
  }
}

void ColonyScreen::loadMostValuableCargo() {
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size()))
    return;
  auto &col = _gameState->getColonies()[_colonyIndex];
  auto dockUnits = getColonyDockUnitIndices(col);
  if (dockUnits.empty())
    return;
  int carrierIdx =
      dockUnits[_selectedDockUnitIndex < static_cast<int>(dockUnits.size())
                    ? _selectedDockUnitIndex
                    : 0];

  // Priority based on European selling price, excluding defense cargo
  // (Horses=8, Tools=14, Muskets=15)
  int bestCargo = -1;
  int bestPrice = -1;

  for (int c = 0; c < 16; ++c) {
    if (c == static_cast<int>(Colonize::CargoType::Horses) ||
        c == static_cast<int>(Colonize::CargoType::Tools) ||
        c == static_cast<int>(Colonize::CargoType::Muskets)) {
      continue;
    }
    if (col.stock[c] > 0) {
      int price =
          _gameState->getEuroPrice(static_cast<Colonize::Nation>(col.nation),
                                   static_cast<Colonize::CargoType>(c));
      if (price > bestPrice) {
        bestPrice = price;
        bestCargo = c;
      }
    }
  }

  if (bestCargo >= 0) {
    transferCargoToCarrier(col, bestCargo, carrierIdx);
  }
}

void ColonyScreen::unloadAllFromSelectedCarrier() {
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size()))
    return;
  auto &col = _gameState->getColonies()[_colonyIndex];
  auto dockUnits = getColonyDockUnitIndices(col);
  if (dockUnits.empty())
    return;
  int carrierIdx =
      dockUnits[_selectedDockUnitIndex < static_cast<int>(dockUnits.size())
                    ? _selectedDockUnitIndex
                    : 0];
  auto *s = _gameState->getUnit(carrierIdx);
  if (!s)
    return;
  for (int slot = s->getActiveCommodityHoldCount() - 1; slot >= 0; --slot) {
    if (s->cargoHold[slot] > 0) {
      tryUnloadCargoFromCarrier(col, carrierIdx, slot);
    }
  }
}

void ColonyScreen::promptHowMuchLoadDialog(int cargoBin, int carrierUnitIndex) {
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size()))
    return;
  auto &col = _gameState->getColonies()[_colonyIndex];
  if (cargoBin < 0 || cargoBin >= 16 || col.stock[cargoBin] <= 0)
    return;
  if (carrierUnitIndex < 0 ||
      carrierUnitIndex >= static_cast<int>(_gameState->getUnits().size()))
    return;
  auto *carrier = _gameState->getUnit(carrierUnitIndex);
  if (!carrier || carrier->type == 0xFF)
    return;

  const Colonize::GameData *gd =
      _gameData ? _gameData.get() : _gameState->getGameData();
  int cap = Colony::getCarrierCargoCapacity(*carrier, gd);
  if (cap <= 0)
    return;

  const int activeHolds = carrier->getActiveCommodityHoldCount();
  int space = 0;
  for (int s = 0; s < activeHolds; ++s) {
    if (carrier->cargoHold[s] > 0 && carrier->getCargoItem(s) == cargoBin &&
        carrier->cargoHold[s] < 100) {
      space = 100 - carrier->cargoHold[s];
      break;
    }
  }
  if (space == 0) {
    auto contained =
        gd ? MovementSystem::getContainedUnits(*_gameState, *gd,
                                               carrierUnitIndex)
           : MovementSystem::getContainedUnits(*_gameState, carrierUnitIndex);
    int passengerHolds = 0;
    for (int pIdx : contained) {
      const auto *u = _gameState->getUnit(pIdx);
      if (u && u->type != 0xFF) {
        passengerHolds +=
            (u->type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) ? 6
                                                                            : 1;
      }
    }
    if (passengerHolds + activeHolds < cap) {
      space = 100;
    }
  }

  if (space <= 0)
    return;

  int maxLoadable = std::min<int>(col.stock[cargoBin], space);
  if (maxLoadable <= 0)
    return;

  auto dlg = getDialogManager() ? getDialogManager()->createDialog("HOWMUCH1")
                                : nullptr;
  if (dlg) {
    std::string cargoName =
        (gd && cargoBin < static_cast<int>(gd->getCargos().size()))
            ? gd->getCargos()[cargoBin].name
            : "Goods";
    std::string carrierName = (gd && carrier->type < gd->getUnits().size())
                                  ? gd->getUnits()[carrier->type].name
                                  : "Ship";

    dlg->setPlaceholder("%STRING0", cargoName);
    dlg->setPlaceholder("%STRING1", carrierName);
    dlg->setPlaceholder("%NUMBER0", std::to_string(maxLoadable));
    dlg->setInputText(std::to_string(maxLoadable));

    dlg->setOptionActivatedCallback([this, cargoBin, carrierUnitIndex,
                                     maxLoadable](Dialog &dialog,
                                                  int /*optionIndex*/) {
      if (!_gameState || _colonyIndex < 0 ||
          _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
        closeActiveDialog();
        return;
      }
      std::string text = dialog.getInputText();
      int amt = 0;
      try {
        amt = std::stoi(text);
      } catch (...) {
        amt = 0;
      }
      if (amt > 0) {
        amt = std::min(amt, maxLoadable);
        auto &colony = _gameState->getColonies()[_colonyIndex];
        transferCargoToCarrier(colony, cargoBin, carrierUnitIndex, -1, amt);
      }
      closeActiveDialog();
    });
    _ignoreDialogMouseUp = true;
    setActiveDialog(std::move(dlg));
  }
}

void ColonyScreen::promptHowMuchUnloadDialog(int carrierUnitIndex, int slot) {
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size()))
    return;
  auto &col = _gameState->getColonies()[_colonyIndex];
  if (carrierUnitIndex < 0 ||
      carrierUnitIndex >= static_cast<int>(_gameState->getUnits().size()))
    return;
  auto *carrier = _gameState->getUnit(carrierUnitIndex);
  if (!carrier || carrier->type == 0xFF || slot < 0 ||
      slot >= carrier->getActiveCommodityHoldCount())
    return;
  if (carrier->cargoHold[slot] == 0)
    return;

  int maxUnloadable = carrier->cargoHold[slot];
  uint8_t item = carrier->getCargoItem(slot);

  const Colonize::GameData *gd =
      _gameData ? _gameData.get() : _gameState->getGameData();
  auto dlg = getDialogManager() ? getDialogManager()->createDialog("HOWMUCH2")
                                : nullptr;
  if (dlg) {
    std::string cargoName = (gd && item < gd->getCargos().size())
                                ? gd->getCargos()[item].name
                                : "Goods";
    std::string carrierName = (gd && carrier->type < gd->getUnits().size())
                                  ? gd->getUnits()[carrier->type].name
                                  : "Ship";

    dlg->setPlaceholder("%STRING0", cargoName);
    dlg->setPlaceholder("%STRING1", carrierName);
    dlg->setPlaceholder("%STRING2", std::string(col.name));
    dlg->setPlaceholder("%NUMBER0", std::to_string(maxUnloadable));
    dlg->setInputText(std::to_string(maxUnloadable));

    dlg->setOptionActivatedCallback([this, carrierUnitIndex, slot,
                                     maxUnloadable](Dialog &dialog,
                                                    int /*optionIndex*/) {
      if (!_gameState || _colonyIndex < 0 ||
          _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
        closeActiveDialog();
        return;
      }
      std::string text = dialog.getInputText();
      int amt = 0;
      try {
        amt = std::stoi(text);
      } catch (...) {
        amt = 0;
      }
      if (amt > 0) {
        amt = std::min(amt, maxUnloadable);
        auto &colony = _gameState->getColonies()[_colonyIndex];
        tryUnloadCargoFromCarrier(colony, carrierUnitIndex, slot, amt);
      }
      closeActiveDialog();
    });
    _ignoreDialogMouseUp = true;
    setActiveDialog(std::move(dlg));
  }
}

std::string ColonyScreen::getShipOrWagonName(uint8_t unitType) const {
  const Colonize::GameData *gd =
      _gameData ? _gameData.get()
                : (_gameState ? _gameState->getGameData() : nullptr);
  if (gd && unitType < gd->getUnits().size()) {
    std::string n = gd->getUnits()[unitType].name;
    if (!n.empty())
      return n;
  }
  return "Unit";
}

std::vector<int> ColonyScreen::getColonyDockUnitIndices(
    const Colonize::ColonyData &colony) const {
  std::vector<int> indices;
  if (!_gameState)
    return indices;
  const auto &units = _gameState->getUnits();
  for (size_t u = 0; u < units.size(); ++u) {
    const auto &unit = units[u];
    if (unit.type == 0xFF || unit.isInEuropeOrTransit())
      continue;
    if (unit.x == colony.x && unit.y == colony.y &&
        unit.owner == colony.nation) {
      if (isShipOrWagon(unit.type)) {
        indices.push_back(static_cast<int>(u));
      }
    }
  }
  if (!_customDockUnitOrder.empty() && indices.size() > 1) {
    std::vector<int> sorted;
    std::unordered_set<int> remaining(indices.begin(), indices.end());
    for (int idx : _customDockUnitOrder) {
      if (remaining.count(idx)) {
        sorted.push_back(idx);
        remaining.erase(idx);
      }
    }
    for (int idx : indices) {
      if (remaining.count(idx)) {
        sorted.push_back(idx);
      }
    }
    return sorted;
  }
  return indices;
}

void ColonyScreen::drawMiniBoat(SDL_Renderer *renderer, int vx, int vy,
                                float scaleX, float scaleY) {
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

std::string ColonyScreen::getLabel(const std::string &section, size_t index,
                                   const std::string &fallback) const {
  if (getLabelManager()) {
    std::string s = getLabelManager()->getLabel(section, index);
    if (!s.empty())
      return s;
  }
  if (_gameData) {
    const auto *entry = _gameData->getLabels().getEntry(section);
    if (entry && index < entry->lines.size()) {
      std::string s = entry->lines[index].getPlainText();
      if (!s.empty() && s[0] != ';')
        return s;
    }
  }
  return fallback;
}

int ColonyScreen::getBuildingLayoutIndex(
    int colonyIdx, const Colonize::ColonyData &colony) const {
  if (_layoutOverride >= 0)
    return _layoutOverride;

  // Authentic verified building layout by colony coordinates (unique per colony
  // across saves 00..07)
  struct KnownLayout {
    uint8_t x, y;
    int layout;
  };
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
      {40, 8, 2}, // Trois Rivieres
      {48, 9, 1}, // Recife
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
  for (const auto &kl : kKnownLayouts) {
    if (colony.x == kl.x && colony.y == kl.y) {
      return kl.layout;
    }
  }

  if (std::string(colony.name) == "Isabella")
    return 0;
  if (std::string(colony.name) == "Recife")
    return 1;
  if (std::string(colony.name).find("Trois") != std::string::npos)
    return 2;
  if (std::string(colony.name).find("Vlissingen") != std::string::npos)
    return 3;
  if (std::string(colony.name).find("Amsterdam") != std::string::npos)
    return 4;
  if (std::string(colony.name).find("Roanoke") != std::string::npos)
    return 5;
  return (colonyIdx >= 0) ? (colonyIdx % 6) : 0;
}

const BuildingLayout &ColonyScreen::getBuildingLayout(int layoutIdx) const {
  int idx = std::clamp(layoutIdx, 0, 5);
  return kBuildingLayouts[idx];
}

BuildingLayout ColonyScreen::getColonyBuildingLayout(
    int colonyIdx, const Colonize::ColonyData &colony) const {
  uint32_t seedBase = 0;
  if (_gameState) {
    seedBase = _gameState->getTail().colonyLayoutSeed;
  }
  if (_layoutOverride >= 0 || seedBase == 0) {
    return getBuildingLayout(getBuildingLayoutIndex(colonyIdx, colony));
  }

  // Authentic DOS 15-slot PRNG (DGROUP DS:0x025c, function at 0x25c24..0x25d9f)
  static const SDL_Point kDosSlotCoords[15] = {
      {56, 13},
      {145, 15},
      {173, 18},
      {8, 41},
      {37, 45},
      {67, 54},
      {96, 53}, // Slots 0..6 (Size 0, 23x27)
      {6, 14},
      {128, 53},
      {10, 76},
      {15, 102}, // Slots 7..10 (Size 1,
                 // 44x22)
      {87, 11},
      {66, 87},   // Slots 11..12 (Size 2, 53x37)
      {123, 106}, // Slot 13 (Size 3, Fortification)
      {123, 55}   // Slot 14 (Size 4, Docks)
  };

  uint32_t s = (seedBase + (static_cast<uint32_t>(colony.y) << 8) +
                static_cast<uint32_t>(colony.x)) &
               0xFFFFFFFFu;
  auto randRange = [&s](int lo, int hi) -> int {
    int n = hi - lo + 1;
    if (n <= 0)
      return lo;
    s = (s * 0x41C64E6Du + 0x3039u) & 0xFFFFFFFFu;
    uint16_t dx = static_cast<uint16_t>((s >> 16) & 0xFFFFu);
    return lo + static_cast<int>(dx % static_cast<uint16_t>(n));
  };

  static const int kSizeCounts[5] = {7, 4, 2, 1, 1};
  static const int kSizeStarts[5] = {0, 7, 11, 13, 14};
  int slotSize[15];
  for (int sz = 0; sz < 5; ++sz) {
    for (int j = 0; j < kSizeCounts[sz]; ++j) {
      slotSize[kSizeStarts[sz] + j] = sz;
    }
  }

  int perm[15];
  for (int i = 0; i < 15; ++i) {
    perm[i] = -1;
  }
  for (int i = 0; i < 15; ++i) {
    int sz = slotSize[i];
    int k = 0;
    do {
      k = kSizeStarts[sz] + randRange(0, kSizeCounts[sz] - 1);
    } while (perm[k] >= 0);
    perm[k] = i;
  }

  static const int kChainOrd[15] = {13, 7, 14, 11, 8,  9,  0, 1,
                                    2,  3, 4,  5,  10, 12, 6};
  int chainForSlot[15];
  for (int i = 0; i < 15; ++i) {
    chainForSlot[i] = -1;
  }
  for (int ch = 0; ch < 15; ++ch) {
    chainForSlot[perm[kChainOrd[ch]]] = ch;
  }

  auto isChainBuilt = [&colony](int ch) -> bool {
    switch (ch) {
    case 0:
      return colony.buildings.stockade > 0;
    case 1:
      return colony.buildings.armory > 0;
    case 2:
      return colony.buildings.docks > 0;
    case 3:
      return colony.buildings.townHall > 0;
    case 4:
      return colony.buildings.schoolhouse > 0;
    case 5:
      return colony.buildings.warehouse > 0 || colony.buildings.stables > 0 ||
             colony.warehouseLevel > 0;
    case 6:
      return colony.buildings.customHouse > 0;
    case 7:
      return colony.buildings.printingPress > 0;
    case 8:
      return colony.buildings.weaversHouse > 0;
    case 9:
      return colony.buildings.tobacconistsHouse > 0;
    case 10:
      return colony.buildings.rumDistillersHouse > 0;
    case 11:
      return colony.buildings.furTradersHouse > 0;
    case 12:
      return colony.buildings.carpentersShop > 0;
    case 13:
      return colony.buildings.church > 0;
    case 14:
      return colony.buildings.blacksmithsHouse > 0;
    default:
      return false;
    }
  };

  BuildingLayout layout{};
  layout.hasDynamicSlots = true;
  for (int i = 0; i < 15; ++i) {
    layout.slotCoords[i] = kDosSlotCoords[i];
    int ch = chainForSlot[i];
    layout.slotBuilt[i] = isChainBuilt(ch);
    BuildingPos pos{kDosSlotCoords[i].x, kDosSlotCoords[i].y};
    switch (ch) {
    case 0:
      layout.fortification = pos;
      break;
    case 1:
      layout.armory = pos;
      break;
    case 2:
      layout.docks = pos;
      break;
    case 3:
      layout.townHall = pos;
      break;
    case 4:
      layout.schoolhouse = pos;
      break;
    case 5:
      layout.warehouse = pos;
      layout.stables = pos;
      break;
    case 6:
      layout.customHouse = pos;
      break;
    case 7:
      layout.printingPress = pos;
      break;
    case 8:
      layout.weaversHouse = pos;
      break;
    case 9:
      layout.tobacconistsHouse = pos;
      break;
    case 10:
      layout.rumDistillersHouse = pos;
      break;
    case 11:
      layout.furTradersHouse = pos;
      break;
    case 12:
      layout.carpentersShop = pos;
      break;
    case 13:
      layout.church = pos;
      break;
    case 14:
      layout.blacksmithsHouse = pos;
      break;
    default:
      break;
    }
  }
  return layout;
}

std::vector<int> ColonyScreen::getColonyMilitaryUnitIndices(
    const Colonize::ColonyData &colony) const {
  std::vector<int> indices;
  if (!_gameState)
    return indices;
  const auto &units = _gameState->getUnits();
  for (size_t u = 0; u < units.size(); ++u) {
    const auto &unit = units[u];
    if (unit.type == 0xFF || unit.isInEuropeOrTransit())
      continue;
    if (unit.x == colony.x && unit.y == colony.y &&
        unit.owner == colony.nation) {
      if (!isShipOrWagon(unit.type)) {
        if (_gameData &&
            MovementSystem::getCarrierUnitIndex(*_gameState, *_gameData,
                                                static_cast<int>(u)) >= 0) {
          continue; // Unit is loaded aboard a docked transport
        }
        indices.push_back(static_cast<int>(u));
      }
    }
  }
  if (!_customMilitaryUnitOrder.empty() && indices.size() > 1) {
    std::vector<int> sorted;
    std::unordered_set<int> remaining(indices.begin(), indices.end());
    for (int idx : _customMilitaryUnitOrder) {
      if (remaining.count(idx)) {
        sorted.push_back(idx);
        remaining.erase(idx);
      }
    }
    for (int idx : indices) {
      if (remaining.count(idx)) {
        sorted.push_back(idx);
      }
    }
    return sorted;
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

SDL_Point ColonyScreen::getGateUnitPosition(int unitIndex, int totalGateUnits,
                                            const BuildingLayout &layout) {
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

int ColonyScreen::getStationedUnitIndex(
    const Colonize::ColonyData &colony) const {
  auto indices = getColonyMilitaryUnitIndices(colony);
  for (int idx : indices) {
    if (_gameState && idx >= 0 &&
        idx < static_cast<int>(_gameState->getUnits().size())) {
      if (isBarrierSentryEligible(_gameState->getUnits()[idx].type)) {
        return idx;
      }
    }
  }
  return -1;
}

std::vector<ColonyScreen::GateUnitInfo>
ColonyScreen::getGateUnits(const Colonize::ColonyData &colony) const {
  std::vector<GateUnitInfo> list;
  if (!_gameState)
    return list;

  // Outside humanoid units stationed on the colony map tile
  auto milUnits = getColonyMilitaryUnitIndices(colony);
  for (size_t m = 0; m < milUnits.size(); ++m) {
    int gIdx = milUnits[m];
    if (gIdx >= 0 && gIdx < static_cast<int>(_gameState->getUnits().size())) {
      const auto &unit = _gameState->getUnits()[gIdx];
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

SDL_Rect
ColonyScreen::getBuildingRectForOccupation(uint8_t occupation,
                                           const BuildingLayout &layout) const {
  switch (occupation) {
  case 16: // Preacher (Church)
    return SDL_Rect{layout.church.x, layout.church.y, 53, 37};
  case 17: // Statesman (Town Hall)
    return SDL_Rect{layout.townHall.x, layout.townHall.y, 53, 37};
  case 13: // Carpenter (Carpenters Shop)
    return SDL_Rect{layout.carpentersShop.x, layout.carpentersShop.y, 44, 22};
  case 14: // Blacksmith (Blacksmiths House)
    return SDL_Rect{layout.blacksmithsHouse.x, layout.blacksmithsHouse.y, 23,
                    27};
  case 15: // Gunsmith (Armory)
    return SDL_Rect{layout.armory.x, layout.armory.y, 44, 22};
  case 9: // Distiller (Rum Distillers House)
    return SDL_Rect{layout.rumDistillersHouse.x, layout.rumDistillersHouse.y,
                    23, 27};
  case 11: // Weaver (Weavers House)
    return SDL_Rect{layout.weaversHouse.x, layout.weaversHouse.y, 23, 27};
  case 10: // Tobacconist (Tobacconists House)
    return SDL_Rect{layout.tobacconistsHouse.x, layout.tobacconistsHouse.y, 23,
                    27};
  case 12: // Fur Trader (Fur Traders House)
    return SDL_Rect{layout.furTradersHouse.x, layout.furTradersHouse.y, 23, 27};
  case 18: // Teacher (Schoolhouse)
    return SDL_Rect{layout.schoolhouse.x, layout.schoolhouse.y, 44, 22};
  case 8: // Fisherman (Docks)
    return SDL_Rect{layout.docks.x, layout.docks.y, 75, 48};
  default:
    return SDL_Rect{0, 0, 0, 0};
  }
}

std::vector<IndoorWorkerSpot>
ColonyScreen::getIndoorWorkerSpots(const Colonize::ColonyData &colony) const {
  std::vector<IndoorWorkerSpot> spots;
  const BuildingLayout layout = getColonyBuildingLayout(_colonyIndex, colony);

  auto iconsSS =
      _iconsSheet ? _iconsSheet
                  : (_assetManager ? _assetManager->loadSpriteSheet("ICONS.SS")
                                   : nullptr);

  // 1. Gather all indoor workers grouped by occupation
  std::unordered_map<uint8_t, std::vector<int>> workersByOccupation;
  for (int i = 0; i < static_cast<int>(colony.population) && i < 32; ++i) {
    bool workingOutside = false;
    for (int t = 0; t < 8; ++t) {
      if (colony.tiles[t] == i) {
        workingOutside = true;
        break;
      }
    }
    if (workingOutside)
      continue;

    uint8_t occ = colony.occupation[i];
    SDL_Rect bRect = getBuildingRectForOccupation(occ, layout);
    if (bRect.w <= 0 || bRect.h <= 0)
      continue;

    workersByOccupation[occ].push_back(i);
  }

  // 2. Compute dynamic placement for each occupation group
  for (const auto &entry : workersByOccupation) {
    uint8_t occ = entry.first;
    const auto &citizenIndices = entry.second;
    SDL_Rect bRect = getBuildingRectForOccupation(occ, layout);
    const int totalK = static_cast<int>(citizenIndices.size());
    if (totalK <= 0)
      continue;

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
    case 8: // Docks (75x48)
      frontageOffsetX = 18;
      frontageW = 36;
      break;
    default: // Standard 23x27 shops/houses (Weaver, Tobacconist, Distiller, Fur
             // Trader, Blacksmith, etc.)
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
      if (iconsSS && iconsSS->data && spriteIdx >= 0 &&
          static_cast<size_t>(spriteIdx) < iconsSS->data->getSpriteCount()) {
        sW =
            iconsSS->data->getSprite(static_cast<size_t>(spriteIdx)).getWidth();
        sH = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx))
                 .getHeight();
      }

      int minX = bRect.x + frontageOffsetX + leftMargin;
      int maxX = bRect.x + frontageOffsetX + frontageW - rightMargin - sW;
      if (maxX < minX)
        maxX = minX;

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

  std::sort(spots.begin(), spots.end(),
            [](const IndoorWorkerSpot &a, const IndoorWorkerSpot &b) {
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

bool ColonyScreen::isChangeButtonFlashInverted() const {
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
    return false;
  }
  const auto &col = _gameState->getColonies()[_colonyIndex];
  if (!Colony::shouldFlashChangeButton(col)) {
    return false;
  }
  return _changeFlashElapsed < kChangeButtonFlashInterval;
}

SDL_Rect ColonyScreen::calculateUnitBoundingBox(
    int spriteX, int spriteY, int spriteW, int spriteH, bool hasShadow,
    int shadowOffset, const SDL_Rect *orderBadgeRect, int padX, int padY) {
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

  return SDL_Rect{minX - padX, minY - padY, (maxX - minX + 1) + 2 * padX,
                  (maxY - minY + 1) + 2 * padY};
}

int ColonyScreen::getCitizenSpriteIndex(uint8_t profession) const {
  return EntityRenderer::getCitizenSpriteIndex(profession);
}

ScreenResult ColonyScreen::handleKeyDown(const SDL_KeyboardEvent &keyEvent) {
  switch (keyEvent.keysym.sym) {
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
    if (_activeUnitType == ActiveUnitType::Citizen &&
        _selectedCitizenIndex >= 0) {
      promptClearSpecialtyDialog(_selectedCitizenIndex);
    } else {
      openConstructionDialog();
    }
    return ScreenResult::Continue;

  case SDLK_n:
    setAlwaysShowNumbers(!isAlwaysShowingNumbers());
    return ScreenResult::Continue;

  case SDLK_m:
    _activeViewMode = (_activeViewMode + 1) % 3;
    return ScreenResult::Continue;

  case SDLK_l:
    loadMostValuableCargo();
    return ScreenResult::Continue;

  case SDLK_u:
    unloadAllFromSelectedCarrier();
    return ScreenResult::Continue;

  case SDLK_EQUALS: {
    if ((keyEvent.keysym.mod & KMOD_SHIFT) != 0) {
      if (_gameState && _colonyIndex >= 0 &&
          _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
        auto &col = _gameState->getColonies()[_colonyIndex];
        auto dockUnits = getColonyDockUnitIndices(col);
        if (!dockUnits.empty()) {
          int carrierIdx = dockUnits[_selectedDockUnitIndex <
                                             static_cast<int>(dockUnits.size())
                                         ? _selectedDockUnitIndex
                                         : 0];
          promptHowMuchLoadDialog(_selectedCargoBin, carrierIdx);
        }
      }
    } else {
      if (_gameState && _colonyIndex >= 0 &&
          _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
        auto &col = _gameState->getColonies()[_colonyIndex];
        auto dockUnits = getColonyDockUnitIndices(col);
        if (!dockUnits.empty()) {
          int carrierIdx = dockUnits[_selectedDockUnitIndex <
                                             static_cast<int>(dockUnits.size())
                                         ? _selectedDockUnitIndex
                                         : 0];
          transferCargoToCarrier(col, _selectedCargoBin, carrierIdx);
        }
      }
    }
    return ScreenResult::Continue;
  }

  case SDLK_PLUS:
  case SDLK_KP_PLUS: {
    if (_gameState && _colonyIndex >= 0 &&
        _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
      auto &col = _gameState->getColonies()[_colonyIndex];
      auto dockUnits = getColonyDockUnitIndices(col);
      if (!dockUnits.empty()) {
        int carrierIdx = dockUnits[_selectedDockUnitIndex <
                                           static_cast<int>(dockUnits.size())
                                       ? _selectedDockUnitIndex
                                       : 0];
        promptHowMuchLoadDialog(_selectedCargoBin, carrierIdx);
      }
    }
    return ScreenResult::Continue;
  }

  case SDLK_MINUS: {
    if ((keyEvent.keysym.mod & KMOD_SHIFT) != 0) {
      if (_gameState && _colonyIndex >= 0 &&
          _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
        auto &col = _gameState->getColonies()[_colonyIndex];
        auto dockUnits = getColonyDockUnitIndices(col);
        if (!dockUnits.empty()) {
          int carrierIdx = dockUnits[_selectedDockUnitIndex <
                                             static_cast<int>(dockUnits.size())
                                         ? _selectedDockUnitIndex
                                         : 0];
          auto *carrier = _gameState->getUnit(carrierIdx);
          if (carrier) {
            const int activeHolds = carrier->getActiveCommodityHoldCount();
            int targetSlot = _selectedCarrierSlot;
            if (targetSlot < 0 || targetSlot >= activeHolds ||
                carrier->cargoHold[targetSlot] == 0) {
              for (int s = 0; s < activeHolds; ++s) {
                if (carrier->cargoHold[s] > 0) {
                  targetSlot = s;
                  break;
                }
              }
            }
            if (targetSlot >= 0 && targetSlot < activeHolds &&
                carrier->cargoHold[targetSlot] > 0) {
              promptHowMuchUnloadDialog(carrierIdx, targetSlot);
            }
          }
        }
      }
    } else {
      if (_gameState && _colonyIndex >= 0 &&
          _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
        auto &col = _gameState->getColonies()[_colonyIndex];
        auto dockUnits = getColonyDockUnitIndices(col);
        if (!dockUnits.empty()) {
          int carrierIdx = dockUnits[_selectedDockUnitIndex <
                                             static_cast<int>(dockUnits.size())
                                         ? _selectedDockUnitIndex
                                         : 0];
          auto *carrier = _gameState->getUnit(carrierIdx);
          if (carrier) {
            const int activeHolds = carrier->getActiveCommodityHoldCount();
            int targetSlot = _selectedCarrierSlot;
            if (targetSlot < 0 || targetSlot >= activeHolds ||
                carrier->cargoHold[targetSlot] == 0) {
              for (int s = 0; s < activeHolds; ++s) {
                if (carrier->cargoHold[s] > 0) {
                  targetSlot = s;
                  break;
                }
              }
            }
            if (targetSlot >= 0 && targetSlot < activeHolds &&
                carrier->cargoHold[targetSlot] > 0) {
              tryUnloadCargoFromCarrier(col, carrierIdx, targetSlot);
            }
          }
        }
      }
    }
    return ScreenResult::Continue;
  }

  case SDLK_KP_MINUS: {
    if (_gameState && _colonyIndex >= 0 &&
        _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
      auto &col = _gameState->getColonies()[_colonyIndex];
      auto dockUnits = getColonyDockUnitIndices(col);
      if (!dockUnits.empty()) {
        int carrierIdx = dockUnits[_selectedDockUnitIndex <
                                           static_cast<int>(dockUnits.size())
                                       ? _selectedDockUnitIndex
                                       : 0];
        auto *carrier = _gameState->getUnit(carrierIdx);
        if (carrier) {
          const int activeHolds = carrier->getActiveCommodityHoldCount();
          int targetSlot = _selectedCarrierSlot;
          if (targetSlot < 0 || targetSlot >= activeHolds ||
              carrier->cargoHold[targetSlot] == 0) {
            for (int s = 0; s < activeHolds; ++s) {
              if (carrier->cargoHold[s] > 0) {
                targetSlot = s;
                break;
              }
            }
          }
          if (targetSlot >= 0 && targetSlot < activeHolds &&
              carrier->cargoHold[targetSlot] > 0) {
            tryUnloadCargoFromCarrier(col, carrierIdx, targetSlot);
          }
        }
      }
    }
    return ScreenResult::Continue;
  }

  case SDLK_UNDERSCORE: {
    if (_gameState && _colonyIndex >= 0 &&
        _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
      auto &col = _gameState->getColonies()[_colonyIndex];
      auto dockUnits = getColonyDockUnitIndices(col);
      if (!dockUnits.empty()) {
        int carrierIdx = dockUnits[_selectedDockUnitIndex <
                                           static_cast<int>(dockUnits.size())
                                       ? _selectedDockUnitIndex
                                       : 0];
        auto *carrier = _gameState->getUnit(carrierIdx);
        if (carrier) {
          const int activeHolds = carrier->getActiveCommodityHoldCount();
          int targetSlot = _selectedCarrierSlot;
          if (targetSlot < 0 || targetSlot >= activeHolds ||
              carrier->cargoHold[targetSlot] == 0) {
            for (int s = 0; s < activeHolds; ++s) {
              if (carrier->cargoHold[s] > 0) {
                targetSlot = s;
                break;
              }
            }
          }
          if (targetSlot >= 0 && targetSlot < activeHolds &&
              carrier->cargoHold[targetSlot] > 0) {
            promptHowMuchUnloadDialog(carrierIdx, targetSlot);
          }
        }
      }
    }
    return ScreenResult::Continue;
  }

  default:
    break;
  }
  return ScreenResult::Continue;
}

ScreenResult ColonyScreen::handleMouseDown(int vx, int vy, uint8_t button) {
  if (button == SDL_BUTTON_RIGHT) {
    if (_activeUnitType == ActiveUnitType::Citizen &&
        _selectedCitizenIndex >= 0) {
      _ignoreDialogMouseUp = true;
      promptClearSpecialtyDialog(_selectedCitizenIndex);
      return ScreenResult::Continue;
    }
  }

  if (button == SDL_BUTTON_LEFT) {
    // 1. Click on Exit button (x >= 304, y in 180..200 or legacy y in 58..72)
    if (vx >= 304 && vx < 320 &&
        ((vy >= 180 && vy <= 200) || (vy >= 58 && vy <= 72))) {
      return ScreenResult::PopScreen;
    }

    // 2. Click on top bar colony cycling arrows or colony name (vy <= 14)
    if (vy <= 14) {
      if (_playerColonyIndices.size() > 1) {
        if (vx >= 2 && vx <= 22) {
          previousColony();
          return ScreenResult::Continue;
        }
        if (vx >= 300 && vx <= 318) {
          nextColony();
          return ScreenResult::Continue;
        }
      }
      if (vx >= 25 && vx <= 295) {
        promptRenameColonyDialog();
        return ScreenResult::Continue;
      }
    }

    // 4. Click on construction controls in Tab 2 (vx in 206..303, vy in
    // 128..178 when _activeViewMode == 2)
    if (_activeViewMode == 2 && vx >= 206 && vx <= 303 && vy >= 128 &&
        vy <= 178) {
      _ignoreDialogMouseUp = true;
      const bool hasProject =
          (_gameState && _colonyIndex >= 0 &&
           _colonyIndex < static_cast<int>(_gameState->getColonies().size()) &&
           _gameState->getColonies()[_colonyIndex].buildingInProduction != 255);
      if (hasProject && vx >= 212 && vx <= 245 && vy >= 135 && vy <= 152) {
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

      if (_gameState && _colonyIndex >= 0 &&
          _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
        auto &col = _gameState->getColonies()[_colonyIndex];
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

    if (_gameState && _colonyIndex >= 0 &&
        _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
      const auto &col = _gameState->getColonies()[_colonyIndex];
      auto iconsSS =
          _iconsSheet
              ? _iconsSheet
              : (_assetManager ? _assetManager->loadSpriteSheet("ICONS.SS")
                               : nullptr);
      const BuildingLayout layout = getColonyBuildingLayout(_colonyIndex, col);
      auto militaryUnits = getColonyMilitaryUnitIndices(col);

      // 7. Click on grass area (colonists and stationed soldiers at x
      // in 2..121, y in 140..161)
      if (vx >= 2 && vx <= 121 && vy >= 140 && vy <= 161) {
        const int popCount = std::min(static_cast<int>(col.population), 32);
        const int citizenStep = (popCount > 1) ? std::max(2, std::min(8, (114 - 6) / (popCount - 1))) : 8;
        for (int i = popCount - 1; i >= 0; --i) {
          int colonistX = 2 + i * citizenStep;
          int colonistY = 143;
          int colonistSprite = getCitizenSpriteIndex(col.profession[i]);
          int sW = 6, sH = 16;
          if (iconsSS && iconsSS->data && colonistSprite >= 0 &&
              static_cast<size_t>(colonistSprite) <
                  iconsSS->data->getSpriteCount()) {
            sW = iconsSS->data->getSprite(static_cast<size_t>(colonistSprite))
                     .getWidth();
            sH = iconsSS->data->getSprite(static_cast<size_t>(colonistSprite))
                     .getHeight();
          }
          if (vx >= colonistX - 1 && vx <= colonistX + sW + 1 &&
              vy >= colonistY - 1 && vy <= colonistY + sH + 1) {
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
        }
      }

      // 8. Click on 3x3 mini-map worked tiles (vx in 224..295, vy in 32..103)
      if (vx >= 224 && vx < 296 && vy >= 32 && vy < 104) {
        int dx = (vx - 224) / 24 - 1;
        int dy = (vy - 32) / 24 - 1;
        if (dx != 0 || dy != 0) {
          int offsetIdx = getTileIndexFromOffset(dx, dy);
          Colony colonyModel(const_cast<Colonize::ColonyData &>(col),
                             *_gameState, _gameData.get());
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
        // Check Sentry units at fortification / fence opening
        // Pass 0 prioritizes exact sprite body bounds over adjacent shadow/padding;
        // Pass 1 falls back to padded bounding box.
        auto gateUnits = getGateUnits(col);
        int totalGateUnits = static_cast<int>(gateUnits.size());
        for (int pass = 0; pass < 2; ++pass) {
          for (int i = totalGateUnits - 1; i >= 0; --i) {
            const auto &gu = gateUnits[i];
            SDL_Point pt = getGateUnitPosition(i, totalGateUnits, layout);
            int sentryX = pt.x;
            int sentryY = pt.y;
            int unitSprite = gu.spriteIndex;
            int sW = 8, sH = 16;
            if (iconsSS && iconsSS->data && unitSprite >= 0 &&
                static_cast<size_t>(unitSprite) <
                    iconsSS->data->getSpriteCount()) {
              sW = iconsSS->data->getSprite(static_cast<size_t>(unitSprite))
                       .getWidth();
              sH = iconsSS->data->getSprite(static_cast<size_t>(unitSprite))
                       .getHeight();
            }
            SDL_Rect hitRect =
                (pass == 0)
                    ? SDL_Rect{sentryX, sentryY, sW, sH}
                    : calculateUnitBoundingBox(sentryX, sentryY, sW, sH, true,
                                               2, nullptr);
            if (vx >= hitRect.x && vx < hitRect.x + hitRect.w &&
                vy >= hitRect.y && vy < hitRect.y + hitRect.h) {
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
        }

        // Check indoor workers first
        auto workerSpots = getIndoorWorkerSpots(col);
        for (const auto &spot : workerSpots) {
          SDL_Rect unitBox = calculateUnitBoundingBox(spot.x, spot.y, spot.w,
                                                      spot.h, true, 2, nullptr);
          if (vx >= unitBox.x && vx < unitBox.x + unitBox.w &&
              vy >= unitBox.y && vy < unitBox.y + unitBox.h) {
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
            {10, layout.tobacconistsHouse, 23, 27,
             col.buildings.tobacconistsHouse > 0},
            {9, layout.rumDistillersHouse, 23, 27,
             col.buildings.rumDistillersHouse > 0},
            {12, layout.furTradersHouse, 23, 27,
             col.buildings.furTradersHouse > 0},
            {13, layout.carpentersShop, 44, 22,
             col.buildings.carpentersShop > 0},
            {14, layout.blacksmithsHouse, 23, 27,
             col.buildings.blacksmithsHouse > 0},
            {16, layout.church, 53, 37, col.buildings.church > 0},
            {18, layout.schoolhouse, 44, 22, col.buildings.schoolhouse > 0},
            {15, layout.armory, 44, 22, col.buildings.armory > 0},
            {8, layout.docks, 75, 48, col.buildings.docks > 0}};

        for (const auto &b : bldgs) {
          if (!b.built)
            continue;
          if (vx >= b.pos.x && vx < b.pos.x + b.w && vy >= b.pos.y &&
              vy < b.pos.y + b.h) {
            int indoorWorker = -1;
            for (int i = 0; i < static_cast<int>(col.population) && i < 32; ++i) {
              if (col.occupation[i] == b.occupation) {
                bool workingOutside = false;
                for (int t = 0; t < 8; ++t) {
                  if (col.tiles[t] == i) {
                    workingOutside = true;
                    break;
                  }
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
        // Custom House export settings dialog
        if (col.buildings.customHouse > 0) {
          if (vx >= layout.customHouse.x && vx < layout.customHouse.x + 23 &&
              vy >= layout.customHouse.y && vy < layout.customHouse.y + 27) {
            promptCustomHouseDialog();
            return ScreenResult::Continue;
          }
        }
      }

      // 10. Click on Military Units in Tab 1 (vx in 206..303, vy in 128..179
      // when _activeViewMode == 1)
      if (_activeViewMode == 1 && vx >= 206 && vx <= 303 && vy >= 128 &&
          vy <= 179) {
        int curX = 212;
        size_t m = 0;
        for (; m < militaryUnits.size(); ++m) {
          const auto &u = _gameState->getUnits()[militaryUnits[m]];
          int spriteIdx = EntityRenderer::getUnitSpriteIndex(u);
          int sW = 8, sH = 16;
          if (iconsSS && iconsSS->data && spriteIdx >= 0 &&
              static_cast<size_t>(spriteIdx) <
                  iconsSS->data->getSpriteCount()) {
            sW = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx))
                     .getWidth();
            sH = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx))
                     .getHeight();
          }
          bool isWide = (sW >= 12);
          int unitSpriteX = isWide ? (curX + 2) : (curX + 3);
          int unitSpriteY = 174 - sH;
          const SDL_Point badgeOff =
              EntityRenderer::getUnitBadgeNativeOffset(u, sW);
          int badgeX = isWide ? (curX + badgeOff.x) : (unitSpriteX + sW - 1);
          int badgeY = isWide ? (unitSpriteY + badgeOff.y) : 165;
          int badgeW = 7;
          int badgeH = 9;
          SDL_Rect badgeRect{badgeX, badgeY, badgeW, badgeH};
          int padX = isWide ? 0 : 1;
          SDL_Rect unitRect = calculateUnitBoundingBox(
              unitSpriteX, unitSpriteY, sW, sH, true, 2, &badgeRect, padX, 1);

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
          const auto &u = _gameState->getUnits()[militaryUnits[m]];
          int spriteIdx = EntityRenderer::getUnitSpriteIndex(u);
          int sW = 8, sH = 16;
          if (iconsSS && iconsSS->data && spriteIdx >= 0 &&
              static_cast<size_t>(spriteIdx) <
                  iconsSS->data->getSpriteCount()) {
            sW = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx))
                     .getWidth();
            sH = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx))
                     .getHeight();
          }
          int miniW = std::max(1, static_cast<int>(std::round(sW / 2.5f)));
          int miniH = std::max(1, static_cast<int>(std::round(sH / 2.5f)));
          int miniY = 156 - miniH;
          if (overflowX + miniW > 303)
            break;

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
        int maxDock =
            std::min<int>(kMaxDockShips, static_cast<int>(dockUnits.size()));
        for (int i = 0; i < maxDock; ++i) {
          const auto &u = _gameState->getUnits()[dockUnits[i]];
          int spriteIdx = EntityRenderer::getUnitSpriteIndex(u);
          int spriteW = 14;
          int spriteH = 16;
          if (iconsSS && iconsSS->data && spriteIdx >= 0 &&
              static_cast<size_t>(spriteIdx) <
                  iconsSS->data->getSpriteCount()) {
            spriteW = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx))
                          .getWidth();
            spriteH = iconsSS->data->getSprite(static_cast<size_t>(spriteIdx))
                          .getHeight();
          }
          const auto uType = static_cast<Colonize::UnitType>(u.type);
          const bool isWagon = (uType == Colonize::UnitType::WagonTrain);
          const int unitSpriteX = curShipX + (16 - spriteW);
          const int unitSpriteY = isWagon ? (kDockStartY + 2) : kDockStartY;
          int badgeX = unitSpriteX + spriteW - 7;
          if (isWagon) {
            badgeX = curShipX + 6;
          } else if (uType == Colonize::UnitType::Caravel ||
                     uType == Colonize::UnitType::Merchantman) {
            badgeX = curShipX;
          }
          const SDL_Rect badgeRect{badgeX, unitSpriteY, 7, 9};
          const SDL_Rect unitRect =
              calculateUnitBoundingBox(unitSpriteX, unitSpriteY, spriteW,
                                       spriteH, true, 2, &badgeRect, 1, 1);
          if (vx >= unitRect.x && vx < unitRect.x + unitRect.w &&
              vy >= unitRect.y && vy < unitRect.y + unitRect.h) {
            if (_activeUnitType == ActiveUnitType::MilitaryUnit &&
                _selectedMilitaryUnitIndex >= 0 &&
                _selectedMilitaryUnitIndex <
                    static_cast<int>(militaryUnits.size())) {
              int unitIdx = militaryUnits[_selectedMilitaryUnitIndex];
              int shipIdx = dockUnits[i];
              if (_gameData && MovementSystem::boardUnitOntoShip(
                                   *_gameState, *_gameData, unitIdx, shipIdx)) {
                _activeUnitType = ActiveUnitType::Citizen;
                _selectedDockUnitIndex = i;
                return ScreenResult::Continue;
              }
            }
            _focusTarget = FocusTarget::DockCarrier;
            if (_selectedDockUnitIndex == i) {
              promptShipOrdersDialog(dockUnits[i]);
            } else {
              _selectedDockUnitIndex = i;
            }
            return ScreenResult::Continue;
          }
          curShipX += kDockShipStepX;
        }

        if (dockUnits.size() > kMaxDockShips) {
          int boatX = kMiniBoatStartX;
          int boatY = kMiniBoatStartY;
          for (size_t i = kMaxDockShips; i < dockUnits.size(); ++i) {
            if (boatY > kMiniBoatStartY + 2 * kMiniBoatStepY)
              break;
            if (vx >= boatX - 1 && vx <= boatX + 3 && vy >= boatY - 1 &&
                vy <= boatY + 4) {
              if (_activeUnitType == ActiveUnitType::MilitaryUnit &&
                  _selectedMilitaryUnitIndex >= 0 &&
                  _selectedMilitaryUnitIndex <
                      static_cast<int>(militaryUnits.size())) {
                int unitIdx = militaryUnits[_selectedMilitaryUnitIndex];
                int shipIdx = dockUnits[i];
                if (_gameData &&
                    MovementSystem::boardUnitOntoShip(*_gameState, *_gameData,
                                                      unitIdx, shipIdx)) {
                  _activeUnitType = ActiveUnitType::Citizen;
                  _selectedDockUnitIndex = static_cast<int>(i);
                  return ScreenResult::Continue;
                }
              }
              _focusTarget = FocusTarget::DockCarrier;
              if (_selectedDockUnitIndex == static_cast<int>(i)) {
                promptShipOrdersDialog(dockUnits[i]);
              } else {
                _selectedDockUnitIndex = static_cast<int>(i);
              }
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

      // 12. Click / drag start on pier cargo spots (disembark passenger unit or
      // unload/drag commodity cargo)
      if (vx >= kCargoSlotStartX &&
          vx < kCargoSlotStartX + 6 * kCargoSlotSpacing && vy >= kCargoSlotY &&
          vy <= kCargoSlotY + 14) {
        auto pierDockUnits = getColonyDockUnitIndices(col);
        if (!pierDockUnits.empty() && _selectedDockUnitIndex >= 0 &&
            _selectedDockUnitIndex < static_cast<int>(pierDockUnits.size())) {
          int shipIdx = pierDockUnits[_selectedDockUnitIndex];
          int slot = (vx - kCargoSlotStartX) / kCargoSlotSpacing;
          if (slot >= 0 && slot < 6) {
            _selectedCarrierSlot = slot;
            auto *ship = _gameState->getUnit(shipIdx);
            if (ship && slot < ship->getActiveCommodityHoldCount() &&
                ship->cargoHold[slot] > 0) {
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
              auto contained = MovementSystem::getContainedUnits(
                  *_gameState, *_gameData, shipIdx);
              const int activeHolds =
                  ship ? ship->getActiveCommodityHoldCount() : 0;
              const int pSlot = slot - activeHolds;
              if (pSlot >= 0 && pSlot < static_cast<int>(contained.size())) {
                int pUnitIdx = contained[pSlot];
                MovementSystem::disembarkUnitFromShip(*_gameState, *_gameData,
                                                      pUnitIdx);
                return ScreenResult::Continue;
              }
            }
          }
        }
      }
    }
  }
  return ScreenResult::Continue;
}

ScreenResult ColonyScreen::handleCargoDrop(int vx, int vy, int draggedCargo,
                                           Colonize::ColonyData &col) {
  auto dockUnits = getColonyDockUnitIndices(col);
  if (!dockUnits.empty()) {
    bool droppedOnDock = false;
    int targetCarrierIdx =
        dockUnits[_selectedDockUnitIndex < static_cast<int>(dockUnits.size())
                      ? _selectedDockUnitIndex
                      : 0];
    int targetSlot = -1;

    if (vx >= kCargoSlotStartX &&
        vx < kCargoSlotStartX + 6 * kCargoSlotSpacing &&
        vy >= kCargoSlotY - 2 && vy <= kCargoSlotY + 16) {
      targetSlot = (vx - kCargoSlotStartX) / kCargoSlotSpacing;
      if (targetSlot < 0 || targetSlot >= 6)
        targetSlot = -1;
      droppedOnDock = true;
    } else {
      int curShipX = kDockStartX;
      int maxDock =
          std::min<int>(kMaxDockShips, static_cast<int>(dockUnits.size()));
      for (int i = 0; i < maxDock; ++i) {
        if (vx >= curShipX - 2 && vx < curShipX + kDockShipStepX + 2 &&
            vy >= kDockStartY - 2 && vy <= kDockStartY + 18) {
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
    const int popCount = std::min(static_cast<int>(col.population), 32);
    const int citizenStep = (popCount > 1) ? std::max(2, std::min(8, (114 - 6) / (popCount - 1))) : 8;
    for (int i = popCount - 1; i >= 0; --i) {
      int colonistX = 2 + i * citizenStep;
      int colonistY = 143;
      if (vx >= colonistX - 1 && vx <= colonistX + 13 && vy >= colonistY - 1 &&
          vy <= colonistY + 17) {
        handleWarehouseBinCitizenInteraction(draggedCargo, i);
        return ScreenResult::Continue;
      }
    }
  }
  return ScreenResult::Continue;
}

ScreenResult ColonyScreen::handleCitizenDrop(int vx, int vy, int draggedCitizen,
                                             Colonize::ColonyData &col,
                                             const BuildingLayout &layout) {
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

  // Check grass area drop (freeing colonist to map -> station at gate /
  // barrier):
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
        if (!colonyModel.isTileWorked(offsetIdx) ||
            colonyModel.getWorkerCitizenIndex(offsetIdx) != draggedCitizen) {
          if (checkAndPromptIndianLandDialog(offsetIdx, draggedCitizen, -1)) {
            return ScreenResult::Continue;
          }
          Colony::assignToTile(col, offsetIdx, draggedCitizen, *_gameState,
                               _gameData.get());
          _focusTarget = FocusTarget::MiniMapTile;
          _selectedCitizenIndex = draggedCitizen;
          return ScreenResult::Continue;
        }
      }
    }
  }

  // Check indoor buildings drop:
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
      {10, layout.tobacconistsHouse, 23, 27,
       col.buildings.tobacconistsHouse > 0},
      {9, layout.rumDistillersHouse, 23, 27,
       col.buildings.rumDistillersHouse > 0},
      {12, layout.furTradersHouse, 23, 27, col.buildings.furTradersHouse > 0},
      {13, layout.carpentersShop, 44, 22, col.buildings.carpentersShop > 0},
      {14, layout.blacksmithsHouse, 23, 27, col.buildings.blacksmithsHouse > 0},
      {16, layout.church, 53, 37, col.buildings.church > 0},
      {18, layout.schoolhouse, 44, 22, col.buildings.schoolhouse > 0},
      {15, layout.armory, 44, 22, col.buildings.armory > 0},
      {8, layout.docks, 75, 48, col.buildings.docks > 0}};

  for (const auto &b : bldgs) {
    if (!b.built)
      continue;
    if (vx >= b.pos.x && vx < b.pos.x + b.w && vy >= b.pos.y &&
        vy < b.pos.y + b.h + 2) {
      if (col.occupation[draggedCitizen] != b.occupation &&
          Colony::canAssignToBuilding(col, b.occupation)) {
        Colony::assignToBuilding(col, draggedCitizen, b.occupation);
        _focusTarget = FocusTarget::SettlementBuilding;
        _selectedCitizenIndex = draggedCitizen;
        return ScreenResult::Continue;
      }
      break;
    }
  }

  return ScreenResult::Continue;
}

ScreenResult ColonyScreen::handleOutsideUnitDrop(int vx, int vy,
                                                 int draggedOutsideUnit,
                                                 Colonize::ColonyData &col,
                                                 const BuildingLayout &layout) {
  if (!_gameState || draggedOutsideUnit < 0 ||
      draggedOutsideUnit >= static_cast<int>(_gameState->getUnits().size())) {
    return ScreenResult::Continue;
  }

  // Check warehouse bins drop (e.g. horses to mount dragoon)
  if (vy >= 179 && vy <= 199 && vx < 304) {
    int bin = std::clamp(vx / 19, 0, 15);
    if (bin == 8 &&
        Colony::canMountDragoon(col, draggedOutsideUnit, *_gameState)) {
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
          if (checkAndPromptIndianLandDialog(offsetIdx, -1,
                                             draggedOutsideUnit)) {
            return ScreenResult::Continue;
          }
          int newIdx =
              Colony::addUnitToColony(col, *_gameState, draggedOutsideUnit);
          if (newIdx >= 0) {
            onGlobalUnitRemoved(draggedOutsideUnit);
            Colony::assignToTile(col, offsetIdx, newIdx, *_gameState,
                                 _gameData.get());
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
      {10, layout.tobacconistsHouse, 23, 27,
       col.buildings.tobacconistsHouse > 0},
      {9, layout.rumDistillersHouse, 23, 27,
       col.buildings.rumDistillersHouse > 0},
      {12, layout.furTradersHouse, 23, 27, col.buildings.furTradersHouse > 0},
      {13, layout.carpentersShop, 44, 22, col.buildings.carpentersShop > 0},
      {14, layout.blacksmithsHouse, 23, 27, col.buildings.blacksmithsHouse > 0},
      {16, layout.church, 53, 37, col.buildings.church > 0},
      {18, layout.schoolhouse, 44, 22, col.buildings.schoolhouse > 0},
      {15, layout.armory, 44, 22, col.buildings.armory > 0},
      {8, layout.docks, 75, 48, col.buildings.docks > 0}};

  for (const auto &b : bldgs) {
    if (!b.built)
      continue;
    if (vx >= b.pos.x && vx < b.pos.x + b.w && vy >= b.pos.y &&
        vy < b.pos.y + b.h + 2) {
      if (Colony::canAddUnitToColony(col, draggedOutsideUnit, *_gameState) &&
          Colony::canAssignToBuilding(col, b.occupation)) {
        int newIdx =
            Colony::addUnitToColony(col, *_gameState, draggedOutsideUnit);
        if (newIdx >= 0) {
          onGlobalUnitRemoved(draggedOutsideUnit);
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
    int maxDock =
        std::min<int>(kMaxDockShips, static_cast<int>(dockUnits.size()));
    for (int i = 0; i < maxDock; ++i) {
      if (vx >= curShipX - 2 && vx < curShipX + kDockShipStepX + 2 &&
          vy >= kDockStartY - 2 && vy <= kDockStartY + 18) {
        targetShipIdx = dockUnits[i];
        break;
      }
      curShipX += kDockShipStepX;
    }
    if (targetShipIdx < 0 && vx >= 120 && vx <= 205 && vy >= 128 && vy <= 178) {
      targetShipIdx = dockUnits[0];
    }
    if (targetShipIdx >= 0) {
      if (_gameData &&
          MovementSystem::boardUnitOntoShip(
              *_gameState, *_gameData, draggedOutsideUnit, targetShipIdx)) {
        _activeUnitType = ActiveUnitType::Citizen;
        return ScreenResult::Continue;
      }
    }
  }

  return ScreenResult::Continue;
}

ScreenResult ColonyScreen::handleClickWithoutDrag(int draggedCitizen,
                                                  int draggedOutsideUnit,
                                                  int draggedCargo,
                                                  int draggedCarrierSlot,
                                                  int draggedCarrierUnit) {
  if (draggedCitizen >= 0) {
    openSelectProfessionDialog(draggedCitizen);
  } else if (draggedOutsideUnit >= 0 && _gameState && _colonyIndex >= 0 &&
             _colonyIndex <
                 static_cast<int>(_gameState->getColonies().size())) {
    if (_focusTarget == FocusTarget::MilitaryTabUnit) {
      promptColonyUnitOrdersDialog(draggedOutsideUnit);
    } else if (_focusTarget == FocusTarget::SettlementSentry) {
      openOutsideUnitProfessionDialog(draggedOutsideUnit);
    }
  } else if (draggedCargo >= 0 && _gameState && _colonyIndex >= 0 &&
             _colonyIndex <
                 static_cast<int>(_gameState->getColonies().size())) {
    auto &col = _gameState->getColonies()[_colonyIndex];
    auto militaryUnits = getColonyMilitaryUnitIndices(col);
    if (_activeUnitType == ActiveUnitType::Citizen &&
        _selectedCitizenIndex >= 0 && _selectedCitizenIndex < col.population) {
      handleWarehouseBinCitizenInteraction(draggedCargo, _selectedCitizenIndex);
    } else if (_activeUnitType == ActiveUnitType::MilitaryUnit &&
               _selectedMilitaryUnitIndex >= 0 &&
               _selectedMilitaryUnitIndex <
                   static_cast<int>(militaryUnits.size())) {
      int unitIdx = militaryUnits[_selectedMilitaryUnitIndex];
      if (draggedCargo == 8 &&
          Colony::canMountDragoon(col, unitIdx, *_gameState)) {
        Colony::mountDragoon(col, *_gameState, unitIdx);
      }
    }
  } else if (draggedCarrierSlot >= 0 && draggedCarrierUnit >= 0 && _gameState &&
             _colonyIndex >= 0 &&
             _colonyIndex <
                 static_cast<int>(_gameState->getColonies().size())) {
    _selectedCarrierSlot = draggedCarrierSlot;
    auto &col = _gameState->getColonies()[_colonyIndex];
    tryUnloadCargoFromCarrier(col, draggedCarrierUnit, draggedCarrierSlot);
  }
  return ScreenResult::Continue;
}

ScreenResult ColonyScreen::handleMouseDrop(int vx, int vy, int draggedCitizen,
                                           int draggedOutsideUnit,
                                           int draggedCargo,
                                           int draggedCarrierSlot,
                                           int draggedCarrierUnit) {
  if (std::abs(vx - _dragStartX) > 2 || std::abs(vy - _dragStartY) > 2) {
    if (_gameState && _colonyIndex >= 0 &&
        _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
      auto &col = _gameState->getColonies()[_colonyIndex];

      if (draggedCargo >= 0) {
        return handleCargoDrop(vx, vy, draggedCargo, col);
      }

      if (draggedCarrierSlot >= 0 && draggedCarrierUnit >= 0) {
        if (vy >= 170 || vx < 120 || vx > 205) {
          _selectedCarrierSlot = draggedCarrierSlot;
          tryUnloadCargoFromCarrier(col, draggedCarrierUnit,
                                    draggedCarrierSlot);
          return ScreenResult::Continue;
        }
      }

      const BuildingLayout layout = getColonyBuildingLayout(_colonyIndex, col);

      if (draggedCitizen >= 0 &&
          draggedCitizen < static_cast<int>(col.population)) {
        return handleCitizenDrop(vx, vy, draggedCitizen, col, layout);
      } else if (draggedOutsideUnit >= 0) {
        return handleOutsideUnitDrop(vx, vy, draggedOutsideUnit, col, layout);
      }
    }
  } else {
    return handleClickWithoutDrag(draggedCitizen, draggedOutsideUnit,
                                  draggedCargo, draggedCarrierSlot,
                                  draggedCarrierUnit);
  }

  return ScreenResult::Continue;
}

ScreenResult ColonyScreen::handleEvent(const SDL_Event &event) {
  if (_pendingPopScreen) {
    _pendingPopScreen = false;
    return ScreenResult::PopScreen;
  }

  if (_activeDialog) {
    if (event.type == SDL_MOUSEBUTTONUP && _ignoreDialogMouseUp) {
      _ignoreDialogMouseUp = false;
      return ScreenResult::Continue;
    }
    _ignoreDialogMouseUp = false;

    auto activeDlg = _activeDialog;
    const uint64_t openToken = _activeDialogToken;
    auto onDismiss = [this, openToken]() {
      if (_activeDialogToken == openToken) {
        closeActiveDialog();
      }
    };
    auto onActivated = [this, openToken](int /*optionIndex*/) {
      if (_activeDialog && _activeDialogToken == openToken &&
          !_activeDialog->shouldKeepOpen()) {
        closeActiveDialog();
      }
    };
    handleModalDialog(event, *activeDlg, onDismiss, onActivated);
    if (_pendingPopScreen) {
      _pendingPopScreen = false;
      return ScreenResult::PopScreen;
    }
    return ScreenResult::Continue;
  }

  if (event.type == SDL_KEYDOWN) {
    return handleKeyDown(event.key);
  }

  if (event.type == SDL_MOUSEBUTTONDOWN) {
    const float sx = getScaleX();
    const float sy = getScaleY();
    if (sx <= 0.0f || sy <= 0.0f)
      return ScreenResult::Continue;

    const int vx = static_cast<int>(event.button.x / sx);
    const int vy = static_cast<int>(event.button.y / sy);
    _mouseX = vx;
    _mouseY = vy;
    return handleMouseDown(vx, vy, event.button.button);
  }

  if (event.type == SDL_MOUSEMOTION) {
    const float sx = getScaleX();
    const float sy = getScaleY();
    if (sx > 0.0f && sy > 0.0f) {
      const int vx = static_cast<int>(event.motion.x / sx);
      const int vy = static_cast<int>(event.motion.y / sy);
      _mouseX = vx;
      _mouseY = vy;
      if (_isDragging) {
        _dragCurrentX = vx;
        _dragCurrentY = vy;
      }
    }
    return ScreenResult::Continue;
  }

  if (event.type == SDL_MOUSEBUTTONUP) {
    const float sx = getScaleX();
    const float sy = getScaleY();
    if (sx > 0.0f && sy > 0.0f) {
      const int vx = static_cast<int>(event.button.x / sx);
      const int vy = static_cast<int>(event.button.y / sy);
      _mouseX = vx;
      _mouseY = vy;
      if (_isDragging && event.button.button == SDL_BUTTON_LEFT) {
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

        return handleMouseDrop(vx, vy, draggedCitizen, draggedOutsideUnit,
                               draggedCargo, draggedCarrierSlot,
                               draggedCarrierUnit);
      }
    }
    return ScreenResult::Continue;
  }

  return ScreenResult::Continue;
}

void ColonyScreen::render(SDL_Renderer *renderer) {
  Screen::render(renderer);
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
    return;
  }

  const auto &colony = _gameState->getColonies()[_colonyIndex];
  const float scaleX = getScaleX();
  const float scaleY = getScaleY();

  Colony colonyModel(const_cast<Colonize::ColonyData &>(colony), *_gameState,
                     _gameData.get());

  _topBarWidget.render(renderer, colony, scaleX, scaleY);
  _lotWidget.render(renderer, colony, colonyModel, scaleX, scaleY);
  _surroundingsWidget.render(renderer, colony, colonyModel, scaleX, scaleY);
  _middleSectionWidget.render(renderer, colony, colonyModel, scaleX, scaleY);
  _warehouseWidget.render(renderer, colony, scaleX, scaleY);
  renderDividers(renderer, scaleX, scaleY);

  if (!_isDragging && !_activeDialog) {
    renderHoverHint(renderer, colony, scaleX, scaleY);
  } else if (_isDragging) {
    int spriteIdx = -1;
    if (_draggedCitizenIndex >= 0 &&
        _draggedCitizenIndex < static_cast<int>(colony.population)) {
      spriteIdx =
          getCitizenSpriteIndex(colony.profession[_draggedCitizenIndex]);
    } else if (_draggedOutsideUnitIndex >= 0 && _gameState &&
               _draggedOutsideUnitIndex <
                   static_cast<int>(_gameState->getUnits().size())) {
      const auto &u = _gameState->getUnits()[_draggedOutsideUnitIndex];
      spriteIdx = EntityRenderer::getUnitSpriteIndex(u);
    } else if (_draggedCargoBin >= 0 && _draggedCargoBin < 16) {
      spriteIdx = 22 + _draggedCargoBin;
    } else if (_draggedCarrierSlot >= 0 && _draggedCarrierUnitIdx >= 0 &&
               _gameState) {
      const auto *carrier = _gameState->getUnit(_draggedCarrierUnitIdx);
      if (carrier && _draggedCarrierSlot >= 0 &&
          _draggedCarrierSlot < carrier->getActiveCommodityHoldCount() &&
          carrier->cargoHold[_draggedCarrierSlot] > 0) {
        int cType = carrier->getCargoItem(_draggedCarrierSlot);
        int qty = carrier->cargoHold[_draggedCarrierSlot];
        spriteIdx = (qty >= 100) ? (22 + cType) : (38 + cType);
      }
    }
    if (spriteIdx >= 0) {
      drawSpriteShadow(renderer, "ICONS.SS", spriteIdx, _dragCurrentX - 4,
                       _dragCurrentY - 8, 2, scaleX, scaleY);
    }
  }

  renderModalDialog(renderer, _activeDialog.get());
}

void ColonyScreen::renderTopBar(SDL_Renderer *renderer,
                                const Colonize::ColonyData &colony,
                                float scaleX, float scaleY) {
  _topBarWidget.render(renderer, colony, scaleX, scaleY);
}

void ColonyScreen::renderSettlementLot(SDL_Renderer *renderer,
                                       const Colonize::ColonyData &colony,
                                       const Colony &colonyModel, float scaleX,
                                       float scaleY) {
  _lotWidget.render(renderer, colony, colonyModel, scaleX, scaleY);
}

void ColonyScreen::renderSurroundingLandsMiniMap(
    SDL_Renderer *renderer, const Colonize::ColonyData &colony,
    const Colony &colonyModel, float scaleX, float scaleY) {
  _surroundingsWidget.render(renderer, colony, colonyModel, scaleX, scaleY);
}

void ColonyScreen::renderMiddleSection(SDL_Renderer *renderer,
                                       const Colonize::ColonyData &colony,
                                       const Colony &colonyModel, float scaleX,
                                       float scaleY) {
  _middleSectionWidget.render(renderer, colony, colonyModel, scaleX, scaleY);
}

void ColonyScreen::renderWarehouseBar(SDL_Renderer *renderer,
                                      const Colonize::ColonyData &colony,
                                      float scaleX, float scaleY) {
  _warehouseWidget.render(renderer, colony, scaleX, scaleY);
}

void ColonyScreen::renderDividers(SDL_Renderer *renderer, float scaleX,
                                  float scaleY) {
  const SDL_Color black = getColor(PaletteIndex::Black);
  const int thickX = std::max(1, static_cast<int>(std::lround(scaleX)));
  const int thickY = std::max(1, static_cast<int>(std::lround(scaleY)));
  const int screenW = static_cast<int>(std::lround(320.0f * scaleX));

  // 1. Horizontal bar below top bar (y = 7)
  SDL_Rect topDiv{0, static_cast<int>(std::lround(7.0f * scaleY)), screenW,
                  thickY};
  Viceroy::drawFilledRect(renderer, black, topDiv);

  // 2. Vertical bar separating settlement section (x=0..199) and right section
  // (x=200..320)
  SDL_Rect vDiv{static_cast<int>(std::lround(199.0f * scaleX)),
                static_cast<int>(std::lround(7.0f * scaleY)), thickX,
                static_cast<int>(std::lround(121.0f * scaleY))};
  Viceroy::drawFilledRect(renderer, black, vDiv);

  // 3. Horizontal bar separating upper sections and lower section (y = 128)
  SDL_Rect midDiv{0, static_cast<int>(std::lround(128.0f * scaleY)), screenW,
                  thickY};
  Viceroy::drawFilledRect(renderer, black, midDiv);
}

ColonyScreen::HoverHint
ColonyScreen::getHoverHintAt(int vx, int vy,
                             const Colonize::ColonyData &colony) const {
  if (_isDragging || _activeDialog || !_gameState || vx < 0 || vy < 0) {
    return {};
  }

  const Colonize::GameData *gd =
      _gameData ? _gameData.get() : _gameState->getGameData();

  // 1. Settlement lot buildings (vx in 0..198, vy in 8..127)
  if (vx < 199 && vy >= 8 && vy < 128) {
    const BuildingLayout layout = getColonyBuildingLayout(_colonyIndex, colony);
    auto tierIdx = [](int base, uint8_t flags, int maxTier) -> int {
      const int t = (flags >= 4) ? 2 : ((flags >= 2) ? 1 : 0);
      return base + std::min(t, maxTier);
    };
    auto inRect = [vx, vy](const BuildingPos &pos, int w, int h) -> bool {
      return vx >= pos.x && vx < pos.x + w && vy >= pos.y && vy < pos.y + h;
    };
    auto makeBldgHint = [&](int projectIdx, const BuildingPos &pos, int w,
                            int h) -> HoverHint {
      std::string name = Colony::getProjectName(projectIdx, gd);
      if (name.empty() || name == "Nothing") {
        return {};
      }
      return HoverHint{std::move(name), SDL_Rect{pos.x, pos.y, w, h}};
    };

    if (colony.buildings.townHall > 0 && inRect(layout.townHall, 53, 37)) {
      return makeBldgHint(9, layout.townHall, 53, 37);
    }
    if (colony.buildings.weaversHouse > 0 &&
        inRect(layout.weaversHouse, 23, 27)) {
      return makeBldgHint(tierIdx(21, colony.buildings.weaversHouse, 2),
                          layout.weaversHouse, 23, 27);
    }
    if (colony.buildings.tobacconistsHouse > 0 &&
        inRect(layout.tobacconistsHouse, 23, 27)) {
      return makeBldgHint(tierIdx(24, colony.buildings.tobacconistsHouse, 2),
                          layout.tobacconistsHouse, 23, 27);
    }
    if (colony.buildings.rumDistillersHouse > 0 &&
        inRect(layout.rumDistillersHouse, 23, 27)) {
      return makeBldgHint(tierIdx(27, colony.buildings.rumDistillersHouse, 2),
                          layout.rumDistillersHouse, 23, 27);
    }
    if (colony.buildings.furTradersHouse > 0 &&
        inRect(layout.furTradersHouse, 23, 27)) {
      return makeBldgHint(tierIdx(32, colony.buildings.furTradersHouse, 2),
                          layout.furTradersHouse, 23, 27);
    }
    if (colony.buildings.carpentersShop > 0 &&
        inRect(layout.carpentersShop, 44, 22)) {
      return makeBldgHint(tierIdx(35, colony.buildings.carpentersShop, 1),
                          layout.carpentersShop, 44, 22);
    }
    if (colony.buildings.blacksmithsHouse > 0 &&
        inRect(layout.blacksmithsHouse, 23, 27)) {
      return makeBldgHint(tierIdx(39, colony.buildings.blacksmithsHouse, 2),
                          layout.blacksmithsHouse, 23, 27);
    }
    if (colony.buildings.church > 0 && inRect(layout.church, 53, 37)) {
      return makeBldgHint(tierIdx(37, colony.buildings.church, 1),
                          layout.church, 53, 37);
    }
    if (colony.buildings.schoolhouse > 0 && inRect(layout.schoolhouse, 44, 22)) {
      return makeBldgHint(tierIdx(12, colony.buildings.schoolhouse, 2),
                          layout.schoolhouse, 44, 22);
    }
    if (colony.buildings.armory > 0 && inRect(layout.armory, 44, 22)) {
      return makeBldgHint(tierIdx(3, colony.buildings.armory, 2), layout.armory,
                          44, 22);
    }
    if (colony.buildings.customHouse > 0 && inRect(layout.customHouse, 23, 27)) {
      return makeBldgHint(18, layout.customHouse, 23, 27);
    }
    if (colony.buildings.printingPress > 0 &&
        inRect(layout.printingPress, 23, 27)) {
      return makeBldgHint((colony.buildings.printingPress >= 2) ? 20 : 19,
                          layout.printingPress, 23, 27);
    }

    const int effectiveWarehouseLevel =
        std::max<int>(colony.warehouseLevel,
                      Colony::getBuildingTier(colony.buildings.warehouse));
    if (effectiveWarehouseLevel > 0 || colony.buildings.stables > 0) {
      const BuildingPos wsPos =
          (effectiveWarehouseLevel > 0) ? layout.warehouse : layout.stables;
      if (inRect(wsPos, 44, 22)) {
        const std::string warehouseName =
            (effectiveWarehouseLevel > 0)
                ? Colony::getProjectName((effectiveWarehouseLevel >= 2) ? 16 : 15,
                                         gd)
                : "";
        const std::string stablesName =
            (colony.buildings.stables > 0) ? Colony::getProjectName(17, gd)
                                           : "";
        std::string combined;
        if (!warehouseName.empty() && !stablesName.empty()) {
          combined = warehouseName + " / " + stablesName;
        } else {
          combined = !warehouseName.empty() ? warehouseName : stablesName;
        }
        if (!combined.empty()) {
          return HoverHint{std::move(combined),
                           SDL_Rect{wsPos.x, wsPos.y, 44, 22}};
        }
      }
    }

    if (colony.buildings.stockade > 0 && inRect(layout.fortification, 73, 18)) {
      const int fortTier = std::clamp(
          Colony::getBuildingTier(colony.buildings.stockade) - 1, 0, 2);
      return makeBldgHint(fortTier, layout.fortification, 73, 18);
    }
    if (colony.buildings.docks > 0 && inRect(layout.docks, 75, 48)) {
      return makeBldgHint(tierIdx(6, colony.buildings.docks, 2), layout.docks,
                          75, 48);
    }
  }

  // 2. 3x3 Surroundings mini-map tiles (vx in 224..295, vy in 32..103)
  if (vx >= 224 && vx < 296 && vy >= 32 && vy < 104) {
    const int colCell = (vx - 224) / 24;
    const int rowCell = (vy - 32) / 24;
    const int tx = static_cast<int>(colony.x) + colCell - 1;
    const int ty = static_cast<int>(colony.y) + rowCell - 1;
    if (tx >= 0 && tx < _gameState->getMapWidth() && ty >= 0 &&
        ty < _gameState->getMapHeight()) {
      std::string terrainName =
          SidePanelWidget::getTerrainTypeName(tx, ty, *_gameState, gd);
      if (!terrainName.empty()) {
        return HoverHint{
            std::move(terrainName),
            SDL_Rect{224 + colCell * 24, 32 + rowCell * 24, 24, 24}};
      }
    }
  }

  // 3. Warehouse cargo bins (vx in 0..303, vy in 179..199)
  if (vx < 304 && vy >= 179 && vy <= 199 && gd) {
    const int bin = std::clamp(vx / 19, 0, 15);
    if (bin < static_cast<int>(gd->getCargos().size())) {
      const std::string &cargoName = gd->getCargos()[static_cast<size_t>(bin)].name;
      if (!cargoName.empty()) {
        return HoverHint{cargoName, SDL_Rect{bin * 19, 179, 19, 20}};
      }
    }
  }

  return {};
}

void ColonyScreen::renderHoverHint(SDL_Renderer *renderer,
                                   const Colonize::ColonyData &colony,
                                   float scaleX, float scaleY) {
  const HoverHint hint = getHoverHintAt(_mouseX, _mouseY, colony);
  if (!hint.valid()) {
    return;
  }

  const int textW = measureText(hint.text, FontType::Tiny);
  const int textH = getLineHeight(FontType::Tiny);
  if (textW <= 0 || textH <= 0) {
    return;
  }

  constexpr int kPadX = 2;
  constexpr int kPadY = 1;
  const int boxW = textW + 2 * kPadX;
  const int boxH = textH + 2 * kPadY;
  const int boxX = std::clamp(hint.targetRect.x + hint.targetRect.w / 2 - boxW / 2,
                              1, std::max(1, 319 - boxW));
  const int boxY = std::max(8, hint.targetRect.y - boxH);

  SDL_Rect bgRect{static_cast<int>(std::lround(boxX * scaleX)),
                  static_cast<int>(std::lround(boxY * scaleY)),
                  std::max(1, static_cast<int>(std::lround(boxW * scaleX))),
                  std::max(1, static_cast<int>(std::lround(boxH * scaleY)))};
  Viceroy::drawFilledRect(renderer, getColor(PaletteIndex::Black), bgRect);
  drawTextVirtual(renderer, hint.text, boxX + kPadX, boxY + kPadY,
                  getColor(PaletteIndex::White), FontType::Tiny,
                  TextAlign::Left);
}

std::string ColonyScreen::getBuildingName(uint8_t buildingId) const {
  if (buildingId == 255)
    return "Nothing";
  const Colonize::GameData *gd =
      _gameData ? _gameData.get()
                : (_gameState ? _gameState->getGameData() : nullptr);
  return Colony::getProjectName(buildingId, gd);
}

std::string ColonyScreen::getProfessionName(uint8_t professionId) const {
  const Colonize::GameData *gd =
      _gameData ? _gameData.get()
                : (_gameState ? _gameState->getGameData() : nullptr);
  if (gd) {
    const auto *prof = gd->getProfessionByIndex(professionId);
    if (prof && !prof->name.empty()) {
      return prof->name;
    }
  }
  if (professionId == 19 || professionId == 28)
    return "Free Colonist";
  return "Colonist (" + std::to_string(professionId) + ")";
}

std::string ColonyScreen::getOccupationName(uint8_t occupationId) const {
  const Colonize::GameData *gd =
      _gameData ? _gameData.get()
                : (_gameState ? _gameState->getGameData() : nullptr);
  if (gd) {
    const auto *prof = gd->getProfessionByIndex(occupationId);
    if (prof && !prof->name.empty()) {
      return prof->name;
    }
  }
  if (occupationId == 19)
    return "Colonist";
  return "Labor (" + std::to_string(occupationId) + ")";
}

std::string ColonyScreen::getTerrainName(uint8_t terrainByte) const {
  uint8_t base = terrainByte & 0x0F;
  const Colonize::GameData *gd =
      _gameData ? _gameData.get()
                : (_gameState ? _gameState->getGameData() : nullptr);
  if (gd) {
    if (base < 8 && base < gd->getUnforestedTerrain().size()) {
      return gd->getUnforestedTerrain()[base].name;
    }
    if (base >= 8 && static_cast<size_t>(base - 8) < gd->getOtherTerrain().size()) {
      return gd->getOtherTerrain()[base - 8].name;
    }
  }
  return "Land";
}

void ColonyScreen::promptClearSpecialtyDialog(int citizenIndex) {
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size()))
    return;
  auto &col = _gameState->getColonies()[_colonyIndex];
  if (!Colony::canClearSpecialty(col, citizenIndex))
    return;

  auto dlg = getDialogManager() ? getDialogManager()->createDialog("LOBOTOMIZE")
                                : nullptr;
  if (dlg) {
    std::string profName = getProfessionName(col.profession[citizenIndex]);
    dlg->setPlaceholder("%STRING0", profName);
    dlg->setOptionActivatedCallback([this, citizenIndex](Dialog & /*dialog*/,
                                                         int optionIndex) {
      if (optionIndex == 0) { // Yes
        if (_gameState && _colonyIndex >= 0 &&
            _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
          auto &colony = _gameState->getColonies()[_colonyIndex];
          Colony::clearSpecialty(colony, citizenIndex);
        }
      }
      closeActiveDialog();
    });
    setActiveDialog(std::move(dlg));
  }
}

void ColonyScreen::openConstructionDialog(int page) {
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size()))
    return;
  auto &col = _gameState->getColonies()[_colonyIndex];

  auto projects = Colony::getAvailableConstructionProjects(col, *_gameState,
                                                           _gameData.get());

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
    for (char &c : pName) {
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
  size_t endIdx = (needsPagination && page == 0)
                      ? std::min(allProjects.size(), kMaxProjectsPerPage)
                      : allProjects.size();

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
      opt.rightText = getLabel("MISC", 189, "(F1 for Help)");
      opt.rightTextColor = getColor(PaletteIndex::GoldEmphasis);
      spec.options.push_back(opt);
      dispOptions.push_back({-1, true, false});
    } else {
      DialogSpec::Option opt;
      opt.text = "(Previous)";
      opt.rightText = getLabel("MISC", 189, "(F1 for Help)");
      opt.rightTextColor = getColor(PaletteIndex::GoldEmphasis);
      spec.options.push_back(opt);
      dispOptions.push_back({-1, false, true});
    }
  } else {
    // Footer with (F1 for Help) on right
    DialogSpec::Option opt;
    opt.text = "";
    opt.rightText = getLabel("MISC", 189, "(F1 for Help)");
    opt.rightTextColor = getColor(PaletteIndex::GoldEmphasis);
    opt.enabled = false;
    spec.options.push_back(opt);
    dispOptions.push_back({-1, false, false});
  }

  spec.defaultOption = defaultIdx + 1;

  auto dlg = std::make_shared<Dialog>(spec);
  dlg->useSmallFont(true);
  dlg->setSelectedIndex(defaultIdx);

  dlg->setOptionActivatedCallback([this, dispOptions, page](Dialog & /*d*/,
                                                            int optionIndex) {
    if (optionIndex < 0 ||
        optionIndex >= static_cast<int>(dispOptions.size())) {
      return;
    }
    const auto &opt = dispOptions[optionIndex];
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

    if (!_gameState || _colonyIndex < 0 ||
        _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
      return;
    }
    auto &colony = _gameState->getColonies()[_colonyIndex];
    colony.buildingInProduction = static_cast<uint8_t>(opt.projectIndex);
    Colony::setFlashChangeButton(colony, false);
  });

  setActiveDialog(std::move(dlg));
}

void ColonyScreen::promptRushBuyDialog() {
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size()))
    return;
  auto &col = _gameState->getColonies()[_colonyIndex];
  if (col.buildingInProduction == 255)
    return;

  int cost = Colony::calculateRushBuyCost(col, _gameState, _gameData.get());
  if (cost <= 0)
    return;

  int humanNation = _gameState->getHumanPlayerIndex();
  if (humanNation < 0 || humanNation >= Colonize::NUM_NATIONS) {
    humanNation = col.nation;
  }
  uint32_t treasury =
      _gameState->getGold(static_cast<Colonize::Nation>(humanNation));
  std::string projName =
      Colony::getProjectName(col.buildingInProduction, _gameData.get());

  auto populatePlaceholders = [&](Dialog *dlg) {
    if (!dlg)
      return;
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
    auto dlg = getDialogManager() ? getDialogManager()->createDialog("BUYME0")
                                  : nullptr;
    if (dlg) {
      populatePlaceholders(dlg.get());
      dlg->setOptionActivatedCallback(
          [this](Dialog & /*dialog*/, int /*optionIndex*/) {
            closeActiveDialog();
          });
      setActiveDialog(std::move(dlg));
    }
  } else {
    auto dlg = getDialogManager() ? getDialogManager()->createDialog("BUYME1")
                                  : nullptr;
    if (dlg) {
      populatePlaceholders(dlg.get());
      dlg->setSelectedIndex(1);
      dlg->setOptionActivatedCallback([this](Dialog & /*dialog*/,
                                             int optionIndex) {
        if (optionIndex == 1) { // Complete it.
          if (_gameState && _colonyIndex >= 0 &&
              _colonyIndex <
                  static_cast<int>(_gameState->getColonies().size())) {
            auto &colony = _gameState->getColonies()[_colonyIndex];
            Colony::rushBuyConstruction(colony, *_gameState, _gameData.get());
          }
        }
        closeActiveDialog();
      });
      setActiveDialog(std::move(dlg));
    }
  }
}

bool ColonyScreen::isBarrierAt(int vx, int vy,
                               const BuildingLayout &layout) const {
  return (vx >= layout.fortification.x && vx < layout.fortification.x + 73 &&
          vy >= layout.fortification.y && vy < layout.fortification.y + 18);
}

void ColonyScreen::handleWarehouseBinCitizenInteraction(int bin,
                                                        int citizenIdx) {
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size()))
    return;
  auto &col = _gameState->getColonies()[_colonyIndex];
  if (citizenIdx < 0 || citizenIdx >= static_cast<int>(col.population))
    return;

  const bool allowAbandonFortified =
      _gameState->isAbandonFortifiedColonyAllowed();
  if (bin == 15 &&
      Colony::canArmSoldier(col, citizenIdx, allowAbandonFortified)) {
    if (!Colony::armSoldier(col, *_gameState, citizenIdx)) {
      promptTooManyUnitsDialog();
      return;
    }
    playSound(Colonize::SoundId::WeaponReload);
    _activeUnitType = ActiveUnitType::MilitaryUnit;
    auto mil = getColonyMilitaryUnitIndices(col);
    _selectedMilitaryUnitIndex =
        mil.empty() ? 0 : static_cast<int>(mil.size() - 1);
  } else if (bin == 14 &&
             Colony::canEquipPioneer(col, citizenIdx, 100,
                                     allowAbandonFortified)) {
    if (!Colony::equipPioneer(col, *_gameState, citizenIdx)) {
      promptTooManyUnitsDialog();
      return;
    }
    _activeUnitType = ActiveUnitType::MilitaryUnit;
    auto mil = getColonyMilitaryUnitIndices(col);
    _selectedMilitaryUnitIndex =
        mil.empty() ? 0 : static_cast<int>(mil.size() - 1);
  }
}

void ColonyScreen::handleMoveColonistToBarrier(int citizenIdx) {
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size()))
    return;
  auto &col = _gameState->getColonies()[_colonyIndex];
  if (citizenIdx < 0 || citizenIdx >= static_cast<int>(col.population))
    return;

  // Check stockade / fort / fortress restriction: cannot reduce population
  // below 3
  if (!Colony::canRemoveColonistToBarrier(col, _gameState->isAbandonFortifiedColonyAllowed())) {
    promptKeepStockadeDialog();
    return;
  }

  openBarrierProfessionDialog(citizenIdx);
}

void ColonyScreen::openBarrierProfessionDialog(int citizenIndex) {
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
    return;
  }
  auto &colony = _gameState->getColonies()[_colonyIndex];
  if (citizenIndex < 0 || citizenIndex >= static_cast<int>(colony.population)) {
    return;
  }

  uint8_t currentProf = colony.profession[citizenIndex];
  uint8_t currentOcc = colony.occupation[citizenIndex];

  std::string expertTitle = "Free Colonists";
  std::string currentOccName = "Colonist";
  if (_gameData) {
    int profLookup = (currentProf == 28) ? 19 : currentProf;
    if (const auto *pInfo = _gameData->getProfessionByIndex(profLookup)) {
      if (!pInfo->expertTitle.empty()) {
        expertTitle = pInfo->expertTitle;
      }
    }
    if (const auto *occInfo = _gameData->getProfessionByIndex(currentOcc)) {
      if (!occInfo->name.empty()) {
        currentOccName = occInfo->name;
      }
    }
  }

  std::string titlePrefix = getLabel("CTITLE", 8, "Select a Profession for");
  if (!titlePrefix.empty() && titlePrefix.back() != ' ') {
    titlePrefix += " ";
  }
  std::string dialogTitle =
      titlePrefix + expertTitle + " (" + currentOccName + "):";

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
  std::string missionaryName = "Missionary";

  std::string toolsName = "Tools";
  std::string musketsName = "Muskets";
  std::string horsesName = "Horses";

  if (_gameData) {
    if (const auto *p19 = _gameData->getProfessionByIndex(19))
      colonistName = p19->name;
    if (const auto *p20 = _gameData->getProfessionByIndex(20))
      pioneerName = p20->name;
    if (const auto *p21 = _gameData->getProfessionByIndex(21))
      soldierName = p21->name;
    if (const auto *p22 = _gameData->getProfessionByIndex(22))
      scoutName = p22->name;
    if (const auto *p23 = _gameData->getProfessionByIndex(23))
      dragoonName = p23->name;
    if (const auto *p24 = _gameData->getProfessionByIndex(24))
      missionaryName = p24->name;

    if (const auto *cTools = _gameData->getCargoByIndex(
            static_cast<int>(Colonize::CargoType::Tools)))
      toolsName = cTools->name;
    if (const auto *cMuskets = _gameData->getCargoByIndex(
            static_cast<int>(Colonize::CargoType::Muskets)))
      musketsName = cMuskets->name;
    if (const auto *cHorses = _gameData->getCargoByIndex(
            static_cast<int>(Colonize::CargoType::Horses)))
      horsesName = cHorses->name;
  }

  const int16_t stockTools =
      colony.stock[static_cast<int>(Colonize::CargoType::Tools)];
  const int16_t stockMuskets =
      colony.stock[static_cast<int>(Colonize::CargoType::Muskets)];
  const int16_t stockHorses =
      colony.stock[static_cast<int>(Colonize::CargoType::Horses)];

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
      opt.rightText =
          "(" + std::to_string(pioneerTools) + " " + toolsName + ")";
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

  // Optional Option 6: Missionary (only shown when Church/Cathedral is built and not Convert)
  const bool showMissionary =
      (colony.buildings.church >= 1 &&
       currentProf != static_cast<uint8_t>(Colonize::Profession::IndianConvert));
  if (showMissionary) {
    DialogSpec::Option opt;
    opt.text = missionaryName;
    opt.enabled = true;
    spec.options.push_back(opt);
  }

  // (More) Option cycling back to in-colony profession selection
  const int moreOptionIndex = static_cast<int>(spec.options.size());
  {
    DialogSpec::Option opt;
    opt.text = getLabel("CTITLE", 6, "(More)");
    opt.rightText = getLabel("MISC", 189, "(F1 for Help)");
    opt.rightTextColor = getColor(PaletteIndex::GoldEmphasis);
    opt.enabled = true;
    spec.options.push_back(opt);
  }

  spec.defaultOption =
      1; // 1-indexed: Option 0 selected by default (stay in colony)

  auto dlg = std::make_unique<Dialog>(spec);
  dlg->useSmallFont(true);
  dlg->setSelectedIndex(0);

  dlg->setOptionActivatedCallback([this, citizenIndex, pioneerTools,
                                   showMissionary, moreOptionIndex](
                                      Dialog & /*d*/, int optionIndex) {
    if (!_gameState || _colonyIndex < 0 ||
        _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
      closeActiveDialog();
      return;
    }
    auto &col = _gameState->getColonies()[_colonyIndex];
    if (citizenIndex < 0 || citizenIndex >= static_cast<int>(col.population)) {
      closeActiveDialog();
      return;
    }

    if (optionIndex == moreOptionIndex) {
      openSelectProfessionDialog(citizenIndex, 0);
      return;
    }

    if (optionIndex == 0) {
      // Stay at current assignment in colony
      closeActiveDialog();
      return;
    }

    if (!Colony::canRemoveColonistToBarrier(col, _gameState->isAbandonFortifiedColonyAllowed())) {
      promptKeepStockadeDialog();
      return;
    }

    if (col.population == 1) {
      if (!_gameState->canCreateUnit()) {
        closeActiveDialog();
        promptTooManyUnitsDialog();
        return;
      }
      promptAbandonColonyDialog(citizenIndex, optionIndex, pioneerTools);
      return;
    }

    bool spawned = false;
    if (optionIndex == 1) {
      spawned = Colony::removeColonistToMap(col, *_gameState, citizenIndex);
    } else if (optionIndex == 2) {
      spawned = Colony::equipPioneer(col, *_gameState, citizenIndex, pioneerTools);
    } else if (optionIndex == 3) {
      spawned = Colony::armSoldier(col, *_gameState, citizenIndex);
      if (spawned) playSound(Colonize::SoundId::WeaponReload);
    } else if (optionIndex == 4) {
      spawned = Colony::equipScout(col, *_gameState, citizenIndex);
      if (spawned) playSound(Colonize::SoundId::CavalryGallop);
    } else if (optionIndex == 5) {
      spawned = Colony::armDragoon(col, *_gameState, citizenIndex);
      if (spawned) playSound(Colonize::SoundId::CavalryGallop);
    } else if (showMissionary && optionIndex == 6) {
      spawned = Colony::blessMissionary(col, *_gameState, citizenIndex);
    }
    if (!spawned && !_gameState->canCreateUnit()) {
      closeActiveDialog();
      promptTooManyUnitsDialog();
      return;
    }

    auto outsideUnits = getColonyMilitaryUnitIndices(col);
    _activeUnitType = ActiveUnitType::MilitaryUnit;
    _selectedMilitaryUnitIndex =
        outsideUnits.empty() ? 0 : static_cast<int>(outsideUnits.size() - 1);
    _focusTarget = FocusTarget::SettlementSentry;
    _activeViewMode = 1;
    if (_selectedCitizenIndex >= col.population) {
      _selectedCitizenIndex = std::max(0, static_cast<int>(col.population) - 1);
    }

    closeActiveDialog();
  });

  setActiveDialog(std::move(dlg));
}

std::string ColonyScreen::getOutsideUnitRoleName(uint8_t unitType) const {
  const Colonize::GameData *gd =
      _gameData ? _gameData.get()
                : (_gameState ? _gameState->getGameData() : nullptr);
  if (!gd) {
    return "Colonist";
  }
  switch (static_cast<Colonize::UnitType>(unitType)) {
  case Colonize::UnitType::Colonist:
    if (const auto *p = gd->getProfessionByIndex(19))
      return p->name;
    return "Colonist";
  case Colonize::UnitType::Pioneer:
    if (const auto *p = gd->getProfessionByIndex(20))
      return p->name;
    return "Pioneer";
  case Colonize::UnitType::Soldier:
    if (const auto *p = gd->getProfessionByIndex(21))
      return p->name;
    return "Soldier";
  case Colonize::UnitType::Scout:
    if (const auto *p = gd->getProfessionByIndex(22))
      return p->name;
    return "Scout";
  case Colonize::UnitType::Dragoon:
    if (const auto *p = gd->getProfessionByIndex(23))
      return p->name;
    return "Dragoon";
  case Colonize::UnitType::Missionary:
    if (const auto *p = gd->getProfessionByIndex(24))
      return p->name;
    return "Missionary";
  default:
    if (const auto *uInfo = gd->getUnitByIndex(unitType)) {
      if (!uInfo->name.empty()) {
        return uInfo->name;
      }
    }
    return "Colonist";
  }
}

void ColonyScreen::openOutsideUnitProfessionDialog(int unitIndex) {
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
    return;
  }
  const auto &colony = _gameState->getColonies()[_colonyIndex];
  const auto *u = _gameState->getUnit(unitIndex);
  if (!u || u->type == 0xFF || !isBarrierSentryEligible(u->type)) {
    return;
  }

  const Colonize::GameData *gd =
      _gameData ? _gameData.get() : _gameState->getGameData();

  std::string expertTitle = "Free Colonists";
  std::string currentRoleName = getOutsideUnitRoleName(u->type);
  std::string colonistName = "Colonist";
  std::string pioneerName = "Pioneer";
  std::string soldierName = "Soldier";
  std::string scoutName = "Scout";
  std::string dragoonName = "Dragoon";
  std::string missionaryName = "Missionary";
  std::string toolsName = "Tools";
  std::string musketsName = "Muskets";
  std::string horsesName = "Horses";
  std::string churchName = getBuildingName(37);
  if (churchName.empty() || churchName == "Nothing") {
    churchName = "Church";
  }

  if (gd) {
    if (const auto *p19 = gd->getProfessionByIndex(19))
      colonistName = p19->name;
    if (const auto *p20 = gd->getProfessionByIndex(20))
      pioneerName = p20->name;
    if (const auto *p21 = gd->getProfessionByIndex(21))
      soldierName = p21->name;
    if (const auto *p22 = gd->getProfessionByIndex(22))
      scoutName = p22->name;
    if (const auto *p23 = gd->getProfessionByIndex(23))
      dragoonName = p23->name;
    if (const auto *p24 = gd->getProfessionByIndex(24))
      missionaryName = p24->name;

    if (const auto *cTools =
            gd->getCargoByIndex(static_cast<int>(Colonize::CargoType::Tools)))
      toolsName = cTools->name;
    if (const auto *cMuskets =
            gd->getCargoByIndex(static_cast<int>(Colonize::CargoType::Muskets)))
      musketsName = cMuskets->name;
    if (const auto *cHorses =
            gd->getCargoByIndex(static_cast<int>(Colonize::CargoType::Horses)))
      horsesName = cHorses->name;

    int profLookup = (u->profession == 28 || u->profession == 255) ? 19 : u->profession;
    if (const auto *pInfo = gd->getProfessionByIndex(profLookup)) {
      if (!pInfo->expertTitle.empty()) {
        expertTitle = pInfo->expertTitle;
      }
    }
  }

  std::string titlePrefix = getLabel("CTITLE", 8, "Select a Profession for");
  if (!titlePrefix.empty() && titlePrefix.back() != ' ') {
    titlePrefix += " ";
  }
  std::string dialogTitle =
      titlePrefix + expertTitle + " (" + currentRoleName + "):";

  DialogSpec spec;
  spec.name = "SELECT_OUTSIDE_PROFESSION";
  spec.lines.push_back(dialogTitle);
  spec.smallFont = true;
  spec.width = 194;

  const auto held = Colony::getUnitHeldEquipment(*u);
  const int availTools =
      colony.stock[static_cast<int>(Colonize::CargoType::Tools)] + held.tools;
  const int pioneerTools = std::min(100, (availTools / 20) * 20);

  // Option 0: Colonist
  {
    DialogSpec::Option opt;
    opt.text = colonistName;
    opt.enabled = Colony::canChangeOutsideUnitProfession(
        colony, *_gameState, unitIndex, Colonize::UnitType::Colonist);
    spec.options.push_back(opt);
  }

  // Option 1: Pioneer
  {
    DialogSpec::Option opt;
    opt.text = pioneerName;
    if (pioneerTools >= 20) {
      opt.rightText =
          "(" + std::to_string(pioneerTools) + " " + toolsName + ")";
    } else {
      opt.rightText = "(100 " + toolsName + ")";
    }
    opt.enabled = Colony::canChangeOutsideUnitProfession(
        colony, *_gameState, unitIndex, Colonize::UnitType::Pioneer);
    spec.options.push_back(opt);
  }

  // Option 2: Soldier
  {
    DialogSpec::Option opt;
    opt.text = soldierName;
    opt.rightText = "(50 " + musketsName + ")";
    opt.enabled = Colony::canChangeOutsideUnitProfession(
        colony, *_gameState, unitIndex, Colonize::UnitType::Soldier);
    spec.options.push_back(opt);
  }

  // Option 3: Scout
  {
    DialogSpec::Option opt;
    opt.text = scoutName;
    opt.rightText = "(50 " + horsesName + ")";
    opt.enabled = Colony::canChangeOutsideUnitProfession(
        colony, *_gameState, unitIndex, Colonize::UnitType::Scout);
    spec.options.push_back(opt);
  }

  // Option 4: Dragoon
  {
    DialogSpec::Option opt;
    opt.text = dragoonName;
    opt.rightText = "(50 " + musketsName + ") (50 " + horsesName + ")";
    opt.enabled = Colony::canChangeOutsideUnitProfession(
        colony, *_gameState, unitIndex, Colonize::UnitType::Dragoon);
    spec.options.push_back(opt);
  }

  // Option 5: Missionary (requires Church or Cathedral)
  {
    DialogSpec::Option opt;
    opt.text = missionaryName;
    if (colony.buildings.church < 1 &&
        static_cast<Colonize::UnitType>(u->type) !=
            Colonize::UnitType::Missionary) {
      opt.rightText = "(" + churchName + ")";
    }
    opt.enabled = Colony::canChangeOutsideUnitProfession(
        colony, *_gameState, unitIndex, Colonize::UnitType::Missionary);
    spec.options.push_back(opt);
  }

  // Option 6: (More) switches to in-colony profession selection
  {
    DialogSpec::Option opt;
    opt.text = getLabel("CTITLE", 6, "(More)");
    opt.rightText = getLabel("MISC", 189, "(F1 for Help)");
    opt.rightTextColor = getColor(PaletteIndex::GoldEmphasis);
    opt.enabled = Colony::canAddUnitToColony(colony, unitIndex, *_gameState);
    spec.options.push_back(opt);
  }

  int defaultIdx = 0;
  switch (static_cast<Colonize::UnitType>(u->type)) {
  case Colonize::UnitType::Pioneer:
    defaultIdx = 1;
    break;
  case Colonize::UnitType::Soldier:
  case Colonize::UnitType::ContinentalArmy:
  case Colonize::UnitType::ToryRegular:
    defaultIdx = 2;
    break;
  case Colonize::UnitType::Scout:
    defaultIdx = 3;
    break;
  case Colonize::UnitType::Dragoon:
  case Colonize::UnitType::ContinentalCavalry:
  case Colonize::UnitType::ToryCavalry:
    defaultIdx = 4;
    break;
  case Colonize::UnitType::Missionary:
    defaultIdx = 5;
    break;
  case Colonize::UnitType::Colonist:
  default:
    defaultIdx = 0;
    break;
  }

  spec.defaultOption = defaultIdx + 1;

  auto dlg = std::make_unique<Dialog>(spec);
  dlg->useSmallFont(true);
  dlg->setSelectedIndex(defaultIdx);

  dlg->setOptionActivatedCallback([this, unitIndex, pioneerTools](
                                      Dialog & /*d*/, int optionIndex) {
    if (!_gameState || _colonyIndex < 0 ||
        _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
      closeActiveDialog();
      return;
    }
    if (optionIndex == 6) {
      openSelectProfessionDialogForOutsideUnit(unitIndex, 0);
      return;
    }
    auto &col = _gameState->getColonies()[_colonyIndex];
    static constexpr Colonize::UnitType kTargetTypes[] = {
        Colonize::UnitType::Colonist, Colonize::UnitType::Pioneer,
        Colonize::UnitType::Soldier,  Colonize::UnitType::Scout,
        Colonize::UnitType::Dragoon,  Colonize::UnitType::Missionary,
    };
    if (optionIndex >= 0 && optionIndex < 6) {
      Colony::changeOutsideUnitProfession(col, *_gameState, unitIndex,
                                          kTargetTypes[optionIndex],
                                          pioneerTools);
      auto outsideUnits = getColonyMilitaryUnitIndices(col);
      _activeUnitType = ActiveUnitType::MilitaryUnit;
      _focusTarget = FocusTarget::SettlementSentry;
      _activeViewMode = 1;
      for (size_t i = 0; i < outsideUnits.size(); ++i) {
        if (outsideUnits[i] == unitIndex) {
          _selectedMilitaryUnitIndex = static_cast<int>(i);
          break;
        }
      }
    }
    closeActiveDialog();
  });

  setActiveDialog(std::move(dlg));
}

void ColonyScreen::promptAbandonColonyDialog(int citizenIdx, int optionIndex,
                                             int pioneerTools) {
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size()))
    return;
  const auto &col = _gameState->getColonies()[_colonyIndex];

  auto dlg = getDialogManager() ? getDialogManager()->createDialog("ABANDON")
                                : nullptr;
  if (dlg) {
    dlg->setPortraitAsset("MSS5.SS");
    dlg->setPlaceholder("%STRING0", std::string(col.name));
    dlg->setOptionActivatedCallback([this, citizenIdx, optionIndex,
                                     pioneerTools](Dialog & /*dialog*/,
                                                   int opt) {
      if (opt == 0) { // Yes, it is God's will.
        if (_gameState && _colonyIndex >= 0 &&
            _colonyIndex < static_cast<int>(_gameState->getColonies().size())) {
          auto &col = _gameState->getColonies()[_colonyIndex];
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
          } else if (optionIndex == 6) {
            Colony::blessMissionary(col, *_gameState, citizenIdx);
          } else {
            Colony::abandonColony(_colonyIndex, *_gameState, citizenIdx);
          }
          if (_colonyIndex <
                  static_cast<int>(_gameState->getColonies().size()) &&
              _gameState->getColonies()[_colonyIndex].population == 0) {
            TradeRouteSystem::onColonyRemoved(*_gameState, _colonyIndex);
            _gameState->removeColony(_colonyIndex);
          }
          _pendingPopScreen = true;
        }
      }
      closeActiveDialog();
    });
    setActiveDialog(std::move(dlg));
  }
}

void ColonyScreen::promptKeepStockadeDialog() {
  auto dlg = getDialogManager()
                 ? getDialogManager()->createDialog("KEEPSTOCKADE")
                 : nullptr;
  if (dlg) {
    dlg->setOptionActivatedCallback(
        [this](Dialog & /*dialog*/, int /*optionIndex*/) {
          closeActiveDialog();
        });
    setActiveDialog(std::move(dlg));
  }
}

void ColonyScreen::promptTooManyUnitsDialog() {
  if (!getDialogManager())
    return;
  auto dlg = getDialogManager()->createDialog("TOOMANYUNITS");
  if (dlg) {
    dlg->setOptionActivatedCallback(
        [this](Dialog & /*dialog*/, int /*optionIndex*/) {
          closeActiveDialog();
        });
    setActiveDialog(std::move(dlg));
  }
}

bool ColonyScreen::checkAndPromptIndianLandDialog(int offsetIdx,
                                                  int draggedCitizen,
                                                  int draggedOutsideUnit) {
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
    return false;
  }
  auto &col = _gameState->getColonies()[_colonyIndex];
  int dx = 0, dy = 0;
  Colony::getOffsetFromTileIndex(offsetIdx, dx, dy);
  int tx = col.x + dx;
  int ty = col.y + dy;
  if (!_gameState || tx < 0 || tx >= _gameState->getMapWidth() || ty < 0 ||
      ty >= _gameState->getMapHeight()) {
    return false;
  }

  int tribeIndex =
      NativeSystem::getIndianLandClaimTribe(*_gameState, col, tx, ty);
  bool isIndianLand = (tribeIndex >= 0);
  if (!isIndianLand && _gameState->getTribes().empty()) {
    const uint8_t l1 = _gameState->getTile(1, tx, ty).full;
    const uint8_t l2 = _gameState->getTile(2, tx, ty).full;
    const int owner = (l2 >> 4) & 0x0F;
    if ((l1 & 0x10) == 0 && owner >= 4 && owner <= 11) {
      isIndianLand = true;
      tribeIndex = owner - 4;
    }
  }

  // Founding Father exemption: Peter Minuit (Father 2) or Paul Revere (Father
  // 12)
  const bool hasExemption =
      (_gameState->hasFoundingFather(col.nation,
                                     Colonize::FoundingFatherId::PeterMinuit) ||
       _gameState->hasFoundingFather(col.nation,
                                     Colonize::FoundingFatherId::PaulRevere));

  if (!isIndianLand || hasExemption) {
    return false;
  }

  std::string tribeName = "Indian";
  if (getGameData() && tribeIndex >= 0 &&
      tribeIndex < static_cast<int>(getGameData()->getTribes().size())) {
    tribeName = getGameData()->getTribes()[tribeIndex].singularName;
  }

  int aggr = 0;
  if (tribeIndex >= 0 && tribeIndex < 8) {
    const auto *rel = _gameState->getIndianRelations(tribeIndex);
    if (rel) {
      aggr = rel->aggr[col.nation].aggr;
    }
  }

  int compensation = 100 + aggr;
  if (compensation < 50)
    compensation = 50;

  int alarmLevel = std::clamp(aggr / 25, 0, 3);
  std::string portraitAsset = "IND" +
                              std::to_string(std::clamp(tribeIndex, 0, 7)) +
                              "A" + std::to_string(alarmLevel) + ".SS";

  auto dlg = getDialogManager() ? getDialogManager()->createDialog("INDIANLAND")
                                : nullptr;
  if (!dlg)
    return false;

  dlg->setPortraitAsset(portraitAsset);
  dlg->setPlaceholder("%STRING0", tribeName);
  dlg->setPlaceholder("%NUMBER1", std::to_string(compensation));

  dlg->setOptionActivatedCallback([this, offsetIdx, draggedCitizen,
                                   draggedOutsideUnit, tx, ty, tribeIndex,
                                   portraitAsset,
                                   compensation](Dialog &, int optionIndex) {
    auto &colonies = _gameState->getColonies();
    if (_colonyIndex < 0 || _colonyIndex >= static_cast<int>(colonies.size())) {
      closeActiveDialog();
      return;
    }
    auto &colony = colonies[_colonyIndex];
    auto colonyNation = static_cast<Colonize::Nation>(colony.nation);

    if (optionIndex == 0) {
      // First choice: cancel drag-drop, colonist stays where they were
      closeActiveDialog();
    } else if (optionIndex == 1) {
      // Second choice: offer compensation
      uint32_t gold = _gameState->getGold(colonyNation);
      if (gold >= static_cast<uint32_t>(compensation)) {
        _gameState->setGold(colonyNation, gold - compensation);

        // Clear Indian claim in layer 2, mark European-claimed in layer 1
        // (0x10), and assign to colony nation
        auto t2 = _gameState->getTile(2, tx, ty);
        t2.full = (t2.full & 0x0F) | (static_cast<uint8_t>(colony.nation) << 4);
        _gameState->setTile(2, tx, ty, t2);
        auto t1 = _gameState->getTile(1, tx, ty);
        t1.full |= 0x10;
        _gameState->setTile(1, tx, ty, t1);

        if (draggedCitizen >= 0 &&
            draggedCitizen < static_cast<int>(colony.population)) {
          Colony colonyModel(colony, *_gameState, _gameData.get());
          if (!colonyModel.isTileWorked(offsetIdx) ||
              colonyModel.getWorkerCitizenIndex(offsetIdx) != draggedCitizen) {
            Colony::assignToTile(colony, offsetIdx, draggedCitizen, *_gameState,
                                 _gameData.get());
            _focusTarget = FocusTarget::MiniMapTile;
            _selectedCitizenIndex = draggedCitizen;
          }
        } else if (draggedOutsideUnit >= 0) {
          if (Colony::canAddUnitToColony(colony, draggedOutsideUnit,
                                         *_gameState)) {
            int newIdx = Colony::addUnitToColony(colony, *_gameState,
                                                 draggedOutsideUnit);
            if (newIdx >= 0) {
              onGlobalUnitRemoved(draggedOutsideUnit);
              Colony::assignToTile(colony, offsetIdx, newIdx, *_gameState,
                                   _gameData.get());
              _activeUnitType = ActiveUnitType::Citizen;
              _selectedCitizenIndex = newIdx;
              _focusTarget = FocusTarget::MiniMapTile;
            }
          }
        }

        // Show follow-up @INDIANBRIBE Indian message box
        auto bribeDlg = getDialogManager()
                            ? getDialogManager()->createDialog("INDIANBRIBE")
                            : nullptr;
        if (bribeDlg) {
          bribeDlg->setPortraitAsset(portraitAsset);
          bribeDlg->setOptionActivatedCallback(
              [this](Dialog &, int) { closeActiveDialog(); });
          setActiveDialog(std::move(bribeDlg));
        }
      } else {
        // Not enough treasury -> @NOTENOUGH treasury advisor message box
        auto notEnoughDlg = getDialogManager()
                                ? getDialogManager()->createDialog("NOTENOUGH")
                                : nullptr;
        if (notEnoughDlg) {
          notEnoughDlg->setPortraitAsset("MSS2.SS");
          notEnoughDlg->setPlaceholder("%NUMBER0", std::to_string(gold));
          notEnoughDlg->setOptionActivatedCallback(
              [this](Dialog &, int) { closeActiveDialog(); });
          setActiveDialog(std::move(notEnoughDlg));
        }
      }
    } else if (optionIndex == 2) {
      // Third choice: OUR land now! Clear claim, set Layer 1 |= 0x10, move
      // colonist, increase tribe alarm
      auto t2 = _gameState->getTile(2, tx, ty);
      t2.full = (t2.full & 0x0F) | (static_cast<uint8_t>(colony.nation) << 4);
      _gameState->setTile(2, tx, ty, t2);
      auto t1 = _gameState->getTile(1, tx, ty);
      t1.full |= 0x10;
      _gameState->setTile(1, tx, ty, t1);

      if (draggedCitizen >= 0 &&
          draggedCitizen < static_cast<int>(colony.population)) {
        Colony colonyModel(colony, *_gameState, _gameData.get());
        if (!colonyModel.isTileWorked(offsetIdx) ||
            colonyModel.getWorkerCitizenIndex(offsetIdx) != draggedCitizen) {
          Colony::assignToTile(colony, offsetIdx, draggedCitizen, *_gameState,
                               _gameData.get());
          _focusTarget = FocusTarget::MiniMapTile;
          _selectedCitizenIndex = draggedCitizen;
        }
      } else if (draggedOutsideUnit >= 0) {
        if (Colony::canAddUnitToColony(colony, draggedOutsideUnit,
                                       *_gameState)) {
          int newIdx =
              Colony::addUnitToColony(colony, *_gameState, draggedOutsideUnit);
          if (newIdx >= 0) {
            onGlobalUnitRemoved(draggedOutsideUnit);
            Colony::assignToTile(colony, offsetIdx, newIdx, *_gameState,
                                 _gameData.get());
            _activeUnitType = ActiveUnitType::Citizen;
            _selectedCitizenIndex = newIdx;
            _focusTarget = FocusTarget::MiniMapTile;
          }
        }
      }

      if (tribeIndex >= 0 && tribeIndex < 8) {
        auto *rel = _gameState->getIndianRelations(tribeIndex);
        if (rel) {
          int curAggr = rel->aggr[colony.nation].aggr;
          rel->aggr[colony.nation].aggr =
              static_cast<uint8_t>(std::min(100, curAggr + 20));
        }
      }

      closeActiveDialog();
    }
  });

  setActiveDialog(std::move(dlg));
  return true;
}

void ColonyScreen::openSelectProfessionDialog(int citizenIndex, int page) {
  openInColonyProfessionDialog(citizenIndex, -1, page);
}

void ColonyScreen::openSelectProfessionDialogForOutsideUnit(int unitIndex,
                                                            int page) {
  openInColonyProfessionDialog(-1, unitIndex, page);
}

void ColonyScreen::openInColonyProfessionDialog(int citizenIndex,
                                                int outsideUnitIndex,
                                                int page) {
  if (!_gameState || _colonyIndex < 0 ||
      _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
    return;
  }
  auto &colony = _gameState->getColonies()[_colonyIndex];
  const bool isOutsideUnit = (outsideUnitIndex >= 0);

  uint8_t currentProf = 19;
  uint8_t currentOcc = 19;
  std::string currentOccName = "Colonist";

  if (isOutsideUnit) {
    const auto *u = _gameState->getUnit(outsideUnitIndex);
    if (!u || u->type == 0xFF || !isBarrierSentryEligible(u->type) ||
        !Colony::canAddUnitToColony(colony, outsideUnitIndex, *_gameState)) {
      return;
    }
    currentProf = (u->profession == 28 || u->profession == 255) ? 19
                                                                : u->profession;
    currentOccName = getOutsideUnitRoleName(u->type);
  } else {
    if (citizenIndex < 0 ||
        citizenIndex >= static_cast<int>(colony.population)) {
      return;
    }
    currentProf = colony.profession[citizenIndex];
    currentOcc = colony.occupation[citizenIndex];
  }

  const Colonize::GameData *gd =
      _gameData ? _gameData.get() : _gameState->getGameData();

  std::string expertTitle = "Free Colonists";
  if (gd) {
    int profLookup = (currentProf == 28 || currentProf == 255) ? 19 : currentProf;
    if (const auto *pInfo = gd->getProfessionByIndex(profLookup)) {
      if (!pInfo->expertTitle.empty()) {
        expertTitle = pInfo->expertTitle;
      }
    }
    if (!isOutsideUnit) {
      if (const auto *occInfo = gd->getProfessionByIndex(currentOcc)) {
        if (!occInfo->name.empty()) {
          currentOccName = occInfo->name;
        }
      }
    }
  }

  std::string titlePrefix = getLabel("CTITLE", 8, "Select a Profession for");
  if (!titlePrefix.empty() && titlePrefix.back() != ' ') {
    titlePrefix += " ";
  }
  std::string dialogTitle =
      titlePrefix + expertTitle + " (" + currentOccName + "):";

  DialogSpec spec;
  spec.name = "SELECT_PROFESSION";
  spec.lines.push_back(dialogTitle);
  spec.smallFont = true; // Use small font (FONTTINY.FF)
  spec.width = 194;

  // Check if citizen is working an outdoor tile currently
  int currentWorkedTile = -1;
  if (!isOutsideUnit) {
    for (int t = 0; t < 8; ++t) {
      if (colony.tiles[t] == citizenIndex) {
        currentWorkedTile = t;
        break;
      }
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
    if (gd) {
      if (const auto *pInfo = gd->getProfessionByIndex(job)) {
        jobName = pInfo->name;
      }
      Colonize::CargoType cType = Colony::getCargoForJob(job);
      if (job == 8) {
        cargoName = getLabel("LABELS", 0, "Fish");
      } else if (const auto *cInfo =
                     gd->getCargoByIndex(static_cast<int>(cType))) {
        cargoName = cInfo->name;
      }
    }
    if (jobName.empty()) {
      jobName = "Profession " + std::to_string(job);
    }

    int currentYield = 0;
    if (currentWorkedTile >= 0) {
      currentYield = Colony::calculatePotentialWorkedTileYield(
                         colony, currentWorkedTile, job, currentProf,
                         *_gameState, gd)
                         .count;
    }
    int maxYield = 0;
    for (int t = 0; t < 8; ++t) {
      int ty = Colony::calculatePotentialWorkedTileYield(
                   colony, t, job, currentProf, *_gameState, gd)
                   .count;
      maxYield = std::max(maxYield, ty);
    }

    std::string right = std::to_string(currentYield) + "/" +
                        std::to_string(maxYield) + " " + cargoName;
    allJobs.push_back({job, jobName, right});
  }

  // 2. Indoor jobs (built buildings only)
  struct IndoorDef {
    uint8_t occupation;
    int cargoIndex;
    bool isBuilt;
  };
  IndoorDef indoorDefs[] = {{9, 9, colony.buildings.rumDistillersHouse > 0},
                            {10, 10, colony.buildings.tobacconistsHouse > 0},
                            {11, 11, colony.buildings.weaversHouse > 0},
                            {12, 12, colony.buildings.furTradersHouse > 0},
                            {13, 16, colony.buildings.carpentersShop > 0},
                            {14, 14, colony.buildings.blacksmithsHouse > 0},
                            {15, 15, colony.buildings.armory > 0},
                            {16, 17, colony.buildings.church > 0},
                            {17, 18, colony.buildings.townHall > 0},
                            {18, -1, colony.buildings.schoolhouse > 0}};

  for (const auto &ind : indoorDefs) {
    if (!ind.isBuilt)
      continue;
    std::string jobName;
    std::string cargoName;
    if (gd) {
      if (const auto *pInfo = gd->getProfessionByIndex(ind.occupation)) {
        jobName = pInfo->name;
      }
      if (ind.cargoIndex >= 0) {
        if (const auto *cInfo = gd->getCargoByIndex(ind.cargoIndex)) {
          cargoName = cInfo->name;
        }
      }
    }
    std::string right;
    if (ind.occupation == 18) {
      right = "";
    } else {
      int prod = Colony::calculateIndoorWorkerProduction(
          colony, ind.occupation, currentProf, *_gameState, gd);
      right = std::to_string(prod) + " " + cargoName;
    }
    allJobs.push_back({ind.occupation, jobName, right});
  }

  constexpr size_t kMaxJobsPerPage = 16;
  const size_t startIdx =
      static_cast<size_t>(std::max(0, page)) * kMaxJobsPerPage;
  const size_t endIdx = std::min(allJobs.size(), startIdx + kMaxJobsPerPage);
  const bool hasNextInColonyPage = (endIdx < allJobs.size());

  struct DisplayedOption {
    uint8_t occupation;
    bool isMore = false;
  };
  std::vector<DisplayedOption> dispOptions;

  int defaultIdx = 0;
  const uint8_t matchTarget = isOutsideUnit ? currentProf : currentOcc;
  for (size_t i = startIdx; i < endIdx; ++i) {
    DialogSpec::Option opt;
    opt.text = allJobs[i].name;
    opt.rightText = allJobs[i].rightText;
    spec.options.push_back(opt);
    dispOptions.push_back({allJobs[i].occupation, false});

    if (allJobs[i].occupation == matchTarget) {
      defaultIdx = static_cast<int>(dispOptions.size() - 1);
    }
  }

  // Always include (More) to continue to next page or cycle to outside professions
  {
    DialogSpec::Option opt;
    opt.text = getLabel("CTITLE", 6, "(More)");
    opt.rightText = getLabel("MISC", 189, "(F1 for Help)");
    opt.rightTextColor = getColor(PaletteIndex::GoldEmphasis);
    opt.enabled = true;
    spec.options.push_back(opt);
    dispOptions.push_back({255, true});
  }

  spec.defaultOption = defaultIdx + 1;

  auto dlg = std::make_shared<Dialog>(spec);
  dlg->useSmallFont(true);
  dlg->setSelectedIndex(defaultIdx);

  dlg->setOptionActivatedCallback([this, citizenIndex, outsideUnitIndex,
                                   dispOptions, page, hasNextInColonyPage](
                                      Dialog & /*d*/, int optionIndex) {
    if (optionIndex < 0 ||
        optionIndex >= static_cast<int>(dispOptions.size())) {
      return;
    }
    const auto &opt = dispOptions[optionIndex];
    if (opt.isMore) {
      if (hasNextInColonyPage) {
        openInColonyProfessionDialog(citizenIndex, outsideUnitIndex, page + 1);
      } else if (outsideUnitIndex >= 0) {
        openOutsideUnitProfessionDialog(outsideUnitIndex);
      } else {
        openBarrierProfessionDialog(citizenIndex);
      }
      return;
    }

    if (!_gameState || _colonyIndex < 0 ||
        _colonyIndex >= static_cast<int>(_gameState->getColonies().size())) {
      closeActiveDialog();
      return;
    }
    auto &colony = _gameState->getColonies()[_colonyIndex];
    const Colonize::GameData *gdLocal =
        _gameData ? _gameData.get() : _gameState->getGameData();
    uint8_t selectedJob = opt.occupation;

    auto findBestUnworkedTile = [&](uint8_t jobForYield, uint8_t workerProf,
                                    bool waterOnly) -> int {
      int bestTile = -1;
      int bestYield = -1;
      const bool hasExemption =
          (_gameState->hasFoundingFather(
               colony.nation, Colonize::FoundingFatherId::PeterMinuit) ||
           _gameState->hasFoundingFather(
               colony.nation, Colonize::FoundingFatherId::PaulRevere));
      for (int t = 0; t < 8; ++t) {
        if (colony.tiles[t] != -1) {
          continue;
        }
        int tdx = 0, tdy = 0;
        Colony::getOffsetFromTileIndex(t, tdx, tdy);
        int tx = colony.x + tdx;
        int ty = colony.y + tdy;
        if (tx < 0 || tx >= _gameState->getMapWidth() ||
            ty < 0 || ty >= _gameState->getMapHeight()) {
          continue;
        }
        if (waterOnly) {
          uint8_t tl0 = _gameState->getTile(0, tx, ty).full;
          if ((tl0 & Colonize::TerrainFeature::Sea) !=
              Colonize::TerrainFeature::Sea) {
            continue;
          }
        }
        if (!hasExemption) {
          const uint8_t l2 = _gameState->getTile(2, tx, ty).full;
          const int owner = (l2 >> 4) & 0x0F;
          if (owner >= 4 && owner <= 11) {
            continue;
          }
        }
        int yCount = Colony::calculatePotentialWorkedTileYield(
                         colony, t, jobForYield, workerProf, *_gameState,
                         gdLocal)
                         .count;
        if (yCount > bestYield) {
          bestYield = yCount;
          bestTile = t;
        }
      }
      return bestTile;
    };

    if (outsideUnitIndex >= 0) {
      const auto *u = _gameState->getUnit(outsideUnitIndex);
      if (!u || !Colony::canAddUnitToColony(colony, outsideUnitIndex,
                                            *_gameState)) {
        closeActiveDialog();
        return;
      }
      uint8_t unitProf =
          (u->profession == 28 || u->profession == 255) ? 19 : u->profession;
      if (selectedJob <= 8) {
        int chosenTile = (selectedJob == 8)
                             ? findBestUnworkedTile(8, unitProf, true)
                             : findBestUnworkedTile(selectedJob, unitProf, false);
        if (chosenTile < 0 && selectedJob == 8) {
          chosenTile = findBestUnworkedTile(8, unitProf, false);
        }
        if (chosenTile < 0) {
          closeActiveDialog();
          return;
        }
        int newIdx =
            Colony::addUnitToColony(colony, *_gameState, outsideUnitIndex);
        if (newIdx < 0) {
          closeActiveDialog();
          return;
        }
        onGlobalUnitRemoved(outsideUnitIndex);
        Colony::assignToTile(colony, chosenTile, newIdx, *_gameState, gdLocal);
        int cIdxDx = 0, cIdxDy = 0;
        Colony::getOffsetFromTileIndex(chosenTile, cIdxDx, cIdxDy);
        const int ctx = static_cast<int>(colony.x) + cIdxDx;
        const int cty = static_cast<int>(colony.y) + cIdxDy;
        const uint8_t cl0 = (ctx >= 0 && ctx < _gameState->getMapWidth() &&
                             cty >= 0 && cty < _gameState->getMapHeight())
                                ? _gameState->getTile(0, ctx, cty).full
                                : 0;
        if (Colonize::isWaterTile(cl0)) {
          colony.occupation[newIdx] = 8;
        } else {
          colony.occupation[newIdx] = (selectedJob == 8) ? 0 : selectedJob;
        }
        _selectedCitizenIndex = newIdx;
        _focusTarget = FocusTarget::MiniMapTile;
      } else if (Colony::canAssignToBuilding(colony, selectedJob)) {
        int newIdx =
            Colony::addUnitToColony(colony, *_gameState, outsideUnitIndex);
        if (newIdx < 0) {
          closeActiveDialog();
          return;
        }
        onGlobalUnitRemoved(outsideUnitIndex);
        Colony::assignToBuilding(colony, newIdx, selectedJob);
        _selectedCitizenIndex = newIdx;
        _focusTarget = FocusTarget::SettlementBuilding;
      } else {
        closeActiveDialog();
        return;
      }
      _activeUnitType = ActiveUnitType::Citizen;
      closeActiveDialog();
      return;
    }

    if (citizenIndex < 0 ||
        citizenIndex >= static_cast<int>(colony.population)) {
      closeActiveDialog();
      return;
    }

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
        const int tx = static_cast<int>(colony.x) + dx;
        const int ty = static_cast<int>(colony.y) + dy;
        const uint8_t l0 = (_gameState && tx >= 0 && tx < _gameState->getMapWidth() &&
                            ty >= 0 && ty < _gameState->getMapHeight())
                               ? _gameState->getTile(0, tx, ty).full
                               : 0;
        const bool isWater = Colonize::isWaterTile(l0);
        if (isWater) {
          colony.occupation[citizenIndex] =
              8; // Colonist assigned to a sea/lake tile must be a fisherman
        } else if (selectedJob == 8) {
          int bestWaterTile = findBestUnworkedTile(
              8, colony.profession[citizenIndex], true);
          if (bestWaterTile >= 0) {
            Colony::assignToTile(colony, bestWaterTile, citizenIndex,
                                 *_gameState, gdLocal);
          }
        } else {
          colony.occupation[citizenIndex] = selectedJob;
        }
        _focusTarget = FocusTarget::MiniMapTile;
      } else {
        // Colonist moves to best unworked tile or first available unworked tile
        int bestTile = findBestUnworkedTile(
            selectedJob, colony.profession[citizenIndex], false);
        if (bestTile >= 0) {
          Colony::assignToTile(colony, bestTile, citizenIndex, *_gameState,
                               gdLocal);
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
    closeActiveDialog();
  });

  setActiveDialog(std::move(dlg));
}

} // namespace Viceroy
