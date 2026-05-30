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

class TerrainInfoScreen : public StaticBackgroundScreen {
public:
    TerrainInfoScreen();
};

class ReligiousAdviserScreen : public StaticBackgroundScreen {
public:
    ReligiousAdviserScreen();
};

class CongressScreen : public StaticBackgroundScreen {
public:
    CongressScreen();
};

class LaborAdviserScreen : public StaticBackgroundScreen {
public:
    LaborAdviserScreen();
};

class EconomicAdviserScreen : public StaticBackgroundScreen {
public:
    EconomicAdviserScreen();
};

class ColonyAdviserScreen : public StaticBackgroundScreen {
public:
    ColonyAdviserScreen();
};

class NavalAdviserScreen : public StaticBackgroundScreen {
public:
    NavalAdviserScreen();
};

class ForeignAffairsScreen : public StaticBackgroundScreen {
public:
    ForeignAffairsScreen();
};

class IndianAdviserScreen : public StaticBackgroundScreen {
public:
    IndianAdviserScreen();
};

class ScoreScreen : public StaticBackgroundScreen {
public:
    ScoreScreen();
};

} // namespace Viceroy