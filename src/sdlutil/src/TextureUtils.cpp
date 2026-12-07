#include "TextureUtils.h"
#include <algorithm>

namespace SDLUtil {

SDL_Surface* createSurfaceFromIndexedPixels(
    const std::vector<uint8_t>& pixels,
    int width,
    int height,
    const Colonize::Palette& palette,
    uint8_t transparentIndex,
    bool useTransparency,
    bool transparentGray
) {
    if (width <= 0 || height <= 0 || pixels.empty()) {
        return nullptr;
    }

    SDL_Surface* surface = SDL_CreateRGBSurface(
        0, width, height, 32,
        0x000000FF,
        0x0000FF00,
        0x00FF0000,
        0xFF000000
    );

    if (!surface) {
        return nullptr;
    }

    // Precompute 256-entry lookup table for color mapping and transparency
    const auto maskColor = palette.getColor(255);
    const bool hasNonBlackMask = (maskColor.r != 0 || maskColor.g != 0 || maskColor.b != 0);
    uint32_t lut[256];
    for (int i = 0; i < 256; ++i) {
        uint8_t colorIndex = static_cast<uint8_t>(i);
        bool isTransparent = false;

        if (useTransparency && colorIndex == transparentIndex) {
            isTransparent = true;
        }
        if (transparentGray) {
            if (colorIndex == 255) {
                isTransparent = true;
            } else if (hasNonBlackMask) {
                const auto color = palette.getColor(colorIndex);
                if (color.r == maskColor.r && color.g == maskColor.g && color.b == maskColor.b) {
                    isTransparent = true;
                }
            }
        }

        if (isTransparent) {
            lut[i] = 0;
        } else {
            auto color = palette.getColor(colorIndex);
            lut[i] = static_cast<uint32_t>(color.r) |
                    (static_cast<uint32_t>(color.g) << 8) |
                    (static_cast<uint32_t>(color.b) << 16) |
                    (0xFFu << 24);
        }
    }

    uint8_t* surfaceBytes = static_cast<uint8_t*>(surface->pixels);
    const int pitch = surface->pitch;

    for (int y = 0; y < height; ++y) {
        uint32_t* row = reinterpret_cast<uint32_t*>(surfaceBytes + y * pitch);
        for (int x = 0; x < width; ++x) {
            size_t idx = static_cast<size_t>(y * width + x);
            if (idx >= pixels.size()) {
                break;
            }
            row[x] = lut[pixels[idx]];
        }
    }

    return surface;
}

SDL_Texture* createTextureFromIndexedPixels(
    SDL_Renderer* renderer,
    const std::vector<uint8_t>& pixels,
    int width,
    int height,
    const Colonize::Palette& palette,
    uint8_t transparentIndex,
    bool useTransparency,
    bool transparentGray
) {
    if (!renderer) {
        return nullptr;
    }

    SDL_Surface* surface = createSurfaceFromIndexedPixels(
        pixels, width, height, palette, transparentIndex, useTransparency, transparentGray
    );

    if (!surface) {
        return nullptr;
    }

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_FreeSurface(surface);

    if (texture && (useTransparency || transparentGray)) {
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    }

    return texture;
}

} // namespace SDLUtil

