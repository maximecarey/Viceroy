#pragma once

#include "Screen.h"

#include <string>

namespace Viceroy {

class StubScreen : public Screen {
public:
    explicit StubScreen(std::string title);

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;

private:
    std::string _title;
};

} // namespace Viceroy