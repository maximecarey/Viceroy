#include "screens/NavalAdviserScreen.h"
#include "game/MovementSystem.h"
#include "game/TradeRouteSystem.h"
#include "game/UnitActionSystem.h"
#include "managers/AssetManager.h"
#include <algorithm>
#include <cstdio>

namespace Viceroy {

NavalAdviserScreen::NavalAdviserScreen(const GameState &gameState,
                                       const Colonize::GameData *gameData,
                                       ZoomToUnitCallback onZoomToUnit,
                                       OpenEuropeCallback onOpenEurope)
    : _gameState(gameState), _gameData(gameData),
      _onZoomToUnit(std::move(onZoomToUnit)),
      _onOpenEurope(std::move(onOpenEurope)) {}

std::string NavalAdviserScreen::getLabel(size_t index,
                                         const std::string &fallback) const {
  if (getLabelManager()) {
    std::string s = getLabelManager()->getLabel("MISC", index);
    if (!s.empty())
      return s;
  }
  if (_gameData) {
    const auto *entry = _gameData->getLabels().getEntry("MISC");
    if (entry && index < entry->lines.size()) {
      return entry->lines[index].getPlainText();
    }
  }
  return fallback;
}

void NavalAdviserScreen::onEnter() {
  Screen::onEnter();
  setBackgroundPicture("REPORT7.PIK");
  if (_assetManager) {
    _assetManager->loadSpriteSheet("ICONS.SS");
  }

  _ships.clear();
  const auto humanNation = _gameState.getHumanNation();
  const uint8_t nationIdx = static_cast<uint8_t>(humanNation);

  for (size_t uIdx = 0; uIdx < _gameState.getUnits().size(); ++uIdx) {
    const auto &u = _gameState.getUnits()[uIdx];
    if (u.type == 0xFF || u.owner != nationIdx ||
        UnitActionSystem::isREFUnit(_gameState, u))
      continue;

    // Check if naval unit
    bool isNaval = false;
    if (_gameData) {
      isNaval = MovementSystem::isNavalUnit(*_gameData, u.type);
    } else {
      isNaval = (u.type >= 13 && u.type <= 18);
    }
    if (!isNaval)
      continue;

    ShipRow row;
    row.unitIndex = static_cast<int>(uIdx);
    row.shipType = "Ship";
    row.iconIndex = 6;
    row.isInEurope = false;

    if (_gameData) {
      if (const auto *ut = _gameData->getUnitByIndex(u.type)) {
        row.shipType = ut->name;
        row.iconIndex = static_cast<size_t>(ut->iconIndex);
      }
    }

    // Location & destination
    auto transit = u.getEuropeTransitState();
    if (transit == Colonize::EuropeTransitState::BoundForEurope ||
        transit == Colonize::EuropeTransitState::ExpectedSoonInEurope) {
      row.location = getLabel(60, "High Seas");
      row.destination = "Europe";
    } else if (transit == Colonize::EuropeTransitState::BoundForAmerica ||
               transit == Colonize::EuropeTransitState::ExpectedSoonInAmerica) {
      row.location = getLabel(60, "High Seas");
      row.destination = "New World";
    } else if (transit == Colonize::EuropeTransitState::InPort) {
      std::string homePort = "London";
      if (_gameData) {
        if (const auto *country = _gameData->getCountryByIndex(
                static_cast<int>(_gameState.getHumanNation()))) {
          if (!country->homePort.empty()) {
            homePort = country->homePort;
          }
        }
      }
      row.location = homePort;
      row.destination = u.isDamaged() ? "Repairing" : "In Port";
      row.isInEurope = true;
    } else {
      // Check if in colony
      bool inColony = false;
      for (const auto &col : _gameState.getColonies()) {
        if (col.x == u.x && col.y == u.y) {
          row.location = col.name;
          inColony = true;
          break;
        }
      }
      if (!inColony) {
        char locBuf[32];
        std::snprintf(locBuf, sizeof(locBuf), "(%d, %d)", u.x, u.y);
        row.location = locBuf;
      }
      row.destination = "";
    }

    if (u.order == UnitActionSystem::kOrderTradeRoute) {
      const int routeIdx = u.getTradeRouteIndex();
      if (const auto *route = _gameState.getTradeRoute(routeIdx)) {
        if (route->entries > 0) {
          const int stopIdx = std::min<int>(
              u.getTradeRouteStopIndex(), static_cast<int>(route->entries) - 1);
          const Colonize::GameData emptyGd;
          const Colonize::GameData &refGd = _gameData ? *_gameData : emptyGd;
          const std::string destName = TradeRouteSystem::formatDestinationName(
              _gameState, refGd, u.owner, route->entry[stopIdx].destination);
          row.destination = std::to_string(routeIdx + 1) + " (" + destName + ")";
        }
      }
    }

    // Cargo contents
    std::string cargoStr;
    int holdsUsed = 0;
    uint8_t cargoTypes[6] = {
        static_cast<uint8_t>(u.cargoItem0), static_cast<uint8_t>(u.cargoItem1),
        static_cast<uint8_t>(u.cargoItem2), static_cast<uint8_t>(u.cargoItem3),
        static_cast<uint8_t>(u.cargoItem4), static_cast<uint8_t>(u.cargoItem5)};
    const int activeHolds = u.getActiveCommodityHoldCount();
    for (int h = 0; h < activeHolds; ++h) {
      if (u.cargoHold[h] > 0) {
        holdsUsed++;
        row.cargoSprites.push_back(22 + (cargoTypes[h] & 0x0F));
        std::string cargoName = "Goods";
        if (_gameData) {
          if (const auto *c = _gameData->getCargoByIndex(cargoTypes[h])) {
            cargoName = c->name;
          }
        }
        if (!cargoStr.empty())
          cargoStr += ", ";
        cargoStr += std::to_string(u.cargoHold[h]) + " " + cargoName;
      }
    }
    if (holdsUsed == 0) {
      cargoStr = "Empty";
    }
    row.cargoSummary = cargoStr;

    int pageRow = static_cast<int>(_ships.size() % kRowsPerPage);
    row.clickRect = SDL_Rect{2, 38 + pageRow * 20, 312, 20};

    _ships.push_back(row);
  }
}

ScreenResult NavalAdviserScreen::handleEvent(const SDL_Event &event) {
  if (event.type == SDL_KEYDOWN) {
    SDL_Keycode key = event.key.keysym.sym;
    if (key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_KP_ENTER ||
        key == SDLK_SPACE || key == SDLK_F7) {
      return ScreenResult::PopScreen;
    }
    if (key == SDLK_RIGHT || key == SDLK_PAGEDOWN || key == SDLK_DOWN) {
      if ((_currentPage + 1) * kRowsPerPage < static_cast<int>(_ships.size())) {
        _currentPage++;
      } else {
        _currentPage = 0;
      }
      return ScreenResult::Continue;
    }
    if (key == SDLK_LEFT || key == SDLK_PAGEUP || key == SDLK_UP) {
      if (_currentPage > 0) {
        _currentPage--;
      }
      return ScreenResult::Continue;
    }
  } else if (event.type == SDL_MOUSEBUTTONDOWN &&
             event.button.button == SDL_BUTTON_LEFT) {
    float sx = getScaleX();
    float sy = getScaleY();
    int vx =
        (sx > 0.0f) ? static_cast<int>(event.button.x / sx) : event.button.x;
    int vy =
        (sy > 0.0f) ? static_cast<int>(event.button.y / sy) : event.button.y;
    // OK Button (280..318, 180..200)
    if (vx >= 280 && vx <= 318 && vy >= 180 && vy <= 200) {
      return ScreenResult::PopScreen;
    }
    // Click on ship row to zoom
    int startIdx = _currentPage * kRowsPerPage;
    int endIdx =
        std::min(static_cast<int>(_ships.size()), startIdx + kRowsPerPage);
    for (int i = startIdx; i < endIdx; ++i) {
      const auto &ship = _ships[i];
      if (vx >= ship.clickRect.x && vx <= ship.clickRect.x + ship.clickRect.w &&
          vy >= ship.clickRect.y && vy <= ship.clickRect.y + ship.clickRect.h) {
        if (ship.isInEurope && _onOpenEurope) {
          _onOpenEurope();
        } else if (_onZoomToUnit) {
          _onZoomToUnit(ship.unitIndex);
        }
        return ScreenResult::PopScreen;
      }
    }
  }
  return ScreenResult::Continue;
}

void NavalAdviserScreen::render(SDL_Renderer *renderer) {
  Screen::render(renderer);

  const SDL_Color titleColor = getColor(PaletteIndex::LightBeige);
  const SDL_Color brightYellow = getColor(PaletteIndex::BrightYellow);
  const SDL_Color darkRed = getColor(PaletteIndex::DarkRed);

  // Title: NAVAL ADVISER REPORT (LABELS.TXT 52)
  drawTextVirtual(getLabel(52, "NAVAL ADVISER REPORT"), 160, 5, titleColor,
                  FontType::Tiny, TextAlign::Center);

  // Red Grid Lines matching DOS Screenshot 7
  int tableTop = 24;
  int headerH = 14;
  int rowH = 20;

  drawLineVirtual(2, tableTop, 314, tableTop, darkRed);
  drawLineVirtual(2, tableTop + headerH, 314, tableTop + headerH, darkRed);
  for (int r = 1; r <= 7; ++r) {
    drawLineVirtual(2, tableTop + headerH + r * rowH, 314,
                    tableTop + headerH + r * rowH, darkRed);
  }

  // Vertical column grid lines
  drawLineVirtual(2, tableTop, 2, tableTop + headerH + 7 * rowH, darkRed);
  drawLineVirtual(80, tableTop, 80, tableTop + headerH + 7 * rowH, darkRed);
  drawLineVirtual(160, tableTop, 160, tableTop + headerH + 7 * rowH, darkRed);
  drawLineVirtual(240, tableTop, 240, tableTop + headerH + 7 * rowH, darkRed);
  drawLineVirtual(314, tableTop, 314, tableTop + headerH + 7 * rowH, darkRed);

  // Header labels
  drawTextVirtual(getLabel(61, "Ship"), 41, tableTop + 3, brightYellow, FontType::Tiny,
                  TextAlign::Center);
  drawTextVirtual(getLabel(62, "Cargo"), 120, tableTop + 3, brightYellow, FontType::Tiny,
                  TextAlign::Center);
  drawTextVirtual(getLabel(63, "Location"), 200, tableTop + 3, brightYellow, FontType::Tiny,
                  TextAlign::Center);
  drawTextVirtual(getLabel(64, "Destination"), 277, tableTop + 3, brightYellow,
                  FontType::Tiny, TextAlign::Center);

  const int humanIdx = std::clamp(_gameState.getHumanPlayerIndex(), 0, 3);
  const size_t flagSprite = static_cast<size_t>(118 + humanIdx);

  int startIdx = _currentPage * kRowsPerPage;
  int endIdx =
      std::min(static_cast<int>(_ships.size()), startIdx + kRowsPerPage);

  for (int i = startIdx; i < endIdx; ++i) {
    auto &ship = _ships[i];
    int pageRow = i - startIdx;
    int rowY = tableTop + headerH + pageRow * rowH;
    ship.clickRect = SDL_Rect{2, rowY, 312, rowH};

    // 1. Ship Column: Flag + Ship Sprite + Type Name
    drawSprite("ICONS.SS", flagSprite, 6, rowY + 2);
    drawSprite("ICONS.SS", ship.iconIndex, 10, rowY + 3);
    drawTextVirtual(ship.shipType, 26, rowY + 6, brightYellow, FontType::Tiny,
                    TextAlign::Left);

    // 2. Cargo Column: Cargo icons drawn side-by-side
    int cx = 86;
    for (int spr : ship.cargoSprites) {
      drawSprite("ICONS.SS", spr, cx, rowY + 3);
      cx += 12;
    }

    // 3. Location Column
    drawTextVirtual(ship.location, 200, rowY + 6, brightYellow, FontType::Tiny,
                    TextAlign::Center);

    // 4. Destination Column
    drawTextVirtual(ship.destination, 277, rowY + 6, brightYellow,
                    FontType::Tiny, TextAlign::Center);
  }

  // Authentic OK Button at bottom right
  SDL_Rect okRect = {286, 184, 30, 14};
  drawStrokedRect(okRect, darkRed, 1, true);
  drawTextVirtual(getLabel(46, "OK"), 301, 188, brightYellow, FontType::Tiny,
                  TextAlign::Center);
}

} // namespace Viceroy
