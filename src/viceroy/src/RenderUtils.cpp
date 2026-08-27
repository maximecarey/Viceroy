#include "RenderUtils.h"

#include <algorithm>

namespace Viceroy {

bool drawStrokedRect(SDL_Renderer* renderer,
                     SDL_Color color,
                     int strokeWidth,
                     int x,
                     int y,
                     int width,
                     int height,
                     float scaleX,
                     float scaleY) {
    if (!renderer || width <= 0 || height <= 0) {
        return false;
    }

    strokeWidth = std::max(1, std::min(strokeWidth, std::min(width, height) / 2));

    const int scaledX = static_cast<int>(x * scaleX);
    const int scaledY = static_cast<int>(y * scaleY);
    const int scaledW = std::max(1, static_cast<int>(width * scaleX));
    const int scaledH = std::max(1, static_cast<int>(height * scaleY));
    const int scaledStrokeW = std::max(1, static_cast<int>(strokeWidth * scaleX));
    const int scaledStrokeH = std::max(1, static_cast<int>(strokeWidth * scaleY));

    Uint8 prevR = 0, prevG = 0, prevB = 0, prevA = 0;
    SDL_GetRenderDrawColor(renderer, &prevR, &prevG, &prevB, &prevA);
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);

    // Top border
    SDL_Rect topRect = {scaledX, scaledY, scaledW, scaledStrokeH};
    SDL_RenderFillRect(renderer, &topRect);

    // Bottom border
    SDL_Rect bottomRect = {scaledX, scaledY + scaledH - scaledStrokeH, scaledW, scaledStrokeH};
    SDL_RenderFillRect(renderer, &bottomRect);

    // Left border (between top and bottom)
    const int middleH = std::max(0, scaledH - 2 * scaledStrokeH);
    if (middleH > 0) {
        SDL_Rect leftRect = {scaledX, scaledY + scaledStrokeH, scaledStrokeW, middleH};
        SDL_RenderFillRect(renderer, &leftRect);

        // Right border (between top and bottom)
        SDL_Rect rightRect = {scaledX + scaledW - scaledStrokeW, scaledY + scaledStrokeH, scaledStrokeW, middleH};
        SDL_RenderFillRect(renderer, &rightRect);
    }

    SDL_SetRenderDrawColor(renderer, prevR, prevG, prevB, prevA);
    return true;
}

} // namespace Viceroy