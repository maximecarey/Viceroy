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

    SDL_Texture* texture = SDL_CreateTexture(renderer,
                                             SDL_PIXELFORMAT_RGBA8888,
                                             SDL_TEXTUREACCESS_TARGET,
                                             width,
                                             height);
    if (!texture) {
        return false;
    }

    SDL_Texture* previousTarget = SDL_GetRenderTarget(renderer);
    Uint8 previousR = 0;
    Uint8 previousG = 0;
    Uint8 previousB = 0;
    Uint8 previousA = 0;
    SDL_BlendMode previousBlendMode = SDL_BLENDMODE_NONE;

    SDL_GetRenderDrawColor(renderer, &previousR, &previousG, &previousB, &previousA);
    SDL_GetRenderDrawBlendMode(renderer, &previousBlendMode);
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);

    if (SDL_SetRenderTarget(renderer, texture) != 0) {
        SDL_DestroyTexture(texture);
        return false;
    }

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
    SDL_RenderClear(renderer);

    SDL_Rect outerRect = {0, 0, width, height};
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_RenderFillRect(renderer, &outerRect);

    const int innerWidth = width - 2 * strokeWidth;
    const int innerHeight = height - 2 * strokeWidth;
    if (innerWidth > 0 && innerHeight > 0) {
        SDL_Rect innerRect = {strokeWidth, strokeWidth, innerWidth, innerHeight};
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
        SDL_RenderFillRect(renderer, &innerRect);
    }

    SDL_SetRenderTarget(renderer, previousTarget);
    SDL_SetRenderDrawBlendMode(renderer, previousBlendMode);
    SDL_SetRenderDrawColor(renderer, previousR, previousG, previousB, previousA);

    SDL_Rect destinationRect = {
        static_cast<int>(x * scaleX),
        static_cast<int>(y * scaleY),
        std::max(1, static_cast<int>(width * scaleX)),
        std::max(1, static_cast<int>(height * scaleY))
    };
    const bool success = SDL_RenderCopy(renderer, texture, nullptr, &destinationRect) == 0;
    SDL_DestroyTexture(texture);
    return success;
}

} // namespace Viceroy