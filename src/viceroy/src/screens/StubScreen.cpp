#include "screens/StubScreen.h"

namespace Viceroy {

StubScreen::StubScreen(std::string title)
    : _title(std::move(title)) {}

void StubScreen::onEnter() {
    setBackgroundPicture("WOODPANL.PIK");
}

ScreenResult StubScreen::handleEvent(const SDL_Event& event) {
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

void StubScreen::render(SDL_Renderer* renderer) {
    Screen::render(renderer);
    int screenW = 320, screenH = 200;
    getScreenSize(screenW, screenH);
    const SDL_Color gold = getColor(80);
    const SDL_Color green = getColor(68);

    drawText(_title, screenW / 2, static_cast<int>(90 * getScaleY()),
             gold,
             FontType::Normal, TextAlign::Center);
    drawText("Press Enter or Escape to return", screenW / 2, static_cast<int>(120 * getScaleY()),
             green,
             FontType::Normal, TextAlign::Center);
}

} // namespace Viceroy