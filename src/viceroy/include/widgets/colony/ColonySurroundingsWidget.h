#pragma once

#include <SDL2/SDL.h>
#include "colonize/SaveGame.h"

namespace Viceroy {

class ColonyScreen;
class Colony;

/**
 * Surrounding lands widget for the Colony screen:
 * Displays the 72x72 mini-map on WOODTILE.SS, worked/unworked tiles,
 * production yields, miner colonist, and Indian totem pole.
 */
class ColonySurroundingsWidget {
public:
    explicit ColonySurroundingsWidget(ColonyScreen& screen);

    void render(SDL_Renderer* renderer, const Colonize::ColonyData& colony, const Colony& colonyModel, float scaleX, float scaleY);

private:
    ColonyScreen& _screen;
};

} // namespace Viceroy
