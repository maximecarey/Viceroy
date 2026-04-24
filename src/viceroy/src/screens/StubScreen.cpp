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
    drawText(renderer, _title, 320, 90, SDL_Color{204, 148, 52, 255}, FontType::Normal, TextAlign::Center);
    drawText(renderer, "Press Enter or Escape to return", 320, 120, SDL_Color{84, 148, 52, 255}, FontType::Normal, TextAlign::Center);
}

} // namespace Viceroy