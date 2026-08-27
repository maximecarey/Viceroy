#pragma once

#include <SDL2/SDL.h>
#include <colonize/Palette.h>
#include <vector>
#include <cstdint>

namespace SDLUtil {

/**
 * Creates an RGBA SDL_Surface from indexed pixel data and a palette.
 */
SDL_Surface* createSurfaceFromIndexedPixels(
    const std::vector<uint8_t>& pixels,
    int width,
    int height,
    const Colonize::Palette& palette,
    uint8_t transparentIndex = 0,
    bool useTransparency = false,
    bool transparentGray = false
);

/**
 * Creates an SDL_Texture from indexed pixel data and a palette.
 */
SDL_Texture* createTextureFromIndexedPixels(
    SDL_Renderer* renderer,
    const std::vector<uint8_t>& pixels,
    int width,
    int height,
    const Colonize::Palette& palette,
    uint8_t transparentIndex = 0,
    bool useTransparency = false,
    bool transparentGray = false
);

} // namespace SDLUtil

