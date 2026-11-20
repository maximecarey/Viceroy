#include "screens/StaticBackgroundScreen.h"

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
    drawTextVirtual(_title, 160, 18, getColor(PaletteIndex::GoldEmphasis), FontType::Normal, TextAlign::Center);
    drawTextVirtual("Press Enter or Escape to return", 160, 182, getColor(PaletteIndex::TextGreen), FontType::Tiny, TextAlign::Center);
}

} // namespace Viceroy
