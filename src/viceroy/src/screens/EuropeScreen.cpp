#include "screens/EuropeScreen.h"
#include "PaletteConstants.h"
#include "game/MovementSystem.h"
#include "game/TurnSystem.h"
#include "game/UnitActionSystem.h"
#include "managers/AssetManager.h"
#include "rendering/EntityRenderer.h"
#include "rendering/LabelManager.h"
#include <colonize/SpriteIndex.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <sstream>

namespace Viceroy {

namespace {

// Price floor and ceiling constants per CargoType
constexpr int kFloorPrices[16] = {1, 1, 1, 1, 1, 1, 1, 1,
                                  1, 2, 2, 2, 2, 1, 1, 2};
constexpr int kCeilingPrices[16] = {4,  12, 12, 12, 12, 10, 10, 24,
                                    10, 22, 22, 22, 22, 6,  12, 15};

} // namespace

EuropeScreen::EuropeScreen(GameState *gameState, std::function<void()> onClose)
    : _gameState(gameState), _onClose(std::move(onClose)) {}

EuropeScreen::~EuropeScreen() {
  if (_onClose)
    _onClose();
}

void EuropeScreen::onEnter() {
  if (!_gameState) {
    std::cerr << "EuropeScreen::onEnter: GameState is null!" << std::endl;
    return;
  }

  // Select the first docked ship if available, otherwise select first dock
  // immigrant
  auto docked = getDockedShipIndices();
  if (!docked.empty()) {
    _selectedShipIndex = docked.front();
    _selectedDockColonist = -1;
  } else {
    _selectedShipIndex = -1;
    auto colonists = getDockColonistIndices();
    if (!colonists.empty()) {
      _selectedDockColonist = colonists.front();
    } else {
      _selectedDockColonist = -1;
    }
  }

  _selectedCargoHold = 0;
  _selectedCargoBin = 0;
  _lastNetTransaction = 0;
}

const Colonize::GameData& EuropeScreen::resolveGameData() const {
    if (getGameData()) return *getGameData();
    if (_gameState && _gameState->getGameData()) return *_gameState->getGameData();
    static const Colonize::GameData fallbackData;
    return fallbackData;
}

std::vector<int> EuropeScreen::getDockedShipIndices() const {
  std::vector<int> res;
  if (!_gameState)
    return res;
  const int humanNation = _gameState->getHumanPlayerIndex();
  for (size_t i = 0; i < _gameState->getUnits().size(); ++i) {
    const auto &u = _gameState->getUnits()[i];
    if (u.type != 0xFF && u.owner == humanNation && u.isInEuropeOrTransit() &&
        u.getEuropeTransitState() == Colonize::EuropeTransitState::InPort &&
        MovementSystem::isNavalUnit(resolveGameData(), u.type)) {
      res.push_back(static_cast<int>(i));
    }
  }
  return res;
}

std::vector<int> EuropeScreen::getExpectedSoonShipIndices() const {
  std::vector<int> res;
  if (!_gameState)
    return res;
  const int humanNation = _gameState->getHumanPlayerIndex();
  for (size_t i = 0; i < _gameState->getUnits().size(); ++i) {
    const auto &u = _gameState->getUnits()[i];
    if (u.type != 0xFF && u.owner == humanNation && u.isInEuropeOrTransit() &&
        (u.getEuropeTransitState() ==
             Colonize::EuropeTransitState::ExpectedSoonInEurope ||
         u.getEuropeTransitState() ==
             Colonize::EuropeTransitState::BoundForEurope) &&
        MovementSystem::isNavalUnit(resolveGameData(), u.type)) {
      res.push_back(static_cast<int>(i));
    }
  }
  return res;
}

std::vector<int> EuropeScreen::getBoundForAmericaShipIndices() const {
  std::vector<int> res;
  if (!_gameState)
    return res;
  const int humanNation = _gameState->getHumanPlayerIndex();
  for (size_t i = 0; i < _gameState->getUnits().size(); ++i) {
    const auto &u = _gameState->getUnits()[i];
    if (u.type != 0xFF && u.owner == humanNation && u.isInEuropeOrTransit() &&
        (u.getEuropeTransitState() ==
             Colonize::EuropeTransitState::BoundForAmerica ||
         u.getEuropeTransitState() ==
             Colonize::EuropeTransitState::ExpectedSoonInAmerica) &&
        MovementSystem::isNavalUnit(resolveGameData(), u.type)) {
      res.push_back(static_cast<int>(i));
    }
  }
  return res;
}

std::vector<int> EuropeScreen::getDockColonistIndices() const {
  std::vector<int> res;
  if (!_gameState)
    return res;
  const int humanNation = _gameState->getHumanPlayerIndex();
  for (size_t i = 0; i < _gameState->getUnits().size(); ++i) {
    const auto &u = _gameState->getUnits()[i];
    if (u.type != 0xFF && u.owner == humanNation && u.isInEuropeOrTransit() &&
        u.getEuropeTransitState() == Colonize::EuropeTransitState::Docks &&
        !MovementSystem::isNavalUnit(resolveGameData(), u.type)) {
      res.push_back(static_cast<int>(i));
    }
  }
  return res;
}

void EuropeScreen::selectShip(int unitIndex) {
  _selectedShipIndex = unitIndex;
  _selectedCargoHold = 0;
}

int EuropeScreen::getBidPrice(Colonize::CargoType cargo) const {
  if (!_gameState)
    return 1;
  const auto nation = _gameState->getHumanNation();
  int price = _gameState->getEuroPrice(nation, cargo);
  return std::max(1, price - 1);
}

int EuropeScreen::getAskPrice(Colonize::CargoType cargo) const {
  if (!_gameState)
    return 2;
  const auto nation = _gameState->getHumanNation();
  int price = _gameState->getEuroPrice(nation, cargo);
  int burden = 0;
  if (getGameData()) {
    const auto *cargoInfo =
        getGameData()->getCargoByIndex(static_cast<int>(cargo));
    if (cargoInfo) {
      burden = cargoInfo->burden;
    }
  }
  return price + burden;
}

bool EuropeScreen::isBoycotted(Colonize::CargoType cargo) const {
  if (!_gameState)
    return false;
  const auto nation = _gameState->getHumanNation();
  // Jakob Fugger in Congress forgives all boycotts
  if (_gameState->hasFoundingFather(static_cast<uint8_t>(nation),
                                    Colonize::FoundingFatherId::JakobFugger)) {
    return false;
  }
  return _gameState->isCargoBoycotted(nation, cargo);
}

SDL_Rect EuropeScreen::getHoldRect(int slot) {
  return SDL_Rect{kHoldStartX + slot * kHoldSpacing, kHoldY, kHoldW, kHoldH};
}

SDL_Rect EuropeScreen::getCommodityBinRect(int binIndex) {
  return SDL_Rect{binIndex * kBinWidth, kWarehouseY, kBinWidth + 1, 21};
}

SDL_Rect EuropeScreen::getExitButtonRect() {
  return SDL_Rect{kExitButtonX, kWarehouseY + 1, 16, 20};
}

SDL_Rect EuropeScreen::getBoundForAmericaBoxRect() {
  return SDL_Rect{73, 118, 69, 60};
}

SDL_Rect EuropeScreen::getExpectedSoonBoxRect() {
  return SDL_Rect{2, 118, 69, 60};
}

SDL_Rect EuropeScreen::getHarborBoxRect() { return SDL_Rect{144, 118, 80, 60}; }

SDL_Rect EuropeScreen::getDocksRect() { return SDL_Rect{225, 120, 93, 58}; }

int EuropeScreen::findFirstEmptyHold(const Colonize::UnitData &ship) const {
  int maxHolds = 2;
  if (ship.type == static_cast<uint8_t>(Colonize::UnitType::Merchantman) ||
      ship.type == static_cast<uint8_t>(Colonize::UnitType::Frigate)) {
    maxHolds = 4;
  } else if (ship.type == static_cast<uint8_t>(Colonize::UnitType::Galleon) ||
             ship.type == static_cast<uint8_t>(Colonize::UnitType::ManOWar)) {
    maxHolds = 6;
  }

  for (int s = 0; s < maxHolds; ++s) {
    if (ship.cargoHold[s] == 0) {
      return s;
    }
  }
  return -1;
}

bool EuropeScreen::buyCommodity(int cargoIndex, int amount) {
  if (!_gameState || _selectedShipIndex < 0 || amount <= 0)
    return false;
  auto *ship = _gameState->getUnit(_selectedShipIndex);
  if (!ship)
    return false;

  auto cargo = static_cast<Colonize::CargoType>(cargoIndex);
  if (isBoycotted(cargo)) {
    openBoycottBackTaxesDialog(cargo);
    return false;
  }

  // Food cannot be bought/sold in Europe
  if (cargoIndex == 0)
    return false;

  int slot = findFirstEmptyHold(*ship);
  if (slot < 0)
    return false; // Ship full

  int ask = getAskPrice(cargo);
  int totalCost = amount * ask;
  const auto nation = _gameState->getHumanNation();
  uint32_t curGold = _gameState->getGold(nation);

  if (curGold < static_cast<uint32_t>(totalCost)) {
    // Buy only as much as affordable
    amount = curGold / ask;
    if (amount <= 0)
      return false;
    totalCost = amount * ask;
  }

  _gameState->setGold(nation, curGold - totalCost);
  ship->setCargoItem(slot, static_cast<uint8_t>(cargoIndex));
  ship->cargoHold[slot] = static_cast<uint8_t>(amount);
  ship->holdsOccupied =
      std::max<uint8_t>(ship->holdsOccupied, static_cast<uint8_t>(slot + 1));
  _selectedCargoHold = slot;
  _lastNetTransaction = -totalCost;

  // Track dynamic price drift (importing commodity increases price)
  int32_t tons = _gameState->getTradeTons(nation, cargo) - amount;
  _gameState->setTradeTons(nation, cargo, tons);

  // Dutch economy trait: threshold is doubled
  const bool isDutch = (nation == Colonize::Nation::Dutch);
  const int threshold = isDutch ? 400 : 200;

  if (-tons >= threshold) {
    uint8_t curPrice = _gameState->getEuroPrice(nation, cargo);
    if (curPrice < kCeilingPrices[cargoIndex]) {
      _gameState->setEuroPrice(nation, cargo, curPrice + 1);
      _gameState->setTradeTons(nation, cargo, 0);
    }
  }

  return true;
}

bool EuropeScreen::sellCommodity(int holdSlot, int amount) {
  if (!_gameState || _selectedShipIndex < 0 || holdSlot < 0 || holdSlot >= 6)
    return false;
  auto *ship = _gameState->getUnit(_selectedShipIndex);
  if (!ship || ship->cargoHold[holdSlot] == 0)
    return false;

  int cargoIdx = ship->getCargoItem(holdSlot);
  auto cargo = static_cast<Colonize::CargoType>(cargoIdx);
  if (isBoycotted(cargo)) {
    openBoycottBackTaxesDialog(cargo);
    return false;
  }

  int sellQty = std::min(amount, static_cast<int>(ship->cargoHold[holdSlot]));
  if (sellQty <= 0)
    return false;

  int bid = getBidPrice(cargo);
  int gross = sellQty * bid;
  const auto nation = _gameState->getHumanNation();
  int taxRate = _gameState->getTaxRate(nation);
  int tax = (gross * taxRate) / 100;
  int net = gross - tax;

  uint32_t curGold = _gameState->getGold(nation);
  _gameState->setGold(nation, curGold + net);

  ship->cargoHold[holdSlot] -= sellQty;
  if (ship->cargoHold[holdSlot] == 0) {
    ship->setCargoItem(holdSlot, 0);
  }
  _lastNetTransaction = net;

  // Track dynamic price drift (exporting commodity decreases price)
  int32_t tons = _gameState->getTradeTons(nation, cargo) + sellQty;
  _gameState->setTradeTons(nation, cargo, tons);

  const bool isDutch = (nation == Colonize::Nation::Dutch);
  const int threshold = isDutch ? 400 : 200;

  if (tons >= threshold) {
    uint8_t curPrice = _gameState->getEuroPrice(nation, cargo);
    if (curPrice > kFloorPrices[cargoIdx]) {
      _gameState->setEuroPrice(nation, cargo, curPrice - 1);
      _gameState->setTradeTons(nation, cargo, 0);
    }
  }

  return true;
}

void EuropeScreen::sellAllCargo() {
  if (!_gameState || _selectedShipIndex < 0)
    return;
  auto *ship = _gameState->getUnit(_selectedShipIndex);
  if (!ship)
    return;

  bool anySkippedBoycott = false;
  for (int s = 0; s < 6; ++s) {
    if (ship->cargoHold[s] > 0) {
      const auto cargo = static_cast<Colonize::CargoType>(ship->getCargoItem(s));
      if (isBoycotted(cargo)) {
        anySkippedBoycott = true;
        continue;
      }
      sellCommodity(s, ship->cargoHold[s]);
    }
  }
  if (getGameData()) {
    MovementSystem::recalculateHoldsOccupied(*_gameState, *getGameData(), _selectedShipIndex);
  }
  if (anySkippedBoycott && getDialogManager()) {
    auto dlg = getDialogManager()->createDialog("SOMEBOYCOTT");
    if (dlg) {
      dlg->setPortraitAsset("MSS2.SS");
      dlg->setOptionActivatedCallback([this](Dialog &, int) {
        _activeDialog.reset();
      });
      _activeDialog = std::move(dlg);
      _ignoreDialogMouseUp = true;
    }
  }
}

void EuropeScreen::loadFullCommodity(int cargoIndex) {
  buyCommodity(cargoIndex, 100);
}

ScreenResult EuropeScreen::handleEvent(const SDL_Event &event) {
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

    Dialog *currentDlg = _activeDialog.get();
    auto onDismiss = [this]() { _activeDialog.reset(); };
    auto onActivated = [this, currentDlg](int /*optionIndex*/) {
      if (_activeDialog && _activeDialog.get() == currentDlg &&
          !_activeDialog->shouldKeepOpen()) {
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
    return handleKeyDown(event.key);
  }

  if (event.type == SDL_MOUSEBUTTONDOWN) {
    const float sx = getScaleX();
    const float sy = getScaleY();
    if (sx <= 0.0f || sy <= 0.0f)
      return ScreenResult::Continue;

    const int vx = static_cast<int>(event.button.x / sx);
    const int vy = static_cast<int>(event.button.y / sy);
    return handleMouseDown(vx, vy, event.button.button);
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
        const int dist =
            std::abs(vx - _dragStartX) + std::abs(vy - _dragStartY);
        const auto dragSource = _dragSource;
        const int dragIndex = _dragSourceIndex;
        const bool wasActive = _selectedDockColonistWasActive;
        _selectedDockColonistWasActive = false;

        if (dragSource == EuropeDragSource::DockColonist && dist <= 2 &&
            (wasActive || event.button.clicks >= 2)) {
          _isDragging = false;
          _dragSource = EuropeDragSource::None;
          _dragSourceIndex = -1;
          openArmColonistDialog(dragIndex);
        } else if (dragSource == EuropeDragSource::DockedShip && dist <= 2 &&
                   event.button.clicks >= 2) {
          _isDragging = false;
          _dragSource = EuropeDragSource::None;
          _dragSourceIndex = -1;
          openShipOptionsDialog(dragIndex);
        } else {
          // Keep _dragSource / _dragSourceIndex intact during handleDrop!
          handleDrop(vx, vy);
          _isDragging = false;
          _dragSource = EuropeDragSource::None;
          _dragSourceIndex = -1;
        }
      } else {
        _isDragging = false;
        _dragSource = EuropeDragSource::None;
        _dragSourceIndex = -1;
      }
    }
    return ScreenResult::Continue;
  }

  return ScreenResult::Continue;
}

ScreenResult EuropeScreen::handleKeyDown(const SDL_KeyboardEvent &key) {
  switch (key.keysym.sym) {
  case SDLK_ESCAPE:
  case SDLK_e:
    _pendingPopScreen = true;
    return ScreenResult::PopScreen;

  case SDLK_r:
    openRecruitDialog();
    break;

  case SDLK_p:
    openPurchaseDialog();
    break;

  case SDLK_t:
    openTrainDialog();
    break;

  case SDLK_u:
    sellAllCargo();
    break;

  case SDLK_l:
  case SDLK_EQUALS:
    if ((key.keysym.mod & KMOD_SHIFT) != 0) {
      openBuyPartialDialog(_selectedCargoBin);
    } else {
      loadFullCommodity(_selectedCargoBin);
    }
    break;

  case SDLK_PLUS:
    openBuyPartialDialog(_selectedCargoBin);
    break;

  case SDLK_MINUS:
    if ((key.keysym.mod & KMOD_SHIFT) != 0) {
      openSellPartialDialog(_selectedCargoHold);
    } else {
      sellCommodity(_selectedCargoHold, 100);
    }
    break;

  case SDLK_UNDERSCORE:
    openSellPartialDialog(_selectedCargoHold);
    break;

  case SDLK_RETURN:
  case SDLK_KP_ENTER:
    if (_focusArea == EuropeFocusArea::DockColonist && _selectedDockColonist >= 0) {
      openArmColonistDialog(_selectedDockColonist);
    } else if (_selectedShipIndex >= 0) {
      openShipOptionsDialog(_selectedShipIndex);
    } else if (_selectedDockColonist >= 0) {
      openArmColonistDialog(_selectedDockColonist);
    }
    break;

  case SDLK_LEFT:
    if (_selectedCargoBin > 0)
      _selectedCargoBin--;
    break;

  case SDLK_RIGHT:
    if (_selectedCargoBin < 15)
      _selectedCargoBin++;
    break;

  default:
    break;
  }

  return ScreenResult::Continue;
}

ScreenResult EuropeScreen::handleMouseDown(int vx, int vy, uint8_t button) {
  if (button != SDL_BUTTON_LEFT)
    return ScreenResult::Continue;

  // 0. Action Buttons: Recruit, Purchase, Train (x: 281..317)
  if (vx >= 281 && vx <= 317) {
    if (vy >= 89 && vy <= 97) {
      openRecruitDialog();
      return ScreenResult::Continue;
    } else if (vy >= 100 && vy <= 108) {
      openPurchaseDialog();
      return ScreenResult::Continue;
    } else if (vy >= 111 && vy <= 119) {
      openTrainDialog();
      return ScreenResult::Continue;
    }
  }

  // 1. Exit Button check (x: 304..320, y: 180..200)
  SDL_Rect exitRect = getExitButtonRect();
  if (vx >= exitRect.x && vx < exitRect.x + exitRect.w && vy >= exitRect.y &&
      vy < exitRect.y + exitRect.h) {
    _pendingPopScreen = true;
    return ScreenResult::PopScreen;
  }

  // 2. Cargo Bins check (bottom bar: 0..303, y >= 179)
  if (vy >= kWarehouseY) {
    int bin = vx / kBinWidth;
    if (bin >= 0 && bin < 16) {
      _selectedCargoBin = bin;
      auto cargo = static_cast<Colonize::CargoType>(bin);
      if (isBoycotted(cargo)) {
        openBoycottBackTaxesDialog(cargo);
      } else {
        // Initiate drag from warehouse bin or buy directly
        _isDragging = true;
        _dragSource = EuropeDragSource::WarehouseBin;
        _dragSourceIndex = bin;
        _dragStartX = vx;
        _dragStartY = vy;
        _dragCurrentX = vx;
        _dragCurrentY = vy;
      }
      return ScreenResult::Continue;
    }
  }

  // 3. Cargo Holds check (selected docked ship)
  for (int s = 0; s < 6; ++s) {
    SDL_Rect r = getHoldRect(s);
    if (vx >= r.x && vx < r.x + r.w && vy >= r.y && vy < r.y + r.h) {
      _selectedCargoHold = s;
      if (_selectedShipIndex >= 0) {
        const auto *ship = _gameState->getUnit(_selectedShipIndex);
        if (ship && ship->cargoHold[s] > 0) {
          _isDragging = true;
          _dragSource = EuropeDragSource::ShipCargoHold;
          _dragSourceIndex = s;
          _dragStartX = vx;
          _dragStartY = vy;
          _dragCurrentX = vx;
          _dragCurrentY = vy;
        }
      }
      return ScreenResult::Continue;
    }
  }

    // 4. Harbor Basin (Docked Ships)
    SDL_Rect harborRect = getHarborBoxRect();
    if (vx >= harborRect.x && vx < harborRect.x + harborRect.w &&
        vy >= harborRect.y && vy < harborRect.y + harborRect.h) {
        auto docked = getDockedShipIndices();
        for (size_t i = 0; i < docked.size(); ++i) {
            int sx = 146 + static_cast<int>(i) * 34;
            if (vx >= sx - 1 && vx < sx + 17 && vy >= 145 && vy < 163) {
                _selectedShipIndex = docked[i];
                _focusArea = EuropeFocusArea::Ship;
                _selectedCargoHold = 0;
                _isDragging = true;
                _dragSource = EuropeDragSource::DockedShip;
                _dragSourceIndex = docked[i];
                _dragStartX = vx;
                _dragStartY = vy;
                _dragCurrentX = vx;
                _dragCurrentY = vy;
                return ScreenResult::Continue;
            }
        }
        if (!docked.empty()) {
            _selectedShipIndex = (_selectedShipIndex >= 0 && std::find(docked.begin(), docked.end(), _selectedShipIndex) != docked.end())
                                     ? _selectedShipIndex
                                     : docked.front();
            _focusArea = EuropeFocusArea::Ship;
            _selectedCargoHold = 0;
            _isDragging = true;
            _dragSource = EuropeDragSource::DockedShip;
            _dragSourceIndex = _selectedShipIndex;
            _dragStartX = vx;
            _dragStartY = vy;
            _dragCurrentX = vx;
            _dragCurrentY = vy;
            return ScreenResult::Continue;
        }
        return ScreenResult::Continue;
    }

  // 5. Bound for America Box
  SDL_Rect boundRect = getBoundForAmericaBoxRect();
  if (vx >= boundRect.x && vx < boundRect.x + boundRect.w &&
      vy >= boundRect.y && vy < boundRect.y + boundRect.h) {
    auto bound = getBoundForAmericaShipIndices();
    if (!bound.empty()) {
      int shipIdx = bound.front();
      int relX = vx - 73;
      if (relX >= 34 && bound.size() > 1) {
        shipIdx = bound[1];
      }
      _isDragging = true;
      _dragSource = EuropeDragSource::BoundForAmericaShip;
      _dragSourceIndex = shipIdx;
      _dragStartX = vx;
      _dragStartY = vy;
      _dragCurrentX = vx;
      _dragCurrentY = vy;
      return ScreenResult::Continue;
    }
  }

  // 6. Expected Soon Box
  SDL_Rect expRect = getExpectedSoonBoxRect();
  if (vx >= expRect.x && vx < expRect.x + expRect.w && vy >= expRect.y &&
      vy < expRect.y + expRect.h) {
    auto exp = getExpectedSoonShipIndices();
    if (!exp.empty()) {
      int shipIdx = exp.front();
      int relX = vx - 2;
      if (relX >= 34 && exp.size() > 1) {
        shipIdx = exp[1];
      }
      _isDragging = true;
      _dragSource = EuropeDragSource::ExpectedSoonShip;
      _dragSourceIndex = shipIdx;
      _dragStartX = vx;
      _dragStartY = vy;
      _dragCurrentX = vx;
      _dragCurrentY = vy;
      return ScreenResult::Continue;
    }
  }

  // 7. Dock Immigrants
  SDL_Rect dockRect = getDocksRect();
  if (vx >= dockRect.x && vx < dockRect.x + dockRect.w && vy >= dockRect.y &&
      vy < dockRect.y + dockRect.h) {
    auto colonists = getDockColonistIndices();
    for (size_t i = 0; i < colonists.size(); ++i) {
      int cx = 233 + static_cast<int>(i) * 14;
      int cy = 137;
      if (vx >= cx - 1 && vx < cx + 17 && vy >= cy && vy < cy + 18) {
        _selectedDockColonistWasActive =
            (_selectedDockColonist == colonists[i] && _focusArea == EuropeFocusArea::DockColonist);
        _selectedDockColonist = colonists[i];
        _focusArea = EuropeFocusArea::DockColonist;
        _isDragging = true;
        _dragSource = EuropeDragSource::DockColonist;
        _dragSourceIndex = colonists[i];
        _dragStartX = vx;
        _dragStartY = vy;
        _dragCurrentX = vx;
        _dragCurrentY = vy;
        return ScreenResult::Continue;
      }
    }
  }

  return ScreenResult::Continue;
}

void EuropeScreen::handleDrop(int vx, int vy) {
  if (!_gameState)
    return;

  // 1. Dragging docked ship to "Bound for America" box -> departs for America!
  if (_dragSource == EuropeDragSource::DockedShip) {
    SDL_Rect boundRect = getBoundForAmericaBoxRect();
    if (vx >= boundRect.x && vx < boundRect.x + boundRect.w &&
        vy >= boundRect.y && vy < boundRect.y + boundRect.h) {
      openSailToAmericaDialog(_dragSourceIndex);
      return;
    }
  }

  // 2. Dragging ship between "Expected Soon" and "Bound for America" ->
  // reverses voyage!
  if (_dragSource == EuropeDragSource::ExpectedSoonShip) {
    SDL_Rect boundRect = getBoundForAmericaBoxRect();
    if (vx >= boundRect.x && vx < boundRect.x + boundRect.w &&
        vy >= boundRect.y && vy < boundRect.y + boundRect.h) {
      MovementSystem::reverseShipVoyage(*_gameState, resolveGameData(),
                                        _dragSourceIndex);
      return;
    }
  } else if (_dragSource == EuropeDragSource::BoundForAmericaShip) {
    SDL_Rect expRect = getExpectedSoonBoxRect();
    if (vx >= expRect.x && vx < expRect.x + expRect.w && vy >= expRect.y &&
        vy < expRect.y + expRect.h) {
      MovementSystem::reverseShipVoyage(*_gameState, resolveGameData(),
                                        _dragSourceIndex);
      return;
    }
  }

  // 3. Dragging dock colonist to docked ship in harbor -> marks ready to board next ship
  if (_dragSource == EuropeDragSource::DockColonist) {
    auto docked = getDockedShipIndices();
    int targetShip = _selectedShipIndex;
    for (size_t i = 0; i < docked.size(); ++i) {
      int sx = 146 + static_cast<int>(i) * 34;
      if (vx >= sx - 1 && vx < sx + 17 && vy >= 145 && vy < 163) {
        targetShip = docked[i];
        break;
      }
    }
    if (targetShip < 0 && !docked.empty()) {
      targetShip = docked.front();
    }
    if (targetShip >= 0) {
      SDL_Rect harborRect = getHarborBoxRect();
      if (vx >= harborRect.x && vx < harborRect.x + harborRect.w &&
          vy >= harborRect.y && vy < harborRect.y + harborRect.h) {
        if (auto *colUnit = _gameState->getUnit(_dragSourceIndex)) {
          colUnit->order = UnitActionSystem::kOrderSentry;
        }
        _selectedShipIndex = targetShip;
        _focusArea = EuropeFocusArea::Ship;
        return;
      }
    }
  }

  // 4. Dragging cargo hold to warehouse bins -> sells cargo!
  if (_dragSource == EuropeDragSource::ShipCargoHold && vy >= kWarehouseY) {
    sellCommodity(_dragSourceIndex, 100);
    return;
  }

  // 5. Dragging warehouse bin to ship holds -> buys cargo!
  if (_dragSource == EuropeDragSource::WarehouseBin &&
      _selectedShipIndex >= 0) {
    SDL_Rect harborRect = getHarborBoxRect();
    if (vx >= harborRect.x && vx < harborRect.x + harborRect.w &&
        vy >= harborRect.y && vy < harborRect.y + harborRect.h) {
      buyCommodity(_dragSourceIndex, 100);
      return;
    }
  }
}

void EuropeScreen::openRecruitDialog() {
  if (!_gameState)
    return;
  const auto nation = _gameState->getHumanNation();
  uint32_t gold = _gameState->getGold(nation);
  uint8_t recruitCount = _gameState->getRecruitCount(nation);

  // MicroProse Colonization passage cost:
  // Base passage cost starts at 80 and scales with recruit count:
  // e.g. 80 + recruitCount * 20 (for count 27, 620 gold).
  // Peter Minuit founding father reduces recruitment costs by 25%.
  int passageCost = 80 + static_cast<int>(recruitCount) * 20;
  if (_gameState->hasFoundingFather(static_cast<uint8_t>(nation),
                                    Colonize::FoundingFatherId::PeterMinuit)) {
    passageCost = (passageCost * 3) / 4;
  }

  DialogSpec spec;
  spec.name = "RECRUIT";
  spec.width = 190;
  spec.portraitAsset =
      "MSS2.SS"; // Authentic immigration advisor (court advisor in beret)
  spec.lines = {"The following individuals will",
                "accompany us to the New World if we will",
                "pay their passage ({" + std::to_string(passageCost) +
                    " gold}).  Whom",
                "shall we recruit?"};

  DialogSpec::Option optNone;
  optNone.text = "(None)";
  optNone.enabled = true;
  spec.options.push_back(optNone);

  const auto &professions = getGameData()->getProfessions();
  for (int s = 0; s < 3; ++s) {
    uint8_t prof = _gameState->getRecruit(nation, s);
    std::string profName = "Free Colonists";
    if (prof == 0) {
      profName = "Free Colonists";
    } else if (prof < professions.size()) {
      profName = professions[prof].expertTitle.empty()
                     ? professions[prof].name
                     : professions[prof].expertTitle;
    }
    DialogSpec::Option opt;
    opt.text = profName;
    opt.enabled = (gold >= static_cast<uint32_t>(passageCost));
    spec.options.push_back(opt);
  }

  spec.optionActivatedCallback = [this, nation, gold,
                                  passageCost](Dialog &, int optionIndex) {
    if (optionIndex >= 1 && optionIndex <= 3) {
      int slotIndex = optionIndex - 1;
      if (gold >= static_cast<uint32_t>(passageCost)) {
        _gameState->setGold(nation, gold - passageCost);
        _gameState->setRecruitCount(nation,
                                    _gameState->getRecruitCount(nation) + 1);
        uint8_t recruitedProf = _gameState->getRecruit(nation, slotIndex);

        Colonize::UnitData newU{};
        newU.owner = static_cast<uint8_t>(nation);
        newU.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
        newU.profession = recruitedProf;
        newU.order = 1;
        newU.setEuropeTransitState(Colonize::EuropeTransitState::Docks,
                                   static_cast<uint8_t>(nation));
        _gameState->addUnit(newU);

        uint8_t replacement = ExplorationSystem::rollRecruitProfession(
            *_gameState, resolveGameData(), nation);
        _gameState->setRecruit(nation, slotIndex, replacement);
        _selectedDockColonist = static_cast<int>(_gameState->getUnits().size()) - 1;
        _focusArea = EuropeFocusArea::DockColonist;
      }
    }
    _activeDialog.reset();
  };

  _activeDialog = std::make_unique<Dialog>(spec);
  if (gold < static_cast<uint32_t>(passageCost)) {
    _activeDialog->setSelectedIndex(0);
  } else {
    _activeDialog->setSelectedIndex(1);
  }
  _ignoreDialogMouseUp = true;
}

void EuropeScreen::openPurchaseDialog() {
  if (!_gameState)
    return;
  const auto nation = _gameState->getHumanNation();
  uint32_t gold = _gameState->getGold(nation);
  int artCount = _gameState->getArtilleryCount(nation);
  int artCost = 500 + artCount * 100;

  DialogSpec spec;
  spec.name = "PURCHASE";
  spec.width = 190;
  spec.portraitAsset = "MSS2.SS"; // Immigration / Court Advisor
  spec.lines = {"The following items are available.  Which shall",
                "we purchase?"};

  struct PurchaseOption {
    Colonize::UnitType type;
    std::string name;
    uint32_t cost;
    bool isArtillery = false;
  };

  auto getName = [this](Colonize::UnitType ut,
                        const std::string &fallback) -> std::string {
    if (getGameData()) {
      const auto *info = getGameData()->getUnitByIndex(static_cast<int>(ut));
      if (info && !info->name.empty()) {
        return info->name;
      }
    }
    return fallback;
  };

  std::vector<PurchaseOption> items = {
      {Colonize::UnitType::Artillery,
       getName(Colonize::UnitType::Artillery, "Artillery"),
       static_cast<uint32_t>(artCost), true},
      {Colonize::UnitType::Caravel,
       getName(Colonize::UnitType::Caravel, "Caravel"), 1000, false},
      {Colonize::UnitType::Merchantman,
       getName(Colonize::UnitType::Merchantman, "Merchantman"), 2000, false},
      {Colonize::UnitType::Privateer,
       getName(Colonize::UnitType::Privateer, "Privateer"), 2000, false},
      {Colonize::UnitType::Galleon,
       getName(Colonize::UnitType::Galleon, "Galleon"), 3000, false},
      {Colonize::UnitType::Frigate,
       getName(Colonize::UnitType::Frigate, "Frigate"), 5000, false}};

  std::string noneLabel = "None";
  if (getGameData()) {
    auto misc = getGameData()->getLabelSectionLines("MISC");
    if (misc.size() > 3 && !misc[3].empty()) {
      noneLabel = misc[3];
    }
  }
  DialogSpec::Option optNone;
  optNone.text = noneLabel;
  optNone.enabled = true;
  spec.options.push_back(optNone);

  for (const auto &item : items) {
    DialogSpec::Option opt;
    opt.text = item.name + " (" + std::to_string(item.cost) + " Gold)";
    opt.enabled = (gold >= item.cost);
    spec.options.push_back(opt);
  }

  spec.optionActivatedCallback = [this, items, nation, gold](Dialog &/*dlg*/, int index) {
    if (index > 0 && static_cast<size_t>(index - 1) < items.size()) {
      const auto &item = items[index - 1];
      if (gold >= item.cost) {
        _gameState->setGold(nation, gold - item.cost);
        Colonize::UnitData newU{};
        newU.type = static_cast<uint8_t>(item.type);
        newU.owner = static_cast<uint8_t>(nation);
        if (item.isArtillery) {
          newU.order = 1; // Sentry / Board next ship
          newU.setEuropeTransitState(Colonize::EuropeTransitState::Docks, static_cast<uint8_t>(nation));
          _gameState->setArtilleryCount(nation, _gameState->getArtilleryCount(nation) + 1);
          _gameState->addUnit(newU);
          _selectedDockColonist = static_cast<int>(_gameState->getUnits().size()) - 1;
          _focusArea = EuropeFocusArea::DockColonist;
        } else {
          newU.setGotoTarget(_gameState->getLastSeaLaneX(nation),
                             _gameState->getLastSeaLaneY(nation));
          newU.setEuropeTransitState(Colonize::EuropeTransitState::InPort, static_cast<uint8_t>(nation));
          _gameState->addUnit(newU);
          _selectedShipIndex = static_cast<int>(_gameState->getUnits().size()) - 1;
          _focusArea = EuropeFocusArea::Ship;
        }
      }
    }
    _activeDialog.reset();
  };

  _activeDialog = std::make_unique<Dialog>(spec);
  _ignoreDialogMouseUp = true;
}

void EuropeScreen::openTrainDialog() {
  if (!_gameState)
    return;
  const auto nation = _gameState->getHumanNation();
  uint32_t gold = _gameState->getGold(nation);

  DialogSpec spec;
  spec.name = "KINGRECRUIT";
  spec.width = 190;
  spec.smallFont = true;
  spec.portraitAsset = ""; // Not an advisor dialog
  spec.lines = {"The {Royal University} can provide us with specialists",
                "if we grease the right palms.  Which",
                "skill shall we request?"};

  struct TrainableJob {
    int jobIdx;
    std::string title;
    int cost;
  };
  std::vector<TrainableJob> trainable;

  const auto &jobs = getGameData()->getProfessions();
  for (size_t i = 0; i < jobs.size(); ++i) {
    if (jobs[i].europeCost > 0) {
      trainable.push_back(
          {static_cast<int>(i), jobs[i].expertTitle, jobs[i].europeCost});
      DialogSpec::Option opt;
      opt.text = jobs[i].expertTitle + " (" +
                 std::to_string(jobs[i].europeCost) + " Gold)";
      opt.enabled = (gold >= static_cast<uint32_t>(jobs[i].europeCost));
      spec.options.push_back(opt);
    }
  }
  DialogSpec::Option optCancel;
  optCancel.text = "Cancel";
  optCancel.enabled = true;
  spec.options.push_back(optCancel);

  spec.optionActivatedCallback = [this, nation, gold, trainable](Dialog &,
                                                                 int opt) {
    if (opt >= 0 && opt < static_cast<int>(trainable.size())) {
      int cost = trainable[opt].cost;
      if (gold >= static_cast<uint32_t>(cost)) {
        _gameState->setGold(nation, gold - cost);
        Colonize::UnitData newU{};
        newU.owner = static_cast<uint8_t>(nation);
        newU.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
        newU.profession = static_cast<uint8_t>(trainable[opt].jobIdx);
        newU.order = 1;
        newU.setEuropeTransitState(Colonize::EuropeTransitState::Docks,
                                   static_cast<uint8_t>(nation));
        _gameState->addUnit(newU);
        _selectedDockColonist = static_cast<int>(_gameState->getUnits().size()) - 1;
        _focusArea = EuropeFocusArea::DockColonist;
      }
    }
    _activeDialog.reset();
  };

  _activeDialog = std::make_unique<Dialog>(spec);
  _ignoreDialogMouseUp = true;
}

void EuropeScreen::openArmColonistDialog(int colonistUnitIndex) {
  if (!_gameState)
    return;
  auto *u = _gameState->getUnit(colonistUnitIndex);
  if (!u)
    return;

  const auto nation = _gameState->getHumanNation();
  const int humanNation = static_cast<int>(nation);
  const uint32_t gold = _gameState->getGold(nation);

  // Dynamic prices from GameData / GameState
  const int askMuskets = getAskPrice(Colonize::CargoType::Muskets);
  const int costMuskets = 50 * askMuskets;
  const int bidMuskets = getBidPrice(Colonize::CargoType::Muskets);
  const int sellMuskets = 50 * bidMuskets;

  const int askTools = getAskPrice(Colonize::CargoType::Tools);
  const int costTools = 100 * askTools;
  const int bidTools = getBidPrice(Colonize::CargoType::Tools);
  const int sellTools = 100 * bidTools;

  const int askHorses = getAskPrice(Colonize::CargoType::Horses);
  const int costHorses = 50 * askHorses;
  const int bidHorses = getBidPrice(Colonize::CargoType::Horses);
  const int sellHorses = 50 * bidHorses;

  // Load entry from GAME.TXT
  const auto *armEntry =
      getDialogManager() ? getDialogManager()->getEntry("EUROPEARM") : nullptr;
  const auto *optionsEntry =
      getDialogManager() ? getDialogManager()->getEntry("ARMOPTIONS") : nullptr;

  DialogSpec spec;
  spec.name = "EUROPEARM";
  spec.label = "EUROPEARM";
  spec.width = (armEntry && armEntry->ui.width > 0) ? armEntry->ui.width : 190;
  if (armEntry && !armEntry->lines.empty()) {
    for (const auto &l : armEntry->lines) {
      spec.lines.push_back(l.getFormattedText());
    }
  } else {
    spec.lines = {"European dock options:"};
  }

  // Header unit composite icon
  spec.headerUnitIcon = *u;
  spec.headerUnitNation = humanNation;

  // Format string substitutions (%NUMBER0$, %NUMBER1$, %NUMBER2$)
  const int num0 =
      (u->type == static_cast<uint8_t>(Colonize::UnitType::Soldier) ||
       u->type == static_cast<uint8_t>(Colonize::UnitType::Dragoon))
          ? sellMuskets
          : costMuskets;
  const int num1 =
      (u->type == static_cast<uint8_t>(Colonize::UnitType::Pioneer))
          ? sellTools
          : costTools;
  const int num2 =
      (u->type == static_cast<uint8_t>(Colonize::UnitType::Scout) ||
       u->type == static_cast<uint8_t>(Colonize::UnitType::Dragoon))
          ? sellHorses
          : costHorses;

  spec.placeholders["%NUMBER0"] = std::to_string(num0) + "$";
  spec.placeholders["%NUMBER1"] = std::to_string(num1) + "$";
  spec.placeholders["%NUMBER2"] = std::to_string(num2) + "$";

  auto dockColonists = getDockColonistIndices();
  int dockPos = -1;
  for (size_t i = 0; i < dockColonists.size(); ++i) {
    if (dockColonists[i] == colonistUnitIndex) {
      dockPos = static_cast<int>(i);
      break;
    }
  }

  const bool boycottedMuskets = isBoycotted(Colonize::CargoType::Muskets);
  const bool boycottedTools = isBoycotted(Colonize::CargoType::Tools);
  const bool boycottedHorses = isBoycotted(Colonize::CargoType::Horses);
  const bool isConvert =
      (u->profession ==
       static_cast<uint8_t>(Colonize::Profession::IndianConvert));
  const bool isJesuit =
      (u->profession == 24); // Jesuit Missionary index in @JOB

  const uint8_t uType = u->type;
  const uint8_t colonistType =
      static_cast<uint8_t>(Colonize::UnitType::Colonist);
  const uint8_t soldierType = static_cast<uint8_t>(Colonize::UnitType::Soldier);
  const uint8_t pioneerType = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
  const uint8_t missionaryType =
      static_cast<uint8_t>(Colonize::UnitType::Missionary);
  const uint8_t dragoonType = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
  const uint8_t scoutType = static_cast<uint8_t>(Colonize::UnitType::Scout);

  std::vector<std::string> rawOptions;
  if (optionsEntry && !optionsEntry->lines.empty()) {
    for (const auto &l : optionsEntry->lines) {
      rawOptions.push_back(l.getFormattedText());
    }
  } else {
    rawOptions = {
        "Don't get on next ship.",
        "Board next ship.",
        "Move to front of dock.",
        "Arm with {Muskets} (costs {%NUMBER0$}).",
        "Sell {Muskets} (save {%NUMBER0$}).",
        "Equip with {Tools} (costs {%NUMBER1$}).",
        "Sell {Tools} (save {%NUMBER1$}).",
        "Equip with {Horses} (costs {%NUMBER2$}).",
        "Sell {Horses} (save {%NUMBER2$}).",
        "Bless as {Missionaries}.",
        "Cancel {Missionary} Status.",
        "No changes."};
  }

  // Mapping of dialog option index -> action ID (0..11)
  std::vector<int> optionActionIds;

  for (int actionId = 0;
       actionId < static_cast<int>(rawOptions.size()) && actionId < 12;
       ++actionId) {
    bool available = false;
    bool enabled = true;

    switch (actionId) {
    case 0: // Don't get on next ship.
      available = (u->order == 1);
      break;
    case 1: // Board next ship.
      available = (u->order != 1);
      break;
    case 2: // Move to front of dock.
      available = (dockPos > 0);
      break;
    case 3: // Arm with Muskets.
      available = (uType == colonistType || uType == scoutType) && !isConvert &&
                  !boycottedMuskets;
      enabled = (gold >= static_cast<uint32_t>(costMuskets));
      break;
    case 4: // Sell Muskets.
      available =
          (uType == soldierType || uType == dragoonType) && !boycottedMuskets;
      break;
    case 5: // Equip with Tools.
      available = (uType == colonistType) && !isConvert && !boycottedTools;
      enabled = (gold >= static_cast<uint32_t>(costTools));
      break;
    case 6: // Sell Tools.
      available = (uType == pioneerType) && !boycottedTools;
      break;
    case 7: // Equip with Horses.
      available = (uType == colonistType || uType == soldierType) &&
                  !isConvert && !boycottedHorses;
      enabled = (gold >= static_cast<uint32_t>(costHorses));
      break;
    case 8: // Sell Horses.
      available =
          (uType == scoutType || uType == dragoonType) && !boycottedHorses;
      break;
    case 9: // Bless as Missionaries.
      available = (uType == colonistType) && !isConvert;
      break;
    case 10: // Cancel Missionary Status.
      available = (uType == missionaryType) && !isJesuit;
      break;
    case 11: // No changes.
      available = true;
      break;
    default:
      break;
    }

    if (available) {
      std::string optText = rawOptions[actionId];
      std::string cleaned;
      for (char ch : optText) {
        if (ch != '{' && ch != '}')
          cleaned.push_back(ch);
      }
      size_t p = 0;
      while ((p = cleaned.find("%NUMBER0$", p)) != std::string::npos) {
        cleaned.replace(p, 9, std::to_string(num0) + "$");
        p += std::to_string(num0).length() + 1;
      }
      p = 0;
      while ((p = cleaned.find("%NUMBER1$", p)) != std::string::npos) {
        cleaned.replace(p, 9, std::to_string(num1) + "$");
        p += std::to_string(num1).length() + 1;
      }
      p = 0;
      while ((p = cleaned.find("%NUMBER2$", p)) != std::string::npos) {
        cleaned.replace(p, 9, std::to_string(num2) + "$");
        p += std::to_string(num2).length() + 1;
      }

      DialogSpec::Option opt;
      opt.text = cleaned;
      opt.enabled = enabled;
      spec.options.push_back(opt);
      optionActionIds.push_back(actionId);
    }
  }

  spec.optionActivatedCallback = [this, colonistUnitIndex, optionActionIds,
                                  nation, costMuskets, sellMuskets, costTools,
                                  sellTools, costHorses,
                                  sellHorses](Dialog &, int optIndex) {
    if (optIndex < 0 || optIndex >= static_cast<int>(optionActionIds.size())) {
      _activeDialog.reset();
      return;
    }

    auto *unit = _gameState->getUnit(colonistUnitIndex);
    if (!unit) {
      _activeDialog.reset();
      return;
    }

    const int actionId = optionActionIds[optIndex];
    const uint32_t currentGold = _gameState->getGold(nation);

    switch (actionId) {
    case 0: // Don't get on next ship.
      unit->order = 0;
      break;
    case 1: // Board next ship.
      unit->order = 1;
      break;
    case 2: { // Move to front of dock.
      auto dockCols = getDockColonistIndices();
      if (!dockCols.empty() && dockCols.front() != colonistUnitIndex) {
        int frontIdx = dockCols.front();
        std::swap(_gameState->getUnits()[colonistUnitIndex],
                  _gameState->getUnits()[frontIdx]);
        _selectedDockColonist = frontIdx;
      }
      break;
    }
    case 3: // Arm with Muskets.
      if (currentGold >= static_cast<uint32_t>(costMuskets)) {
        _gameState->setGold(nation, currentGold - costMuskets);
        _lastNetTransaction = -costMuskets;
        if (unit->type == static_cast<uint8_t>(Colonize::UnitType::Scout)) {
          unit->type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
        } else {
          unit->type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
        }
        int32_t tons =
            _gameState->getTradeTons(nation, Colonize::CargoType::Muskets) - 50;
        _gameState->setTradeTons(nation, Colonize::CargoType::Muskets, tons);
        const bool isDutch = (nation == Colonize::Nation::Dutch);
        const int threshold = isDutch ? 400 : 200;
        if (-tons >= threshold) {
          uint8_t curPrice =
              _gameState->getEuroPrice(nation, Colonize::CargoType::Muskets);
          if (curPrice <
              kCeilingPrices[static_cast<int>(Colonize::CargoType::Muskets)]) {
            _gameState->setEuroPrice(nation, Colonize::CargoType::Muskets,
                                     curPrice + 1);
            _gameState->setTradeTons(nation, Colonize::CargoType::Muskets, 0);
          }
        }
      }
      break;
    case 4: // Sell Muskets.
      _gameState->setGold(nation, currentGold + sellMuskets);
      _lastNetTransaction = sellMuskets;
      if (unit->type == static_cast<uint8_t>(Colonize::UnitType::Dragoon)) {
        unit->type = static_cast<uint8_t>(Colonize::UnitType::Scout);
      } else {
        unit->type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
      }
      {
        int32_t tons =
            _gameState->getTradeTons(nation, Colonize::CargoType::Muskets) + 50;
        _gameState->setTradeTons(nation, Colonize::CargoType::Muskets, tons);
        const bool isDutch = (nation == Colonize::Nation::Dutch);
        const int threshold = isDutch ? 400 : 200;
        if (tons >= threshold) {
          uint8_t curPrice =
              _gameState->getEuroPrice(nation, Colonize::CargoType::Muskets);
          if (curPrice >
              kFloorPrices[static_cast<int>(Colonize::CargoType::Muskets)]) {
            _gameState->setEuroPrice(nation, Colonize::CargoType::Muskets,
                                     curPrice - 1);
            _gameState->setTradeTons(nation, Colonize::CargoType::Muskets, 0);
          }
        }
      }
      break;
    case 5: // Equip with Tools.
      if (currentGold >= static_cast<uint32_t>(costTools)) {
        _gameState->setGold(nation, currentGold - costTools);
        _lastNetTransaction = -costTools;
        unit->type = static_cast<uint8_t>(Colonize::UnitType::Pioneer);
        unit->cargoHold[0] = 100;
        int32_t tons =
            _gameState->getTradeTons(nation, Colonize::CargoType::Tools) - 100;
        _gameState->setTradeTons(nation, Colonize::CargoType::Tools, tons);
        const bool isDutch = (nation == Colonize::Nation::Dutch);
        const int threshold = isDutch ? 400 : 200;
        if (-tons >= threshold) {
          uint8_t curPrice =
              _gameState->getEuroPrice(nation, Colonize::CargoType::Tools);
          if (curPrice <
              kCeilingPrices[static_cast<int>(Colonize::CargoType::Tools)]) {
            _gameState->setEuroPrice(nation, Colonize::CargoType::Tools,
                                     curPrice + 1);
            _gameState->setTradeTons(nation, Colonize::CargoType::Tools, 0);
          }
        }
      }
      break;
    case 6: // Sell Tools.
      _gameState->setGold(nation, currentGold + sellTools);
      _lastNetTransaction = sellTools;
      unit->type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
      unit->cargoHold[0] = 0;
      {
        int32_t tons =
            _gameState->getTradeTons(nation, Colonize::CargoType::Tools) + 100;
        _gameState->setTradeTons(nation, Colonize::CargoType::Tools, tons);
        const bool isDutch = (nation == Colonize::Nation::Dutch);
        const int threshold = isDutch ? 400 : 200;
        if (tons >= threshold) {
          uint8_t curPrice =
              _gameState->getEuroPrice(nation, Colonize::CargoType::Tools);
          if (curPrice >
              kFloorPrices[static_cast<int>(Colonize::CargoType::Tools)]) {
            _gameState->setEuroPrice(nation, Colonize::CargoType::Tools,
                                     curPrice - 1);
            _gameState->setTradeTons(nation, Colonize::CargoType::Tools, 0);
          }
        }
      }
      break;
    case 7: // Equip with Horses.
      if (currentGold >= static_cast<uint32_t>(costHorses)) {
        _gameState->setGold(nation, currentGold - costHorses);
        _lastNetTransaction = -costHorses;
        if (unit->type == static_cast<uint8_t>(Colonize::UnitType::Soldier)) {
          unit->type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
        } else {
          unit->type = static_cast<uint8_t>(Colonize::UnitType::Scout);
        }
        int32_t tons =
            _gameState->getTradeTons(nation, Colonize::CargoType::Horses) - 50;
        _gameState->setTradeTons(nation, Colonize::CargoType::Horses, tons);
        const bool isDutch = (nation == Colonize::Nation::Dutch);
        const int threshold = isDutch ? 400 : 200;
        if (-tons >= threshold) {
          uint8_t curPrice =
              _gameState->getEuroPrice(nation, Colonize::CargoType::Horses);
          if (curPrice <
              kCeilingPrices[static_cast<int>(Colonize::CargoType::Horses)]) {
            _gameState->setEuroPrice(nation, Colonize::CargoType::Horses,
                                     curPrice + 1);
            _gameState->setTradeTons(nation, Colonize::CargoType::Horses, 0);
          }
        }
      }
      break;
    case 8: // Sell Horses.
      _gameState->setGold(nation, currentGold + sellHorses);
      _lastNetTransaction = sellHorses;
      if (unit->type == static_cast<uint8_t>(Colonize::UnitType::Dragoon)) {
        unit->type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
      } else {
        unit->type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
      }
      {
        int32_t tons =
            _gameState->getTradeTons(nation, Colonize::CargoType::Horses) + 50;
        _gameState->setTradeTons(nation, Colonize::CargoType::Horses, tons);
        const bool isDutch = (nation == Colonize::Nation::Dutch);
        const int threshold = isDutch ? 400 : 200;
        if (tons >= threshold) {
          uint8_t curPrice =
              _gameState->getEuroPrice(nation, Colonize::CargoType::Horses);
          if (curPrice >
              kFloorPrices[static_cast<int>(Colonize::CargoType::Horses)]) {
            _gameState->setEuroPrice(nation, Colonize::CargoType::Horses,
                                     curPrice - 1);
            _gameState->setTradeTons(nation, Colonize::CargoType::Horses, 0);
          }
        }
      }
      break;
    case 9: // Bless as Missionaries.
      unit->type = static_cast<uint8_t>(Colonize::UnitType::Missionary);
      break;
    case 10: // Cancel Missionary Status.
      unit->type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
      break;
    case 11: // No changes.
    default:
      break;
    }

    _activeDialog.reset();
  };

  _activeDialog = std::make_unique<Dialog>(spec);
  _ignoreDialogMouseUp = true;
}

void EuropeScreen::openShipOptionsDialog(int shipUnitIndex) {
  if (!_gameState)
    return;
  auto *ship = _gameState->getUnit(shipUnitIndex);
  if (!ship)
    return;

  DialogSpec spec;
  spec.name = "EUROPESHIPCLICK";
  spec.width = 190;
  spec.lines = {"European harbor options:"};

  const std::vector<std::string> opts = {"Set sail for the New World.",
                                         "Unload all cargo.", "No changes."};

  for (size_t i = 0; i < opts.size(); ++i) {
    DialogSpec::Option opt;
    opt.text = opts[i];
    if (i == 0 && ship->isDamaged()) {
      opt.enabled = false;
    }
    spec.options.push_back(opt);
  }

  spec.optionActivatedCallback = [this, shipUnitIndex](Dialog &, int opt) {
    auto *curShip = _gameState ? _gameState->getUnit(shipUnitIndex) : nullptr;
    if (opt == 0 && curShip && !curShip->isDamaged()) {
      openSailToAmericaDialog(shipUnitIndex);
    } else if (opt == 1) {
      sellAllCargo();
      _activeDialog.reset();
    } else {
      _activeDialog.reset();
    }
  };

  _activeDialog = std::make_unique<Dialog>(spec);
  _ignoreDialogMouseUp = true;
}

std::vector<int> EuropeScreen::getPendingBoardingUnits(int shipUnitIndex) const {
    std::vector<int> result;
    if (!_gameState) return result;
    const auto* ship = _gameState->getUnit(shipUnitIndex);
    if (!ship || ship->type == 0xFF) return result;

    const auto& gameData = resolveGameData();
    const auto* shipInfo = gameData.getUnitByIndex(ship->type);
    int capacity = shipInfo ? shipInfo->cargo : 2;

    int occupied = 0;
    for (int s = 0; s < 6; ++s) {
        if (ship->cargoHold[s] > 0) {
            occupied++;
        }
    }
    auto contained = MovementSystem::getContainedUnits(*_gameState, gameData, shipUnitIndex);
    for (int pIdx : contained) {
        const auto* pu = _gameState->getUnit(pIdx);
        if (pu && pu->type != 0xFF) {
            occupied += (pu->type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) ? 6 : 1;
        }
    }

    int available = capacity - occupied;
    if (available <= 0) return result;

    auto dockUnits = getDockColonistIndices();
    for (int uIdx : dockUnits) {
        if (available <= 0) break;
        const auto* u = _gameState->getUnit(uIdx);
        if (!u || u->type == 0xFF) continue;

        // In Colonization: units on sentry duty (order == 1) board the departing ship
        if (u->order == 1) {
            int needed = (u->type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) ? 6 : 1;
            if (needed <= available) {
                result.push_back(uIdx);
                available -= needed;
            }
        }
    }
    return result;
}

void EuropeScreen::boardSentryUnitsOntoDepartingShip(int shipUnitIndex) {
    if (!_gameState) return;
    const auto& gameData = resolveGameData();
    for (int uIdx : getPendingBoardingUnits(shipUnitIndex)) {
        if (MovementSystem::boardUnitOntoShip(*_gameState, gameData, uIdx, shipUnitIndex)) {
            if (_selectedDockColonist == uIdx) {
                _selectedDockColonist = -1;
            }
        }
    }
}

void EuropeScreen::openSailToAmericaDialog(int shipUnitIndex) {
  if (!_gameState)
    return;
  const auto *ship = _gameState->getUnit(shipUnitIndex);
  if (!ship || ship->isDamaged())
    return;

  const auto& gameData = resolveGameData();
  auto createTextDialog = [&](const std::string& name) -> std::unique_ptr<Dialog> {
    if (getDialogManager()) {
      if (auto d = getDialogManager()->createDialog(name)) {
        return d;
      }
    }
    if (const auto* entry = gameData.getGameText().getEntry(name)) {
      return std::make_unique<Dialog>(*entry);
    }
    return nullptr;
  };

  if (_gameState->isIndependenceSigned()) {
    if (auto dlg = createTextDialog("EUROPENOTLEAVE")) {
      dlg->setOptionActivatedCallback([this](Dialog&, int) {
        _activeDialog.reset();
      });
      _activeDialog = std::move(dlg);
      _ignoreDialogMouseUp = true;
    }
    return;
  }

  auto dispatchShip = [this, shipUnitIndex]() {
    if (!_gameState)
      return;
    MovementSystem::sendShipToAmerica(*_gameState, resolveGameData(), shipUnitIndex);
    boardSentryUnitsOntoDepartingShip(shipUnitIndex);
    auto docked = getDockedShipIndices();
    _selectedShipIndex = docked.empty() ? -1 : docked.front();
    if (_selectedShipIndex < 0) {
      _focusArea = EuropeFocusArea::DockColonist;
      auto dockUnits = getDockColonistIndices();
      _selectedDockColonist = dockUnits.empty() ? -1 : dockUnits.front();
    }
  };

  auto dlg = createTextDialog("SAILAWAY");
  if (!dlg) {
    dispatchShip();
    return;
  }

  // Populate left sidebar with departing ship, units sailing with it, and loaded cargo
  std::vector<int> sidebarIcons;
  if (int shipSprite = EntityRenderer::getUnitSpriteIndex(*ship); shipSprite >= 0) {
    sidebarIcons.push_back(shipSprite);
  }
  std::vector<int> boardingUnitIndices =
      MovementSystem::getContainedUnits(*_gameState, gameData, shipUnitIndex);
  for (int uIdx : getPendingBoardingUnits(shipUnitIndex)) {
    if (std::find(boardingUnitIndices.begin(), boardingUnitIndices.end(), uIdx) ==
        boardingUnitIndices.end()) {
      boardingUnitIndices.push_back(uIdx);
    }
  }
  for (int uIdx : boardingUnitIndices) {
    const auto* u = _gameState->getUnit(uIdx);
    if (!u || u->type == 0xFF) continue;
    if (int unitSprite = EntityRenderer::getUnitSpriteIndex(*u); unitSprite >= 0) {
      sidebarIcons.push_back(unitSprite);
    }
  }
  for (int s = 0; s < 6; ++s) {
    if (ship->cargoHold[s] > 0) {
      int cargoSprite = Colonize::Icons::getCargoIcon(ship->getCargoItem(s));
      if (cargoSprite >= 0) {
        sidebarIcons.push_back(cargoSprite);
      }
    }
  }
  dlg->setSidebarIcons(std::move(sidebarIcons));

  dlg->setOptionActivatedCallback([this, dispatchShip](Dialog&, int opt) {
    if (opt == 0) {
      dispatchShip();
    }
    _activeDialog.reset();
  });

  _activeDialog = std::move(dlg);
  _ignoreDialogMouseUp = true;
}

void EuropeScreen::openBoycottBackTaxesDialog(Colonize::CargoType cargo) {
  if (!_gameState)
    return;
  const auto nation = _gameState->getHumanNation();
  uint32_t gold = _gameState->getGold(nation);
  int backTaxes = 500 + static_cast<int>(cargo) * 100;

  DialogSpec spec;
  spec.name = "KISSUP";
  spec.width = 220;
  spec.lines = {"This commodity is currently under Parliamentary boycott, Your "
                "Excellency. We cannot trade it until Parliament lifts the "
                "boycott, which it will not do until we agree to pay " +
                std::to_string(backTaxes) + " Gold in back taxes."};

  DialogSpec::Option opt0;
  opt0.text = "This is taxation without representation! Unfair!";
  spec.options.push_back(opt0);

  DialogSpec::Option opt1;
  opt1.text = "Pay " + std::to_string(backTaxes) + " Gold.";
  spec.options.push_back(opt1);

  spec.optionActivatedCallback = [this, nation, cargo, gold,
                                  backTaxes](Dialog &, int opt) {
    if (opt == 1) {
      if (gold >= static_cast<uint32_t>(backTaxes)) {
        _gameState->setGold(nation, gold - backTaxes);
        _gameState->setCargoBoycotted(nation, cargo, false);
      }
    }
    _activeDialog.reset();
  };

  _activeDialog = std::make_unique<Dialog>(spec);
  _ignoreDialogMouseUp = true;
}

void EuropeScreen::openBuyPartialDialog(int cargoIndex) {
  buyCommodity(cargoIndex, 50);
}

void EuropeScreen::openSellPartialDialog(int holdSlot) {
  sellCommodity(holdSlot, 50);
}

void EuropeScreen::render(SDL_Renderer *renderer) {
  setRenderer(renderer);
  const float sx = getScaleX();
  const float sy = getScaleY();
  if (sx <= 0.0f || sy <= 0.0f)
    return;

  // 1. Render EUROPE.PIK background
  if (_assetManager) {
    auto pik = _assetManager->loadPicture("EUROPE.PIK");
    if (pik && pik->texture) {
      SDL_Rect dst{0, 0, static_cast<int>(320.0f * sx),
                   static_cast<int>(200.0f * sy)};
      SDL_RenderCopy(renderer, pik->texture, nullptr, &dst);
    }
  }

  // 2. Render Header
  renderHeader(renderer, sx, sy);

  // 3. Render Transit Boxes
  renderTransitBoxes(renderer, sx, sy);

  // 4. Render Harbor Basin (Docked Ships & Holds)
  renderHarborBasin(renderer, sx, sy);

  // 5. Render Dock Colonists
  renderDockColonists(renderer, sx, sy);

  // 6. Render Action Buttons (Recruit, Purchase, Train)
  renderActionButtons(renderer, sx, sy);

  // 7. Render Bottom Warehouse Bins
  renderWarehouseBins(renderer, sx, sy);

  // 8. Render Dragged Item
  if (_isDragging) {
    renderDraggedItem(renderer, sx, sy);
  }

  // 9. Render Modal Dialog
  if (_activeDialog) {
    renderModalDialog(renderer, _activeDialog.get());
  }
}

void EuropeScreen::renderHeader(SDL_Renderer * /*renderer*/, float /*sx*/,
                                float /*sy*/) {
  if (!_gameState)
    return;

  // Top Bar (0, 0, 320, 7) on tiled WOODTILE.SS background
  fillTiledRect(SDL_Rect{0, 0, 320, 7}, "WOODTILE.SS", 0);
  // 1-pixel black separator line at y = 7
  drawFilledRect(SDL_Rect{0, 7, 320, 1}, getColor(PaletteIndex::Black), true);

  const auto nation = _gameState->getHumanNation();
  const auto &gameData = resolveGameData();
  const auto *country =
      gameData.getCountryByIndex(static_cast<int>(nation));
  const SDL_Color greenCol = getColor(PaletteIndex::TextGreen);

  if (_focusArea == EuropeFocusArea::DockColonist && _selectedDockColonist >= 0) {
    const auto *u = _gameState->getUnit(_selectedDockColonist);
    if (u) {
      std::string nat = country ? country->nationality : "";
      const auto *unitInfo = gameData.getUnitByIndex(u->type);
      std::string unitTypeName = unitInfo ? unitInfo->name : "Colonists";

      std::string title;
      if (u->type == static_cast<uint8_t>(Colonize::UnitType::Artillery)) {
        title = nat + " " + unitTypeName;
      } else {
        std::string profName;
        const auto* profInfo = gameData.getProfessionByIndex(u->profession);
        if (profInfo) {
          profName = profInfo->name;
        } else {
          profName = "Colonist";
        }
        title = nat + " " + unitTypeName + " ( " + profName + " )";
      }
      int titleW = measureText(title, FontType::Tiny);
      int startX = (320 - titleW) / 2;
      drawTextVirtual(title, startX, 1, greenCol, FontType::Tiny, TextAlign::Left);
      return;
    }
  }

  std::string homePort = country ? country->homePort : "Port";
  std::string countryName = country ? country->name : "";
  std::string seasonStr = _gameState->isAutumn() ? "Autumn" : "Spring";
  int year = _gameState->getYear();
  uint32_t gold = _gameState->getGold(nation);
  int taxRate = _gameState->getTaxRate(nation);

  // Format: "Amsterdam, Netherlands. Spring, 1727. Tax: 31% Gold: 379$"
  // ('$' renders as the gold coin in FONTTINY)
  std::string title = homePort + ", " + countryName + ". " + seasonStr + ", " +
                      std::to_string(year) +
                      ". Tax: " + std::to_string(taxRate) +
                      "% Gold: " + std::to_string(gold) + "$";

  int titleW = measureText(title, FontType::Tiny);
  int startX = (320 - titleW) / 2;
  drawTextVirtual(title, startX, 1, greenCol, FontType::Tiny, TextAlign::Left);
}

void EuropeScreen::renderTransitBoxes(SDL_Renderer *renderer, float sx,
                                      float sy) {
  const SDL_Color greenCol = getColor(PaletteIndex::TextDarkGreen);
  const auto nation =
      _gameState ? _gameState->getHumanNation() : Colonize::Nation::English;
  const auto *country =
      getGameData()->getCountryByIndex(static_cast<int>(nation));
  auto icons =
      _assetManager ? _assetManager->loadSpriteSheet("ICONS.SS") : nullptr;
  const auto *tinyFont =
      _fontManager ? _fontManager->getFont(FontType::Tiny) : nullptr;
  const auto *pal = _fontManager ? _fontManager->getPalette().get() : nullptr;
  const auto *gameData = getGameData().get();
  const int humanNation = static_cast<int>(nation);

  // Box 1 (Left, x: 2..70): Expected Soon
  drawTextVirtual("Expected Soon", 36, 120, greenCol, FontType::Tiny,
                  TextAlign::Center);

  auto expShips = getExpectedSoonShipIndices();
  for (size_t i = 0; i < expShips.size() && i < 2; ++i) {
    int shipIdx = expShips[i];
    const auto *s = _gameState->getUnit(shipIdx);
    if (s) {
      int shipX = 2 + static_cast<int>(i) * 34;
      if (icons) {
        _unitRenderer.renderVirtual(
            renderer, *icons, tinyFont, *s, shipX, 146, sx, sy,
            false, pal, gameData, humanNation);
      }

      // Draw passenger if aboard
      auto passengers = MovementSystem::getContainedUnits(*_gameState, shipIdx);
      for (size_t p = 0; p < passengers.size(); ++p) {
        const auto *passenger = _gameState->getUnit(passengers[p]);
        if (passenger && icons) {
          int pxPos = shipX + 14 + static_cast<int>(p) * 14;
          _unitRenderer.renderVirtual(
              renderer, *icons, tinyFont, *passenger, pxPos, 146,
              sx, sy, false, pal, gameData, humanNation);
        }
      }
    }
  }

  // Box 2 (Middle, x: 73..141): Bound For <ColonyName>
  drawTextVirtual("Bound For", 107, 120, greenCol, FontType::Tiny,
                  TextAlign::Center);
  std::string colonyName = country ? country->colonyName : "New World";
  drawTextVirtual(colonyName, 107, 127, greenCol, FontType::Tiny,
                  TextAlign::Center);

  auto boundShips = getBoundForAmericaShipIndices();
  for (size_t i = 0; i < boundShips.size() && i < 2; ++i) {
    int shipIdx = boundShips[i];
    const auto *s = _gameState->getUnit(shipIdx);
    if (s) {
      int shipX = 73 + static_cast<int>(i) * 34;
      if (icons) {
        _unitRenderer.renderVirtual(
            renderer, *icons, tinyFont, *s, shipX, 146, sx, sy,
            false, pal, gameData, humanNation);
      }

      // Draw passenger if aboard
      auto passengers = MovementSystem::getContainedUnits(*_gameState, shipIdx);
      for (size_t p = 0; p < passengers.size(); ++p) {
        const auto *passenger = _gameState->getUnit(passengers[p]);
        if (passenger && icons) {
          int pxPos = shipX + 14 + static_cast<int>(p) * 14;
          _unitRenderer.renderVirtual(
              renderer, *icons, tinyFont, *passenger, pxPos, 146,
              sx, sy, false, pal, gameData, humanNation);
        }
      }
    }
  }
}

void EuropeScreen::renderHarborBasin(SDL_Renderer *renderer, float sx,
                                     float sy) {
  const SDL_Color greenCol = getColor(PaletteIndex::TextDarkGreen);
  const SDL_Color yellowCol = getColor(PaletteIndex::StockYellow);
  auto icons =
      _assetManager ? _assetManager->loadSpriteSheet("ICONS.SS") : nullptr;
  const auto *tinyFont =
      _fontManager ? _fontManager->getFont(FontType::Tiny) : nullptr;
  const auto *pal = _fontManager ? _fontManager->getPalette().get() : nullptr;
  const auto *gameData = getGameData().get();
  const auto nation =
      _gameState ? _gameState->getHumanNation() : Colonize::Nation::English;
  const int humanNation = static_cast<int>(nation);

  auto dockedShips = getDockedShipIndices();
  if (dockedShips.empty()) {
    drawTextVirtual("No Ships In Port", 185, 120, greenCol, FontType::Tiny,
                    TextAlign::Center);
    // All 6 cargo hold slots are unavailable/empty, covered with Sprite 122
    // (wooden crate)
    for (int s = 0; s < 6; ++s) {
      SDL_Rect r = getHoldRect(s);
      drawSprite(renderer, "ICONS.SS", 122, r.x, r.y, sx, sy);
    }
    return;
  }

    if (_selectedShipIndex < 0 || std::find(dockedShips.begin(), dockedShips.end(), _selectedShipIndex) == dockedShips.end()) {
        _selectedShipIndex = dockedShips.front();
    }

  const auto *ship = _gameState->getUnit(_selectedShipIndex);
  if (!ship)
    return;

    const auto& gd = resolveGameData();
    std::string loadingLabel = "Loading:";
    auto misc = gd.getLabelSectionLines("MISC");
    if (misc.size() > 23 && !misc[23].empty()) {
        loadingLabel = misc[23] + ":";
    }
    drawTextVirtual(loadingLabel, 182, 120, greenCol, FontType::Tiny, TextAlign::Center);

    std::string shipName = "Ship";
    if (ship->type < gd.getUnits().size()) {
        shipName = gd.getUnits()[ship->type].name;
    }
    drawTextVirtual(shipName, 182, 127, greenCol, FontType::Tiny, TextAlign::Center);

    // Render all docked ships in the harbor
    for (size_t i = 0; i < dockedShips.size() && i < 2; ++i) {
        int sIdx = dockedShips[i];
        const auto* s = _gameState->getUnit(sIdx);
        if (!s) continue;

        int sxPos = 146 + static_cast<int>(i) * 34;
        int syPos = 146;

        if (icons) {
            _unitRenderer.renderVirtual(renderer, *icons, tinyFont,
                                        *s, sxPos, syPos, sx, sy, false, pal, &gd, humanNation);
        }

        // Selected ship is surrounded by rectangle (MS-DOS VICEROY.EXE 0x3151f..0x31576:
        // active focus flashes White <-> SelectionGreen, inactive uses SelectionGreen)
        if (sIdx == _selectedShipIndex) {
            SDL_Rect selRect{sxPos - 1, syPos - 1, 18, 18};
            if (_focusArea == EuropeFocusArea::Ship) {
                bool flash = ((SDL_GetTicks() / 500) % 2) == 0;
                SDL_Color flashColor = flash ? getColor(PaletteIndex::White) : getColor(PaletteIndex::SelectionGreen);
                drawStrokedRect(selRect, flashColor, 1, true);
            } else {
                drawStrokedRect(selRect, getColor(PaletteIndex::SelectionGreen), 1, true);
            }
        }
    }

  int capacity = 0;
  if (ship->type < gd.getUnits().size()) {
    capacity = gd.getUnits()[ship->type].cargo;
  }
  auto contained =
      MovementSystem::getContainedUnits(*_gameState, _selectedShipIndex);
  size_t passengerIdx = 0;

  // 6 Cargo Hold Slots at y = 165 (MS-DOS VICEROY.EXE 0x3159c..0x3169b draws no selection border on cargo holds)
  for (int s = 0; s < 6; ++s) {
    SDL_Rect r = getHoldRect(s);

    if (s >= capacity) {
      drawSprite(renderer, "ICONS.SS", 122, r.x, r.y, sx, sy);
    } else {
      if (ship->cargoHold[s] > 0) {
        int cargoItem = ship->getCargoItem(s);
        drawSprite(renderer, "ICONS.SS", 22 + cargoItem, r.x, r.y, sx, sy);
        drawTextVirtual(std::to_string(ship->cargoHold[s]), r.x + 5, r.y + 7,
                        yellowCol, FontType::Tiny, TextAlign::Center);
      } else if (passengerIdx < contained.size()) {
        int pIdx = contained[passengerIdx++];
        const auto *pu = _gameState->getUnit(pIdx);
        if (pu && icons) {
          _unitRenderer.renderVirtual(
              renderer, *icons, tinyFont, *pu, r.x, r.y, sx, sy,
              false, pal, gameData, humanNation);
        }
      }
    }
  }
}

void EuropeScreen::renderDockColonists(SDL_Renderer *renderer, float sx,
                                       float sy) {
  auto colonists = getDockColonistIndices();
  if (colonists.empty())
    return;
  auto icons =
      _assetManager ? _assetManager->loadSpriteSheet("ICONS.SS") : nullptr;
  const auto *tinyFont =
      _fontManager ? _fontManager->getFont(FontType::Tiny) : nullptr;
  const auto *pal = _fontManager ? _fontManager->getPalette().get() : nullptr;
  const auto &resolvedData = resolveGameData();
  const auto nation =
      _gameState ? _gameState->getHumanNation() : Colonize::Nation::English;
  const int humanNation = static_cast<int>(nation);

  int focusedDockIdx = _selectedDockColonist;
  if (focusedDockIdx < 0 || std::find(colonists.begin(), colonists.end(), focusedDockIdx) == colonists.end()) {
    focusedDockIdx = colonists.front();
  }

  for (size_t i = 0; i < colonists.size(); ++i) {
    const auto *u = _gameState->getUnit(colonists[i]);
    if (!u)
      continue;

    int cx = 233 + static_cast<int>(i) * 14;
    if (static_cast<int>(colonists[i]) == focusedDockIdx) {
      SDL_Rect selRect{cx - 1, 137, 18, 18};
      if (_focusArea == EuropeFocusArea::DockColonist) {
        bool flash = ((SDL_GetTicks() / 500) % 2) == 0;
        SDL_Color flashColor = flash ? getColor(PaletteIndex::White) : getColor(PaletteIndex::SelectionGreen);
        drawStrokedRect(selRect, flashColor, 1, true);
      } else {
        drawStrokedRect(selRect, getColor(PaletteIndex::SelectionGreen), 1, true);
      }
    }
    if (icons) {
      _unitRenderer.renderVirtual(renderer, *icons, tinyFont,
                                 *u, cx, 137, sx, sy, false, pal, &resolvedData, humanNation);
    }
  }
}

void EuropeScreen::renderActionButtons(SDL_Renderer * /*renderer*/,
                                       float /*sx*/, float /*sy*/) {
  const SDL_Color shadowCol =
      getColor(PaletteIndex::InactiveBorder); // Index 57: RGB(64, 88, 164)
  const SDL_Color highlightCol =
      getColor(PaletteIndex::ButtonHighlight); // Index 48: RGB(216, 236, 252)
  const SDL_Color yellowCol =
      getColor(PaletteIndex::NationSpain); // Index 14: Yellow hotkey
  const SDL_Color whiteCol = getColor(PaletteIndex::White);

  auto drawBtn = [&](SDL_Rect r, char hotkey, const std::string &rest) {
    // Draw 1-pixel button borders (top/left shadow, bottom/right highlight)
    drawFilledRect(SDL_Rect{r.x, r.y, r.w, 1}, shadowCol, true);
    drawFilledRect(SDL_Rect{r.x, r.y, 1, r.h}, shadowCol, true);
    drawFilledRect(SDL_Rect{r.x, r.y + r.h - 1, r.w, 1}, highlightCol, true);
    drawFilledRect(SDL_Rect{r.x + r.w - 1, r.y, 1, r.h}, highlightCol, true);

    // Center text horizontally in button
    std::string fullText = std::string(1, hotkey) + rest;
    int textW = measureText(fullText, FontType::Tiny);
    int textX = r.x + (r.w - textW) / 2;
    int textY = r.y + 2;

    std::string hkStr(1, hotkey);
    drawTextVirtual(hkStr, textX, textY, yellowCol, FontType::Tiny,
                    TextAlign::Left);
    int hkW = measureText(hkStr, FontType::Tiny);
    drawTextVirtual(rest, textX + hkW, textY, whiteCol, FontType::Tiny,
                    TextAlign::Left);
  };

  drawBtn(getRecruitButtonRect(), 'R', "ECRUIT");
  drawBtn(getPurchaseButtonRect(), 'P', "URCHASE");
  drawBtn(getTrainButtonRect(), 'T', "RAIN");
}

void EuropeScreen::renderWarehouseBins(SDL_Renderer *renderer, float sx,
                                       float sy) {
  if (!_gameState)
    return;
  const SDL_Color greenBorder =
      getColor(PaletteIndex::SelectionGreen);               // Index 10
  const SDL_Color blackCol = getColor(PaletteIndex::Black); // Index 0
  const SDL_Color whiteCol = getColor(PaletteIndex::White);

  auto icons =
      _assetManager ? _assetManager->loadSpriteSheet("ICONS.SS") : nullptr;

  for (int i = 0; i < 16; ++i) {
    int binX = i * kBinWidth;
    auto cargo = static_cast<Colonize::CargoType>(i);

    // Highlight selected bin (MS-DOS VICEROY.EXE 0x310bf draws SelectionGreen when inactive)
    if (i == _selectedCargoBin) {
      drawStrokedRect(getCommodityBinRect(i), greenBorder, 1, true);
    }

    // Dynamically center cargo icon based on its authentic sprite width in 19px
    // bin
    int sprW = 8;
    if (icons && static_cast<size_t>(22 + i) < icons->getSpriteCount()) {
      sprW = icons->sprites[22 + i].width;
    }
    int iconX = binX + (21 - sprW) / 2;

    drawSprite(renderer, "ICONS.SS", 22 + i, iconX, 181, sx, sy);
    if (isBoycotted(cargo)) {
      // BigRedX (sprite 55, width 8) overlayed on boycotted item
      int redXX = binX + (21 - 8) / 2;
      drawSprite(renderer, "ICONS.SS", 55, redXX, 181, sx, sy);
    }

    // Price text at y = 194: "Bid/Ask" in Black font (centered in 19px bin)
    int bid = getBidPrice(cargo);
    int ask = getAskPrice(cargo);
    std::string priceStr = std::to_string(bid) + "/" + std::to_string(ask);
    drawTextVirtual(priceStr, binX + 10, 194, blackCol, FontType::Tiny,
                    TextAlign::Center);
  }

  // Exit Button text at x = 312, y = 179
  drawTextVirtual("Exit", 312, 179, whiteCol, FontType::Tiny,
                  TextAlign::Center);
}

void EuropeScreen::renderDraggedItem(SDL_Renderer *renderer, float sx,
                                     float sy) {
  int spr = -1;
  if (_dragSource == EuropeDragSource::WarehouseBin) {
    spr = 22 + _dragSourceIndex;
  } else if (_dragSource == EuropeDragSource::ShipCargoHold &&
             _selectedShipIndex >= 0) {
    const auto *ship = _gameState->getUnit(_selectedShipIndex);
    if (ship && ship->cargoHold[_dragSourceIndex] > 0) {
      spr = 22 + ship->getCargoItem(_dragSourceIndex);
    }
  } else if (_dragSource == EuropeDragSource::DockColonist) {
    const auto *u = _gameState->getUnit(_dragSourceIndex);
    if (u)
      spr = EntityRenderer::getUnitSpriteIndex(*u);
  } else if (_dragSource == EuropeDragSource::DockedShip ||
             _dragSource == EuropeDragSource::ExpectedSoonShip ||
             _dragSource == EuropeDragSource::BoundForAmericaShip) {
    const auto *s = _gameState->getUnit(_dragSourceIndex);
    if (s)
      spr = EntityRenderer::getUnitSpriteIndex(*s);
  }

  if (spr >= 0) {
    drawSprite(renderer, "ICONS.SS", spr, _dragCurrentX - 8, _dragCurrentY - 8,
               sx, sy);
  }
}

} // namespace Viceroy
