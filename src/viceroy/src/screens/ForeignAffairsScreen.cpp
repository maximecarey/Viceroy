#include "screens/ForeignAffairsScreen.h"
#include "game/CombatSystem.h"
#include "managers/AssetManager.h"
#include <algorithm>
#include <cstdio>

namespace Viceroy {

ForeignAffairsScreen::ForeignAffairsScreen(const GameState &gameState,
                                           const Colonize::GameData *gameData)
    : _gameState(gameState), _gameData(gameData) {}

std::string ForeignAffairsScreen::getLabel(size_t index,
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

void ForeignAffairsScreen::onEnter() {
  Screen::onEnter();
  setBackgroundPicture("REPORT8.PIK");
  if (_assetManager) {
    _assetManager->loadSpriteSheet("ICONS.SS");
    _assetManager->loadSpriteSheet("MYR0.SS");
    _assetManager->loadSpriteSheet("MYR1.SS");
    _assetManager->loadSpriteSheet("MYR2.SS");
    _assetManager->loadSpriteSheet("MYR3.SS");
  }

  const auto humanNation = _gameState.getHumanNation();
  const uint8_t humanIdx = static_cast<uint8_t>(humanNation);
  _hasJanDeWitt = _gameState.hasFoundingFather(
      humanIdx, Colonize::FoundingFatherId::JanDeWitt);

  _rivals.clear();
  for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
    if (n == static_cast<int>(humanNation))
      continue;

    RivalPowerData data{};
    data.nationIndex = n;
    data.countryName = _gameState.getPlayer(n).country;
    data.leaderName = _gameState.getPlayer(n).name;
    if (data.countryName.empty() && _gameData &&
        n < static_cast<int>(_gameData->getCountries().size())) {
      data.countryName = _gameData->getCountries()[n].name;
    }

    // War status from unified MS-DOS diplomacy/combat state
    data.isAtWar = CombatSystem::isAtWar(
        _gameState, static_cast<uint8_t>(humanIdx), static_cast<uint8_t>(n));

    // Colony and population census
    int colCount = 0;
    int popTotal = 0;
    for (const auto &col : _gameState.getColonies()) {
      if (col.nation == static_cast<uint8_t>(n)) {
        colCount++;
        popTotal += col.population;
      }
    }
    data.colonyCount = colCount;
    data.population = popTotal;

    // Units census
    int milCount = 0;
    int navCount = 0;
    int merchCount = 0;
    for (const auto &u : _gameState.getUnits()) {
      if (u.type == 0xFF || u.owner != static_cast<uint8_t>(n))
        continue;
      const auto ut = static_cast<Colonize::UnitType>(u.type);
      if (ut == Colonize::UnitType::Soldier ||
          ut == Colonize::UnitType::Dragoon ||
          ut == Colonize::UnitType::ToryRegular ||
          ut == Colonize::UnitType::ToryCavalry ||
          ut == Colonize::UnitType::ContinentalArmy ||
          ut == Colonize::UnitType::ContinentalCavalry ||
          ut == Colonize::UnitType::Artillery) {
        milCount++;
      } else if (ut == Colonize::UnitType::Privateer ||
                 ut == Colonize::UnitType::Frigate ||
                 ut == Colonize::UnitType::ManOWar) {
        navCount++;
      } else if (ut == Colonize::UnitType::Caravel ||
                 ut == Colonize::UnitType::Merchantman ||
                 ut == Colonize::UnitType::Galleon) {
        merchCount++;
      }
    }
    data.militaryCount = milCount;
    data.navalCount = navCount;
    data.merchantCount = merchCount;

    _rivals.push_back(data);
  }
}

ScreenResult ForeignAffairsScreen::handleEvent(const SDL_Event &event) {
  if (event.type == SDL_KEYDOWN) {
    SDL_Keycode key = event.key.keysym.sym;
    if (key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_KP_ENTER ||
        key == SDLK_SPACE || key == SDLK_F8) {
      return ScreenResult::PopScreen;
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
  }
  return ScreenResult::Continue;
}

void ForeignAffairsScreen::render(SDL_Renderer *renderer) {
  Screen::render(renderer);

  const SDL_Color titleColor = getColor(PaletteIndex::LightBeige);
  const SDL_Color brightYellow = getColor(PaletteIndex::BrightYellow);
  const SDL_Color darkRed = getColor(PaletteIndex::DarkRed);

  // Title: FOREIGN AFFAIRS REPORT (LABELS.TXT 93)
  drawTextVirtual(getLabel(93, "FOREIGN AFFAIRS REPORT"), 160, 5, titleColor,
                  FontType::Tiny, TextAlign::Center);

  // 4 European Nations Blocks matching DOS Screenshot 8
  int blockH = 39;
  int topY = 16;

  for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
    int y0 = topY + n * blockH;
    drawLineVirtual(2, y0, 314, y0, darkRed);

    std::string leaderName = _gameState.getPlayer(n).name;
    std::string countryName = _gameState.getPlayer(n).country;
    if (countryName.empty() && _gameData &&
        n < static_cast<int>(_gameData->getCountries().size())) {
      countryName = _gameData->getCountries()[n].name;
    }
    if (leaderName.empty()) {
      static const char *kDefaultLeaders[4] = {"Werfv", "Jacques Cartier",
                                               "Christopher Columbus",
                                               "Michiel De Ruyter"};
      leaderName = kDefaultLeaders[n];
    }

    // Leader's Country header
    std::string header = leaderName + "'s " + countryName + ":";
    drawTextVirtual(header, 4, y0 + 2, brightYellow, FontType::Tiny,
                    TextAlign::Left);

    // Census
    int colCount = 0;
    int popTotal = 0;
    int solTotal = 0;
    for (const auto &col : _gameState.getColonies()) {
      if (col.nation == static_cast<uint8_t>(n)) {
        colCount++;
        popTotal += col.population;
        int sol = (col.rebelDivisor > 0)
                      ? (col.rebelDividend * 100 / col.rebelDivisor)
                      : 0;
        solTotal += sol;
      }
    }
    int avgPop = (colCount > 0) ? (popTotal / colCount) : 0;
    int avgSol = (colCount > 0) ? (solTotal / colCount) : 0;
    int rebels = (popTotal * avgSol + 50) / 100;
    int tories = std::max(0, popTotal - rebels);

    // Units
    int milCount = 0;
    int navCount = 0;
    int merchCount = 0;
    for (const auto &u : _gameState.getUnits()) {
      if (u.type == 0xFF || u.owner != static_cast<uint8_t>(n))
        continue;
      const auto ut = static_cast<Colonize::UnitType>(u.type);
      if (ut == Colonize::UnitType::Soldier ||
          ut == Colonize::UnitType::Dragoon ||
          ut == Colonize::UnitType::ToryRegular ||
          ut == Colonize::UnitType::ToryCavalry ||
          ut == Colonize::UnitType::ContinentalArmy ||
          ut == Colonize::UnitType::ContinentalCavalry ||
          ut == Colonize::UnitType::Artillery) {
        milCount += 5; // power score representation
      } else if (ut == Colonize::UnitType::Privateer ||
                 ut == Colonize::UnitType::Frigate ||
                 ut == Colonize::UnitType::ManOWar) {
        navCount += 8;
      } else if (ut == Colonize::UnitType::Caravel ||
                 ut == Colonize::UnitType::Merchantman ||
                 ut == Colonize::UnitType::Galleon) {
        merchCount += 4;
      }
    }

    // Row 1: Colonies, Average Colony, Population
    char buf1[96];
    std::snprintf(buf1, sizeof(buf1),
                  "Colonies: %-4d    Average Colony: %-4d    Population: %-4d",
                  colCount, avgPop, popTotal);
    drawTextVirtual(buf1, 4, y0 + 10, brightYellow, FontType::Tiny,
                    TextAlign::Left);

    // Row 2: Military Power, Naval Power, Merchant Marine
    char buf2[96];
    std::snprintf(
        buf2, sizeof(buf2),
        "Military Power: %-4d    Naval Power: %-4d    Merchant Marine: %-4d",
        milCount, navCount, merchCount);
    drawTextVirtual(buf2, 4, y0 + 18, brightYellow, FontType::Tiny,
                    TextAlign::Left);

    // Row 3: Relations with other countries
    std::string relationStr;
    for (int o = 0; o < Colonize::NUM_NATIONS; ++o) {
      if (o == n)
        continue;
      uint8_t diplo = _gameState.getPlayer(n).diplomacy;
      bool atWar = (diplo & (1 << o)) != 0;
      std::string oName = _gameState.getPlayer(o).country;
      if (oName.empty() && _gameData &&
          o < static_cast<int>(_gameData->getCountries().size())) {
        oName = _gameData->getCountries()[o].name;
      }
      if (!relationStr.empty())
        relationStr += "    ";
      relationStr += oName + ": " + (atWar ? "War" : "Peace");
      break; // Show primary contact country matching Screenshot 8
    }
    if (!relationStr.empty()) {
      drawTextVirtual(relationStr, 4, y0 + 26, brightYellow, FontType::Tiny,
                      TextAlign::Left);
    }

    // Row 4: Rebels, Tories
    char buf4[96];
    const std::string rebelsLbl = getLabel(86, "Rebels");
    const std::string toriesLbl = getLabel(87, "Tories");
    std::snprintf(buf4, sizeof(buf4), "%s: %-4d    %s: %-4d",
                  rebelsLbl.c_str(), rebels, toriesLbl.c_str(), tories);
    drawTextVirtual(buf4, 4, y0 + 34, brightYellow, FontType::Tiny,
                    TextAlign::Left);
  }

  drawLineVirtual(2, topY + 4 * blockH, 314, topY + 4 * blockH, darkRed);

  // Authentic OK Button at bottom right (Screenshot 8)
  SDL_Rect okRect = {286, 184, 30, 14};
  drawStrokedRect(okRect, darkRed, 1, true);
  drawTextVirtual(getLabel(46, "OK"), 301, 188, brightYellow, FontType::Tiny,
                  TextAlign::Center);
}

} // namespace Viceroy
