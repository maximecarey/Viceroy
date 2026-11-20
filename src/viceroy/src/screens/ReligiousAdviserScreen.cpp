#include "screens/ReligiousAdviserScreen.h"
#include "managers/AssetManager.h"
#include "models/Colony.h"
#include "rendering/EntityRenderer.h"
#include <algorithm>
#include <cstdio>

namespace Viceroy {

ReligiousAdviserScreen::ReligiousAdviserScreen(
    const GameState &gameState, const Colonize::GameData *gameData,
    ZoomToColonyCallback onZoomToColony)
    : _gameState(gameState), _gameData(gameData),
      _onZoomToColony(std::move(onZoomToColony)) {}

std::string
ReligiousAdviserScreen::getLabel(size_t index,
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

void ReligiousAdviserScreen::onEnter() {
  Screen::onEnter();
  setBackgroundPicture("REPORT2.PIK");
  if (_assetManager) {
    _assetManager->loadSpriteSheet("ICONS.SS");
    _assetManager->loadSpriteSheet("BUILDING.SS");
  }

  _colonyEntries.clear();
  const auto humanNation = _gameState.getHumanNation();
  const uint8_t nationIdx = static_cast<uint8_t>(humanNation);

  for (size_t cIdx = 0; cIdx < _gameState.getColonies().size(); ++cIdx) {
    const auto &col = _gameState.getColonies()[cIdx];
    if (col.nation != nationIdx)
      continue;

    ColonyChurchEntry entry;
    entry.colonyIndex = static_cast<int>(cIdx);
    entry.colonyName = col.name;
    entry.buildingTier =
        (col.buildings.church == 2) ? 2 : ((col.buildings.church == 1) ? 1 : 0);

    int preacherCount = 0;
    int crossProd =
        (entry.buildingTier == 2) ? 6 : ((entry.buildingTier == 1) ? 3 : 1);
    for (int i = 0; i < col.population && i < 32; ++i) {
      if (col.occupation[i] == 16) { // Preacher job
        preacherCount++;
        const bool isExpert =
            (col.profession[i] ==
             static_cast<uint8_t>(Colonize::Profession::FirebrandPreacher));
        crossProd += isExpert ? 6 : 3;
      }
    }
    entry.preachersCount = preacherCount;
    entry.crossesPerTurn = crossProd;
    int rowIdx = static_cast<int>(_colonyEntries.size());
    entry.clickRect = SDL_Rect{24, 114 + rowIdx * 12 - 2, 272, 11};
    _colonyEntries.push_back(entry);
  }
}

ScreenResult ReligiousAdviserScreen::handleEvent(const SDL_Event &event) {
  if (event.type == SDL_KEYDOWN) {
    SDL_Keycode key = event.key.keysym.sym;
    if (key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_KP_ENTER ||
        key == SDLK_SPACE || key == SDLK_F2) {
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
    // OK Button (286..316, 184..198)
    if (vx >= 280 && vx <= 318 && vy >= 180 && vy <= 200) {
      return ScreenResult::PopScreen;
    }
    // Click on colony entry to zoom
    for (const auto &entry : _colonyEntries) {
      if (vx >= entry.clickRect.x &&
          vx <= entry.clickRect.x + entry.clickRect.w &&
          vy >= entry.clickRect.y &&
          vy <= entry.clickRect.y + entry.clickRect.h) {
        if (_onZoomToColony) {
          _onZoomToColony(entry.colonyIndex);
        }
        return ScreenResult::PopScreen;
      }
    }
  }
  return ScreenResult::Continue;
}

void ReligiousAdviserScreen::render(SDL_Renderer *renderer) {
  Screen::render(renderer);

  const SDL_Color titleColor = getColor(PaletteIndex::LightBeige);
  const SDL_Color brightYellow = getColor(PaletteIndex::BrightYellow);
  const SDL_Color darkRed = getColor(PaletteIndex::DarkRed);

  // Title: RELIGIOUS ADVISER REPORT (LABELS.TXT 30) in Tiny font and LightBeige (index 144)
  std::string title = getLabel(30, "RELIGIOUS ADVISER REPORT");
  drawTextVirtual(title, 160, 5, titleColor, FontType::Tiny, TextAlign::Center);

  // Calculate total crosses generated across all colonies
  int totalCrosses = 0;
  for (const auto &entry : _colonyEntries) {
    totalCrosses += entry.crossesPerTurn;
  }
  if (totalCrosses <= 0) {
    const auto humanNation = _gameState.getHumanNation();
    totalCrosses =
        std::max(1, static_cast<int>(_gameState.getCrosses(humanNation)));
  }

    // Authentic horizontal row of Cross icons (ICONS.SS sprite 56) matching DOS Screenshot 2
    int numCrosses = std::clamp(totalCrosses, 1, 18);
    int startX = 10;
    for (int i = 0; i < numCrosses; ++i) {
        drawSprite("ICONS.SS", 56, startX + i * 15, 28);
    }

  // Authentic OK Button at bottom right (Screenshot 2: [ OK ] in red border)
  SDL_Rect okRect = {286, 184, 30, 14};
  drawStrokedRect(okRect, darkRed, 1, true);
  drawTextVirtual(getLabel(46, "OK"), 301, 188, brightYellow, FontType::Tiny,
                  TextAlign::Center);
}

} // namespace Viceroy
