#include "screens/ColonyAdviserScreen.h"
#include "managers/AssetManager.h"
#include "models/Colony.h"
#include <algorithm>
#include <cstdio>

namespace Viceroy {

ColonyAdviserScreen::ColonyAdviserScreen(const GameState &gameState,
                                         const Colonize::GameData *gameData,
                                         ZoomToColonyCallback onZoomToColony)
    : _gameState(gameState), _gameData(gameData),
      _onZoomToColony(std::move(onZoomToColony)) {}

std::string ColonyAdviserScreen::getLabel(size_t index,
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

void ColonyAdviserScreen::onEnter() {
  Screen::onEnter();
  setBackgroundPicture("REPORT6.PIK");
  if (_assetManager) {
    _assetManager->loadSpriteSheet("ICONS.SS");
  }

  _rows.clear();
  const auto humanNation = _gameState.getHumanNation();
  const uint8_t nationIdx = static_cast<uint8_t>(humanNation);
  const bool hasBolivar = _gameState.hasFoundingFather(
      nationIdx, Colonize::FoundingFatherId::SimonBolivar);

  for (size_t cIdx = 0; cIdx < _gameState.getColonies().size(); ++cIdx) {
    const auto &col = _gameState.getColonies()[cIdx];
    if (col.nation != nationIdx)
      continue;

    ColonyRow row;
    row.colonyIndex = static_cast<int>(cIdx);
    row.name = col.name;
    row.population = col.population;
    row.foodStock = col.stock[0];

    // Food calculation
    int foodProduced = 0;
    for (int i = 0; i < col.population && i < 32; ++i) {
      if (col.occupation[i] == 0 ||
          col.occupation[i] == 8) { // Farmer or Fisherman
        const bool isExpert =
            (col.profession[i] ==
                 static_cast<uint8_t>(Colonize::Profession::ExpertFarmer) ||
             col.profession[i] ==
                 static_cast<uint8_t>(Colonize::Profession::ExpertFisherman));
        foodProduced += isExpert ? 6 : 3;
      }
    }
    // Center tile base food
    foodProduced += 2;
    int foodConsumed = col.population * 2;
    row.foodDelta = foodProduced - foodConsumed;

    // Sons of Liberty
    int sol = (col.rebelDivisor > 0)
                  ? static_cast<int>(col.rebelDividend * 100 / col.rebelDivisor)
                  : 0;
    if (hasBolivar)
      sol += 20;
    row.solPercent = std::clamp(sol, 0, 100);

    // Building / Construction
    row.buildingName = "(No Production)";
    row.turnsRemaining = -1;

    if (col.buildingInProduction != 0xFF) {
      int cost = 40;
      if (_gameData &&
          col.buildingInProduction < _gameData->getBuildings().size()) {
        const auto *b = &_gameData->getBuildings()[col.buildingInProduction];
        row.buildingName = b->name;
        cost = b->cost;
      } else {
        row.buildingName = "Building";
      }

      // Estimate hammer production
      int hammersPerTurn = 1;
      for (int i = 0; i < col.population && i < 32; ++i) {
        if (col.occupation[i] == 13) { // Carpenter
          const bool isExpert =
              (col.profession[i] ==
               static_cast<uint8_t>(Colonize::Profession::MasterCarpenter));
          hammersPerTurn += isExpert ? 6 : 3;
        }
      }
      int remainingCost = std::max(0, cost - col.hammers);
      row.turnsRemaining =
          (hammersPerTurn > 0)
              ? (remainingCost + hammersPerTurn - 1) / hammersPerTurn
              : 99;
    }

    // Building tiers & press
    const int stockadeTier = Colony::getBuildingTier(col.buildings.stockade);
    if (stockadeTier >= 3)
      row.buildingTier = 2; // Fortress
    else if (stockadeTier == 2)
      row.buildingTier = 1; // Fort
    else if (stockadeTier == 1)
      row.buildingTier = 0; // Stockade
    else
      row.buildingTier = 3; // Basic unfortified

    row.pressTier = std::min(2, Colony::getBuildingTier(col.buildings.printingPress));

    // Bells per turn & town hall workers
    int bells = 1;
    for (int i = 0; i < col.population && i < 32; ++i) {
      if (col.occupation[i] == 17) { // Statesman / bell producer
        const bool isExpert =
            (col.profession[i] ==
             static_cast<uint8_t>(Colonize::Profession::ElderStatesman));
        bells += isExpert ? 6 : 3;
        TownHallWorker worker;
        worker.profession = col.profession[i];
        worker.spriteIndex = isExpert ? 98 : 100;
        row.townHallWorkers.push_back(worker);
      }
    }
    if (row.pressTier == 2)
      bells *= 2;
    else if (row.pressTier == 1)
      bells = (bells * 3) / 2;
    row.bellsPerTurn = bells;

    // Garrison units stationed at this colony
    for (size_t uIdx = 0; uIdx < _gameState.getUnits().size(); ++uIdx) {
      const auto &u = _gameState.getUnits()[uIdx];
      if (u.type == 0xFF || u.isInEuropeOrTransit() || u.owner != nationIdx)
        continue;
      if (u.x == col.x && u.y == col.y) {
        auto ut = static_cast<Colonize::UnitType>(u.type);
        if (ut == Colonize::UnitType::Soldier ||
            ut == Colonize::UnitType::Dragoon ||
            ut == Colonize::UnitType::Artillery ||
            ut == Colonize::UnitType::ContinentalArmy ||
            ut == Colonize::UnitType::ContinentalCavalry ||
            ut == Colonize::UnitType::ToryRegular ||
            ut == Colonize::UnitType::ToryCavalry) {
          GarrisonUnit g;
          g.unitIndex = static_cast<int>(uIdx);
          g.type = u.type;
          g.spriteIndex = 74;
          if (ut == Colonize::UnitType::Dragoon ||
              ut == Colonize::UnitType::ContinentalCavalry ||
              ut == Colonize::UnitType::ToryCavalry) {
            g.spriteIndex = 76;
          } else if (ut == Colonize::UnitType::Artillery) {
            g.spriteIndex = 9;
          }
          g.fortified = (u.order == 5 || u.order == 6);
          row.garrisons.push_back(g);
        }
      }
    }

    int pageRow = static_cast<int>(_rows.size() % kRowsPerPage);
    row.clickRect = SDL_Rect{4, 30 + pageRow * 20 - 2, 296, 18};
    _rows.push_back(row);
  }
}

ScreenResult ColonyAdviserScreen::handleEvent(const SDL_Event &event) {
  if (event.type == SDL_KEYDOWN) {
    SDL_Keycode key = event.key.keysym.sym;
    if (key == SDLK_ESCAPE || key == SDLK_F6) {
      return ScreenResult::PopScreen;
    }
    if (key == SDLK_SPACE || key == SDLK_RETURN || key == SDLK_KP_ENTER) {
      if (_adviserMode == 0) {
        _adviserMode = 1;
        return ScreenResult::Continue;
      }
      return ScreenResult::PopScreen;
    }
    if (key == SDLK_RIGHT || key == SDLK_PAGEDOWN || key == SDLK_DOWN) {
      if ((_currentPage + 1) * kRowsPerPage < static_cast<int>(_rows.size())) {
        _currentPage++;
      } else {
        _adviserMode = 1;
      }
      return ScreenResult::Continue;
    }
    if (key == SDLK_LEFT || key == SDLK_PAGEUP || key == SDLK_UP) {
      if (_currentPage > 0) {
        _currentPage--;
      } else {
        _adviserMode = 0;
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
      if (_adviserMode == 0) {
        _adviserMode = 1;
        return ScreenResult::Continue;
      }
      return ScreenResult::PopScreen;
    }
    // Click on colony row to zoom
    int startIdx = _currentPage * kRowsPerPage;
    int endIdx =
        std::min(static_cast<int>(_rows.size()), startIdx + kRowsPerPage);
    for (int i = startIdx; i < endIdx; ++i) {
      const auto &row = _rows[i];
      if (vx >= row.clickRect.x && vx <= row.clickRect.x + row.clickRect.w &&
          vy >= row.clickRect.y && vy <= row.clickRect.y + row.clickRect.h) {
        if (_onZoomToColony) {
          _onZoomToColony(row.colonyIndex);
        }
        return ScreenResult::PopScreen;
      }
    }
  }
  return ScreenResult::Continue;
}

void ColonyAdviserScreen::render(SDL_Renderer *renderer) {
  Screen::render(renderer);

  const SDL_Color titleColor = getColor(PaletteIndex::LightBeige);
  const SDL_Color brightYellow = getColor(PaletteIndex::BrightYellow);
  const SDL_Color textWhite = getColor(PaletteIndex::White);
  const SDL_Color darkRed = getColor(PaletteIndex::DarkRed);

  // Title: COLONY ADVISER REPORT (LABELS.TXT 51)
  drawTextVirtual(getLabel(51, "COLONY ADVISER REPORT"), 160, 5, titleColor,
                  FontType::Tiny, TextAlign::Center);

  int startIdx = _currentPage * kRowsPerPage;
  int endIdx =
      std::min(static_cast<int>(_rows.size()), startIdx + kRowsPerPage);

  const int humanIdx = std::clamp(_gameState.getHumanPlayerIndex(), 0, 3);
  const size_t flagSprite = static_cast<size_t>(118 + humanIdx);

  if (_adviserMode == 0) {
    // ====================================================================
    // Page 1: Military Garrisons (matching DOS Screenshot 5)
    // ====================================================================
    drawTextVirtual(getLabel(208, "Military Garrisons"), 160, 17, brightYellow, FontType::Tiny,
                    TextAlign::Center);

    for (int i = startIdx; i < endIdx; ++i) {
      auto &row = _rows[i];
      int pageRow = i - startIdx;
      int rowY = 30 + pageRow * 20;
      row.clickRect = SDL_Rect{4, rowY - 2, 296, 18};

      // 1. Colony Icon & Flag with Population
      drawSprite("ICONS.SS", row.buildingTier, 6, rowY + 1);
      drawSprite("ICONS.SS", flagSprite, 14, rowY - 5);
      drawTextVirtual(std::to_string(row.population), 21, rowY + 1, textWhite,
                      FontType::Tiny, TextAlign::Center);

      // 2. Colony Name
      drawTextVirtual(row.name, 36, rowY + 3, brightYellow, FontType::Tiny,
                      TextAlign::Left);

      // 3. Stationed Military Units
      int gx = 110;
      for (const auto &g : row.garrisons) {
        drawSprite("ICONS.SS", g.spriteIndex, gx, rowY);
        drawSprite("ICONS.SS", flagSprite, gx + 2, rowY - 6);
        if (g.fortified) {
          drawTextVirtual("F", gx + 6, rowY - 5, getColor(PaletteIndex::Black),
                          FontType::Tiny, TextAlign::Center);
        }
        gx += 16;
      }
    }
  } else {
    // ====================================================================
    // Page 2: Sons of Liberty (matching DOS Screenshot 6)
    // ====================================================================
    drawTextVirtual(getLabel(209, "Sons of Liberty"), 160, 17, brightYellow, FontType::Tiny,
                    TextAlign::Center);

    for (int i = startIdx; i < endIdx; ++i) {
      auto &row = _rows[i];
      int pageRow = i - startIdx;
      int rowY = 30 + pageRow * 20;
      row.clickRect = SDL_Rect{4, rowY - 2, 296, 18};

      // 1. Colony Icon & Flag with Population
      drawSprite("ICONS.SS", row.buildingTier, 6, rowY + 1);
      drawSprite("ICONS.SS", flagSprite, 14, rowY - 5);
      drawTextVirtual(std::to_string(row.population), 21, rowY + 1, textWhite,
                      FontType::Tiny, TextAlign::Center);

      // 2. Colony Name
      drawTextVirtual(row.name, 36, rowY + 3, brightYellow, FontType::Tiny,
                      TextAlign::Left);

      // 3. Rebel Flag (ICONS.SS sprite 130) & Percentage
      drawSprite("ICONS.SS", 130, 110, rowY);
      drawTextVirtual(std::to_string(row.solPercent) + "%", 128, rowY + 3,
                      brightYellow, FontType::Tiny, TextAlign::Left);

      // 4. Press / Newspaper name
      if (row.pressTier == 2) {
        std::string newsName = "Newspaper";
        if (_gameData && _gameData->getBuildings().size() > 21) {
          newsName = _gameData->getBuildings()[21].name;
        }
        drawTextVirtual(newsName, 152, rowY + 3, brightYellow,
                        FontType::Tiny, TextAlign::Left);
      } else if (row.pressTier == 1) {
        drawTextVirtual(getLabel(202, "Press"), 152, rowY + 3, brightYellow, FontType::Tiny,
                        TextAlign::Left);
      }

      // 5. Liberty Bell icon (ICONS.SS 62) & Bells per turn
      drawSprite("ICONS.SS", 62, 210, rowY);
      drawTextVirtual(std::to_string(row.bellsPerTurn), 224, rowY + 3,
                      brightYellow, FontType::Tiny, TextAlign::Left);

      // 6. Town Hall Workers (Elder Statesman / Free Colonist)
      int wx = 250;
      for (const auto &w : row.townHallWorkers) {
        drawSprite("ICONS.SS", w.spriteIndex, wx, rowY);
        wx += 12;
      }
    }
  }

  // Authentic OK Button at bottom right (Screenshot 5 & 6)
  SDL_Rect okRect = {286, 184, 30, 14};
  drawStrokedRect(okRect, darkRed, 1, true);
  drawTextVirtual(getLabel(46, "OK"), 301, 188, brightYellow, FontType::Tiny,
                  TextAlign::Center);
}

} // namespace Viceroy
