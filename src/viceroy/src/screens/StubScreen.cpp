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
    const SDL_Color gold = getScreenManager()->getColor(80);
    const SDL_Color green = getScreenManager()->getColor(68);

    drawText(renderer, _title, 320, 90,
             gold,
             FontType::Normal, TextAlign::Center);
    drawText(renderer, "Press Enter or Escape to return", 320, 120,
             green,
             FontType::Normal, TextAlign::Center);
}

} // namespace Viceroy