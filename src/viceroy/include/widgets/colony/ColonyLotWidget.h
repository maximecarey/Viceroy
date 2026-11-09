#pragma once

#include <SDL2/SDL.h>
#include "colonize/SaveGame.h"

namespace Viceroy {

class ColonyScreen;
class Colony;

/**
 * Settlement lot widget for the Colony screen:
 * Displays parchment ground (PARCH.SS), building sprites (BUILDING.SS),
 * rolling hills/trees, Town Hall bell, fortification, river/docks, and stationed sentry.
 */
class ColonyLotWidget {
public:
    explicit ColonyLotWidget(ColonyScreen& screen);

    void render(SDL_Renderer* renderer, const Colonize::ColonyData& colony, const Colony& colonyModel, float scaleX, float scaleY);

private:
    ColonyScreen& _screen;
};

} // namespace Viceroy
