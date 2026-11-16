#pragma once

#include "PaletteConstants.h"
#include <SDL2/SDL.h>

namespace Viceroy {

struct FrameColors {
    SDL_Color outer = {0, 0, 0, 255};              // PaletteIndex::Black
    SDL_Color border = {80, 44, 32, 255};          // PaletteIndex::BrownBorder
    SDL_Color highlight = {121, 72, 52, 255};      // PaletteIndex::BrownHighlight
    SDL_Color shadow = {60, 32, 24, 255};          // PaletteIndex::BrownSelection
    SDL_Color background = {0, 0, 0, 255};         // PaletteIndex::Black
};

/**
 * Unified window and dialog frame decoration service.
 * Renders authentic DOS Colonization multi-layer beveled dialog frames,
 * modal panel drop shadows, and 3D button borders.
 */
class WindowFrameRenderer {
public:
    static void drawDialogFrame(SDL_Renderer* renderer,
                                int x, int y, int width, int height,
                                float scaleX, float scaleY,
                                const FrameColors& colors = {});

    static void drawDropShadow(SDL_Renderer* renderer,
                               const SDL_Rect& rect,
                               int offsetX = 3, int offsetY = 3,
                               uint8_t alpha = 160);

    static void drawBevelBox(SDL_Renderer* renderer,
                             const SDL_Rect& rect,
                             SDL_Color highlightCol,
                             SDL_Color shadowCol,
                             SDL_Color fillCol,
                             int bevelWidth = 1);
};

} // namespace Viceroy
