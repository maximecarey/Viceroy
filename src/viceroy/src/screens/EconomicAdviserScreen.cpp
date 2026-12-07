#include "screens/EconomicAdviserScreen.h"
#include "managers/AssetManager.h"
#include "models/Colony.h"
#include <algorithm>
#include <cstdio>

namespace Viceroy {

EconomicAdviserScreen::EconomicAdviserScreen(const GameState &gameState,
                                             const Colonize::GameData *gameData)
    : _gameState(gameState), _gameData(gameData) {}

std::string EconomicAdviserScreen::getLabel(size_t index,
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

int EconomicAdviserScreen::calculateTotalBuildingUpkeep() const {
  int totalUpkeep = 0;
  const auto humanNation = _gameState.getHumanNation();
  const uint8_t nationIdx = static_cast<uint8_t>(humanNation);

  for (const auto &col : _gameState.getColonies()) {
    if (col.nation != nationIdx)
      continue;

    // Custom House upkeep = 15
    if (Colony::getBuildingTier(col.buildings.customHouse) > 0)
      totalUpkeep += 15;
    // Fort = 10, Fortress = 15
    const int stockadeTier = Colony::getBuildingTier(col.buildings.stockade);
    if (stockadeTier >= 3)
      totalUpkeep += 15;
    else if (stockadeTier == 2)
      totalUpkeep += 10;
    // Magazine = 10, Arsenal = 15
    const int armoryTier = Colony::getBuildingTier(col.buildings.armory);
    if (armoryTier >= 3)
      totalUpkeep += 15;
    else if (armoryTier == 2)
      totalUpkeep += 10;
    // Drydock = 10, Shipyard = 15
    const int docksTier = Colony::getBuildingTier(col.buildings.docks);
    if (docksTier >= 3)
      totalUpkeep += 15;
    else if (docksTier == 2)
      totalUpkeep += 10;
    // Capitol = 20
    if (Colony::getBuildingTier(col.buildings.capitol) > 0)
      totalUpkeep += 20;
    // College = 10, University = 15
    const int schoolTier = Colony::getBuildingTier(col.buildings.schoolhouse);
    if (schoolTier >= 3)
      totalUpkeep += 15;
    else if (schoolTier == 2)
      totalUpkeep += 10;
    // Newspaper = 10
    if (Colony::getBuildingTier(col.buildings.printingPress) >= 2)
      totalUpkeep += 10;
    // Textile Mill = 15
    if (Colony::getBuildingTier(col.buildings.weaversHouse) >= 3)
      totalUpkeep += 15;
    // Cigar Factory = 15
    if (Colony::getBuildingTier(col.buildings.tobacconistsHouse) >= 3)
      totalUpkeep += 15;
    // Rum Factory = 15
    if (Colony::getBuildingTier(col.buildings.rumDistillersHouse) >= 3)
      totalUpkeep += 15;
    // Fur Factory = 15
    if (Colony::getBuildingTier(col.buildings.furTradersHouse) >= 3)
      totalUpkeep += 15;
    // Lumber Mill = 10
    if (Colony::getBuildingTier(col.buildings.carpentersShop) >= 2)
      totalUpkeep += 10;
    // Cathedral = 15
    if (Colony::getBuildingTier(col.buildings.church) >= 2)
      totalUpkeep += 15;
    // Iron Works = 15
    if (Colony::getBuildingTier(col.buildings.blacksmithsHouse) >= 3)
      totalUpkeep += 15;
  }
  return totalUpkeep;
}

void EconomicAdviserScreen::onEnter() {
  Screen::onEnter();
  setBackgroundPicture("REPORT5.PIK");
  if (_assetManager) {
    _assetManager->loadSpriteSheet("ICONS.SS");
  }
}

ScreenResult EconomicAdviserScreen::handleEvent(const SDL_Event &event) {
  if (event.type == SDL_KEYDOWN) {
    SDL_Keycode key = event.key.keysym.sym;
    if (key == SDLK_ESCAPE || key == SDLK_F5) {
      return ScreenResult::PopScreen;
    }
    if (key == SDLK_SPACE || key == SDLK_RETURN || key == SDLK_KP_ENTER) {
      if (_currentPage == 0) {
        _currentPage = 1;
        return ScreenResult::Continue;
      }
      return ScreenResult::PopScreen;
    }
    if (key == SDLK_RIGHT || key == SDLK_PAGEDOWN || key == SDLK_DOWN) {
      _currentPage = 1;
      return ScreenResult::Continue;
    }
    if (key == SDLK_LEFT || key == SDLK_PAGEUP || key == SDLK_UP) {
      _currentPage = 0;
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
      if (_currentPage == 0) {
        _currentPage = 1;
        return ScreenResult::Continue;
      }
      return ScreenResult::PopScreen;
    }
  }
  return ScreenResult::Continue;
}

void EconomicAdviserScreen::render(SDL_Renderer *renderer) {
  Screen::render(renderer);

  const SDL_Color brightYellow = getColor(PaletteIndex::BrightYellow);
  const SDL_Color lightBeige = getColor(PaletteIndex::LightBeige);
  const SDL_Color textGreen = getColor(PaletteIndex::TextGreen);
  const SDL_Color textRed = getColor(PaletteIndex::DeficitRed);
  const SDL_Color darkRed = getColor(PaletteIndex::DarkRed);

  const auto humanNation = _gameState.getHumanNation();

  // Common Title: ECONOMIC ADVISER REPORT (LABELS.TXT 50)
  drawTextVirtual(getLabel(50, "ECONOMIC ADVISER REPORT"), 160, 5, lightBeige,
                  FontType::Tiny, TextAlign::Center);

  if (_currentPage == 0) {
    // ====================================================================
    // Page 1: European Trade (matching DOS Screenshot 3)
    // ====================================================================
    drawTextVirtual(getLabel(206, "European Trade"), 160, 17, brightYellow, FontType::Tiny,
                    TextAlign::Center);

    // Dark red grid lines
    SDL_SetRenderDrawColor(renderer, darkRed.r, darkRed.g, darkRed.b, 255);

    // Header & table rows
    int tableTop = 26;
    int rowH = 9;
    int colX[5] = {66, 110, 168, 226, 298};

    // Horizontal grid lines
    drawLineVirtual(2, tableTop, 298, tableTop, darkRed);
    drawLineVirtual(2, tableTop + 10, 298, tableTop + 10, darkRed);
    for (int i = 0; i < 16; ++i) {
      int ly = tableTop + 10 + (i + 1) * rowH;
      drawLineVirtual(2, ly, 298, ly, darkRed);
    }

    // Vertical grid lines
    for (int c = 0; c < 5; ++c) {
      drawLineVirtual(colX[c], tableTop, colX[c], tableTop + 10 + 16 * rowH,
                      darkRed);
    }

    // Column headers
    drawTextVirtual(getLabel(58, "Tons"), 88, tableTop + 2, brightYellow, FontType::Tiny,
                    TextAlign::Center);
    drawTextVirtual(getLabel(59, "Gold"), 139, tableTop + 2, brightYellow, FontType::Tiny,
                    TextAlign::Center);
    drawTextVirtual(getLabel(203, "Bid Price"), 197, tableTop + 2, brightYellow,
                    FontType::Tiny, TextAlign::Center);
    drawTextVirtual(getLabel(204, "Ask Price"), 262, tableTop + 2, brightYellow,
                    FontType::Tiny, TextAlign::Center);

    static const char *kDefaultCargoNames[16] = {
        "Food",  "Sugar",       "Tobacco", "Cotton", "Furs",   "Lumber",
        "Ore",   "Silver",      "Horses",  "Rum",    "Cigars", "Cloth",
        "Coats", "Trade Goods", "Tools",   "Muskets"};

    for (int i = 0; i < 16; ++i) {
      int ry = tableTop + 11 + i * rowH;
      std::string name = kDefaultCargoNames[i];
      if (_gameData) {
        if (const auto *c = _gameData->getCargoByIndex(i))
          name = c->name;
      }
      drawTextVirtual(name, 4, ry + 1, brightYellow, FontType::Tiny,
                      TextAlign::Left);

      auto cargo = static_cast<Colonize::CargoType>(i);
      const bool boycotted = _gameState.isCargoBoycotted(humanNation, cargo);
      const uint32_t tradedTons = _gameState.getTradeTons(humanNation, cargo);
      const int bidPrice = _gameState.getEuroPrice(humanNation, cargo);
      const int askPrice = bidPrice + 1;

      // Tons & Gold
      if (boycotted) {
        drawTextVirtual("50", 88, ry + 1, textRed, FontType::Tiny,
                        TextAlign::Center);
        drawTextVirtual("1000", 139, ry + 1, textRed, FontType::Tiny,
                        TextAlign::Center);
      } else if (tradedTons > 0) {
        drawTextVirtual(std::to_string(tradedTons), 88, ry + 1, textGreen,
                        FontType::Tiny, TextAlign::Center);
        drawTextVirtual(std::to_string(tradedTons * bidPrice) + "g", 139,
                        ry + 1, textGreen, FontType::Tiny, TextAlign::Center);
      } else {
        drawTextVirtual("0", 88, ry + 1, textGreen, FontType::Tiny,
                        TextAlign::Center);
        drawTextVirtual("0g", 139, ry + 1, textGreen, FontType::Tiny,
                        TextAlign::Center);
      }

      // Bid & Ask Prices
      drawTextVirtual(std::to_string(std::max(1, bidPrice)) + "g", 197, ry + 1,
                      lightBeige, FontType::Tiny, TextAlign::Center);
      drawTextVirtual(std::to_string(std::max(2, askPrice)) + "g", 262, ry + 1,
                      lightBeige, FontType::Tiny, TextAlign::Center);
    }
  } else {
    // ====================================================================
    // Page 2: Cargo in Port (matching DOS Screenshot 4)
    // ====================================================================
    drawTextVirtual(getLabel(207, "Cargo in Port"), 160, 17, brightYellow, FontType::Tiny,
                    TextAlign::Center);

    int tableTop = 26;
    int headerH = 14;
    int rowH = 10;
    int colX0 = 84;
    float colW = 13.2f;

    // Draw horizontal grid lines
    drawLineVirtual(2, tableTop, 298, tableTop, darkRed);
    drawLineVirtual(2, tableTop + headerH, 298, tableTop + headerH, darkRed);

    // Header commodity icons (ICONS.SS sprites 22..37)
    for (int c = 0; c < 16; ++c) {
      int cx = static_cast<int>(colX0 + c * colW);
      drawSprite("ICONS.SS", 22 + c, cx - 1, tableTop + 1);
      drawLineVirtual(cx, tableTop, cx, tableTop + headerH + 10 * rowH,
                      darkRed);
    }
    drawLineVirtual(static_cast<int>(colX0 + 16 * colW), tableTop,
                    static_cast<int>(colX0 + 16 * colW),
                    tableTop + headerH + 10 * rowH, darkRed);

    // Colony rows
    uint8_t natIdx = static_cast<uint8_t>(humanNation);
    int r = 0;
    for (const auto &col : _gameState.getColonies()) {
      if (col.nation != natIdx || r >= 10)
        continue;

      int ry = tableTop + headerH + r * rowH;
      drawLineVirtual(2, ry + rowH, 298, ry + rowH, darkRed);

      // Colony name
      drawTextVirtual(col.name, 4, ry + 1, brightYellow, FontType::Tiny,
                      TextAlign::Left);

      // Cargo quantities
      for (int c = 0; c < 16; ++c) {
        int cx = static_cast<int>(colX0 + c * colW + colW / 2);
        uint16_t qty = col.stock[c];
        SDL_Color qtyCol =
            (qty >= 100) ? getColor(PaletteIndex::StockYellow) : lightBeige;
        drawTextVirtual(std::to_string(qty), cx, ry + 1, qtyCol, FontType::Tiny,
                        TextAlign::Center);
      }
      r++;
    }

    // Draw remaining empty grid rows if few colonies
    for (; r < 10; ++r) {
      int ry = tableTop + headerH + r * rowH;
      drawLineVirtual(2, ry + rowH, 298, ry + rowH, darkRed);
    }
  }

  // Authentic OK Button at bottom right (Screenshot 3 & 4)
  SDL_Rect okRect = {286, 184, 30, 14};
  drawStrokedRect(okRect, darkRed, 1, true);
  drawTextVirtual(getLabel(46, "OK"), 301, 188, brightYellow, FontType::Tiny,
                  TextAlign::Center);
}

} // namespace Viceroy
