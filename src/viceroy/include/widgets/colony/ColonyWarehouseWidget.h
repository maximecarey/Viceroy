#pragma once

#include <SDL2/SDL.h>
#include "colonize/SaveGame.h"

namespace Viceroy {

class ColonyScreen;

/**
 * Warehouse bar widget for the Colony screen:
 * Displays the 16 cargo bins, stock quantities, capacity warnings, selection border, and exit button.
 */
class ColonyWarehouseWidget {
public:
    explicit ColonyWarehouseWidget(ColonyScreen& screen);

    void render(SDL_Renderer* renderer, const Colonize::ColonyData& colony, float scaleX, float scaleY);

private:
    ColonyScreen& _screen;
};

} // namespace Viceroy
