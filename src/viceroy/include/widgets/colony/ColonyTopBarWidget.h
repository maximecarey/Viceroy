#pragma once

#include <SDL2/SDL.h>
#include "colonize/SaveGame.h"

namespace Viceroy {

class ColonyScreen;

/**
 * Top bar widget for the Colony screen:
 * Displays colony name, season, year, gold amount, coin icon, and navigation arrows.
 */
class ColonyTopBarWidget {
public:
    explicit ColonyTopBarWidget(ColonyScreen& screen);

    void render(SDL_Renderer* renderer, const Colonize::ColonyData& colony, float scaleX, float scaleY);

private:
    ColonyScreen& _screen;
};

} // namespace Viceroy
