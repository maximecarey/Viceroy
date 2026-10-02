#pragma once

#include <SDL2/SDL.h>
#include "colonize/SaveGame.h"

namespace Viceroy {

class ColonyScreen;
class Colony;

/**
 * Middle section widget for the Colony screen:
 * Displays scenic COLONY.PIK slice, Rebel/Loyalist sentiments,
 * colonists on grass, harbor pier with ships/wagons or "No Ships In Port",
 * and the 3 view mode toggle buttons.
 */
class ColonyMiddleSectionWidget {
public:
    explicit ColonyMiddleSectionWidget(ColonyScreen& screen);

    void render(SDL_Renderer* renderer, const Colonize::ColonyData& colony, const Colony& colonyModel, float scaleX, float scaleY);

private:
    ColonyScreen& _screen;
};

} // namespace Viceroy
