#include "screens/StaticBackgroundScreen.h"

namespace {

constexpr SDL_Color kTitleColor{204, 148, 52, 255};
constexpr SDL_Color kHintColor{84, 148, 52, 255};

} // namespace

namespace Viceroy {

StaticBackgroundScreen::StaticBackgroundScreen(std::string title, std::string backgroundAsset)
    : _title(std::move(title))
    , _backgroundAsset(std::move(backgroundAsset)) {}

void StaticBackgroundScreen::onEnter() {
    setBackgroundPicture(_backgroundAsset);
}

ScreenResult StaticBackgroundScreen::handleEvent(const SDL_Event& event) {
    if (event.type != SDL_KEYDOWN) {
        return ScreenResult::Continue;
    }

    switch (event.key.keysym.sym) {
        case SDLK_ESCAPE:
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            return ScreenResult::PopScreen;
        default:
            return ScreenResult::Continue;
    }
}

void StaticBackgroundScreen::render(SDL_Renderer* renderer) {
    Screen::render(renderer);
    int screenW = 320, screenH = 200;
    getScreenSize(screenW, screenH);
    drawText(_title, screenW / 2, static_cast<int>(18 * getScaleY()), kTitleColor, FontType::Normal, TextAlign::Center);
    drawText("Press Enter or Escape to return", screenW / 2, static_cast<int>(182 * getScaleY()), kHintColor, FontType::Tiny,
             TextAlign::Center);
}

TerrainInfoScreen::TerrainInfoScreen()
    : StaticBackgroundScreen("Terrain Information", "WOODPANL.PIK") {}

ReligiousAdviserScreen::ReligiousAdviserScreen()
    : StaticBackgroundScreen("Religious Adviser", "REPORT2.PIK") {}

CongressScreen::CongressScreen()
    : StaticBackgroundScreen("Continental Congress", "CCBKGD.PIK") {}

LaborAdviserScreen::LaborAdviserScreen()
    : StaticBackgroundScreen("Labor Adviser", "REPORT4.PIK") {}

EconomicAdviserScreen::EconomicAdviserScreen()
    : StaticBackgroundScreen("Economic Adviser", "REPORT5.PIK") {}

ColonyAdviserScreen::ColonyAdviserScreen()
    : StaticBackgroundScreen("Colony Adviser", "REPORT6.PIK") {}

NavalAdviserScreen::NavalAdviserScreen()
    : StaticBackgroundScreen("Naval Adviser", "REPORT7.PIK") {}

ForeignAffairsScreen::ForeignAffairsScreen()
    : StaticBackgroundScreen("Foreign Affairs Adviser", "REPORT8.PIK") {}

IndianAdviserScreen::IndianAdviserScreen()
    : StaticBackgroundScreen("Indian Adviser", "REPORT1.PIK") {}

ScoreScreen::ScoreScreen()
    : StaticBackgroundScreen("Colonization Score", "WOODPAN2.PIK") {}

} // namespace Viceroy