#include "screens/IndianAdviserScreen.h"
#include "game/NativeSystem.h"
#include "managers/AssetManager.h"
#include <algorithm>
#include <cstdio>

namespace Viceroy {

IndianAdviserScreen::IndianAdviserScreen(const GameState &gameState,
                                         const Colonize::GameData *gameData)
    : _gameState(gameState), _gameData(gameData) {}

std::string IndianAdviserScreen::getLabel(size_t index,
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

void IndianAdviserScreen::onEnter() {
  Screen::onEnter();
  setBackgroundPicture("REPORT1.PIK");
  if (_assetManager) {
    _assetManager->loadSpriteSheet("ICONS.SS");
    for (int t = 0; t < 8; ++t) {
      for (int a = 0; a < 4; ++a) {
        char indAsset[16];
        std::snprintf(indAsset, sizeof(indAsset), "IND%dA%d.SS", t, a);
        _assetManager->loadSpriteSheet(indAsset);
      }
    }
  }

  _tribes.clear();
  const auto humanNation = _gameState.getHumanNation();
  const uint8_t humanIdx = static_cast<uint8_t>(humanNation);

  static const char *kDefaultTribes[8] = {"Incas",    "Aztecs",   "Arawaks",
                                          "Iroquois", "Cherokee", "Apache",
                                          "Sioux",    "Tupi"};
  static const char *kDefaultSkills[8] = {
      "Expert Silver Miner", "Master Sugar Planter",  "Expert Agriculturalist",
      "Expert Fur Trapper",  "Master Cotton Planter", "Seasoned Scout",
      "Seasoned Scout",      "Master Tobacco Planter"};
  static const char *kLevelNames[4] = {"Semi-Nomadic", "Agrarian", "Advanced",
                                       "Civilized"};

  for (int t = 0; t < 8; ++t) {
    TribeInfo info;
    info.tribeIndex = t;
    info.name = kDefaultTribes[t];
    info.skillTaught = kDefaultSkills[t];

    int techLevel =
        (t == 0) ? 3 : ((t == 1) ? 2 : ((t >= 2 && t <= 4) ? 1 : 0));
    info.levelName = kLevelNames[techLevel];
    if (techLevel >= 2) {
      info.settlementTypeName = "Cities";
    } else if (techLevel == 1) {
      info.settlementTypeName = "Villages";
    } else {
      info.settlementTypeName = "Camps";
    }

    if (_gameData && t < static_cast<int>(_gameData->getTribes().size())) {
      info.name = _gameData->getTribes()[t].pluralName;
    }

    // Count discovered settlements & missions
    int settlements = 0;
    int missions = 0;
    for (const auto &village : _gameState.getTribes()) {
      if (static_cast<int>(NativeSystem::getNormalizedNation(village.nation)) == t) {
        settlements++;
        if (village.mission == humanIdx) {
          missions++;
        }
      }
    }
    info.settlementsDiscovered = settlements;
    info.activeMissions = missions;

    const auto *rel = _gameState.getIndianRelations(t);
    info.horseHerds = rel ? static_cast<int>(rel->horseHerds) : 0;

    // Alarm / attitude level (0=Content, 1=Uneasy, 2=Restless, 3=Angry, 4=War)
    const TribalAttitude att = NativeSystem::getAttitude(
        _gameState, static_cast<uint8_t>(4 + t), humanIdx);
    int rawAtt = static_cast<int>(att);
    info.attitudeLevel = std::clamp(rawAtt, 0, 4);

    _tribes.push_back(info);
  }
}

ScreenResult IndianAdviserScreen::handleEvent(const SDL_Event &event) {
  if (event.type == SDL_KEYDOWN) {
    SDL_Keycode key = event.key.keysym.sym;
    if (key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_KP_ENTER ||
        key == SDLK_SPACE || key == SDLK_F9) {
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

void IndianAdviserScreen::render(SDL_Renderer *renderer) {
  Screen::render(renderer);

  const SDL_Color titleColor = getColor(PaletteIndex::LightBeige);
  const SDL_Color brightYellow = getColor(PaletteIndex::BrightYellow);
  const SDL_Color textWhite = getColor(PaletteIndex::White);
  const SDL_Color textRed = getColor(PaletteIndex::DeficitRed);
  const SDL_Color darkRed = getColor(PaletteIndex::DarkRed);

  // Title: INDIAN ADVISER REPORT (LABELS.TXT 29) matching DOS Screenshot 9
  drawTextVirtual(getLabel(29, "INDIAN ADVISER REPORT"), 160, 5, titleColor,
                  FontType::Tiny, TextAlign::Center);

  for (size_t i = 0; i < _tribes.size() && i < 6; ++i) {
    const auto &tribe = _tribes[i];
    int rowY = 30 + static_cast<int>(i) * 25;

    // 1. Chieftain Mood Face (ICONS.SS sprite 113=Happy, 114=Neutral,
    // 115=Concerned, 116=Angry, 117=Hostile)
    int faceSprite = 113 + std::clamp(tribe.attitudeLevel, 0, 4);
    drawSprite("ICONS.SS", faceSprite, 12, rowY + 1);

    // 2. Tribe Name
    SDL_Color nameCol = (tribe.attitudeLevel >= 4) ? textRed : brightYellow;
    drawTextVirtual(tribe.name + ":", 36, rowY + 3, nameCol, FontType::Tiny,
                    TextAlign::Left);

    // 3. Settlements count & type name
    char setBuf[32];
    std::snprintf(setBuf, sizeof(setBuf), "%d %s", tribe.settlementsDiscovered,
                  tribe.settlementTypeName.c_str());
    drawTextVirtual(setBuf, 48, rowY + 12, textWhite, FontType::Tiny,
                    TextAlign::Left);

    // 4. Missions
    if (tribe.activeMissions > 0) {
      char misBuf[32];
      std::snprintf(misBuf, sizeof(misBuf), "%d Mission%s",
                    tribe.activeMissions,
                    (tribe.activeMissions > 1 ? "s" : ""));
      drawTextVirtual(misBuf, 120, rowY + 12, textWhite, FontType::Tiny,
                      TextAlign::Left);
    }

    // 5. Horse Herds
    if (tribe.horseHerds > 0) {
      char horseBuf[32];
      std::snprintf(horseBuf, sizeof(horseBuf), "%d Horse Herds",
                    tribe.horseHerds);
      drawTextVirtual(horseBuf, 206, rowY + 12, textWhite, FontType::Tiny,
                      TextAlign::Left);
    }

    // 6. Tribe Level (Right-aligned)
    drawTextVirtual(tribe.levelName, 296, rowY + 3, brightYellow,
                    FontType::Tiny, TextAlign::Right);
  }

  // Authentic OK Button at bottom right (Screenshot 9)
  SDL_Rect okRect = {286, 184, 30, 14};
  drawStrokedRect(okRect, darkRed, 1, true);
  drawTextVirtual(getLabel(46, "OK"), 301, 188, brightYellow, FontType::Tiny,
                  TextAlign::Center);
}

} // namespace Viceroy
