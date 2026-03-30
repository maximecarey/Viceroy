#pragma once

#include <SDL2/SDL.h>

namespace Viceroy {

bool drawStrokedRect(SDL_Renderer* renderer,
                     SDL_Color color,
                     int strokeWidth,
                     int x,
                     int y,
                     int width,
                     int height,
                     float scaleX,
                     float scaleY);

} // namespace Viceroy