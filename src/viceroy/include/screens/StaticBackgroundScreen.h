#pragma once

#include "Screen.h"

#include <string>

namespace Viceroy {

class StaticBackgroundScreen : public Screen {
public:
    StaticBackgroundScreen(std::string title, std::string backgroundAsset);
    ~StaticBackgroundScreen() override = default;

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;

protected:
    const std::string& getTitle() const { return _title; }

private:
    std::string _title;
    std::string _backgroundAsset;
};

} // namespace Viceroy
