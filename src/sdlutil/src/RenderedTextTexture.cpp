#include "RenderedTextTexture.h"

namespace SDLUtil {

SDL_Texture* createTextureFromRenderedText(SDL_Renderer* renderer, const Colonize::RenderedText& renderedText) {
    if (!renderer || renderedText.width <= 0 || renderedText.height <= 0 ||
        renderedText.pixels.size() < static_cast<size_t>(renderedText.width) * static_cast<size_t>(renderedText.height)) {
        return nullptr;
    }

    SDL_Surface* surface = SDL_CreateRGBSurface(0, renderedText.width, renderedText.height, 32,
        0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
    if (!surface) {
        return nullptr;
    }

    uint8_t* surfaceBytes = static_cast<uint8_t*>(surface->pixels);
    int pitch = surface->pitch;
    for (int row = 0; row < renderedText.height; ++row) {
        uint32_t* dst = reinterpret_cast<uint32_t*>(surfaceBytes + row * pitch);
        for (int col = 0; col < renderedText.width; ++col) {
            const auto& pixel = renderedText.pixels[static_cast<size_t>(row) * renderedText.width + col];
            dst[col] = static_cast<uint32_t>(pixel.r) |
                       (static_cast<uint32_t>(pixel.g) << 8) |
                       (static_cast<uint32_t>(pixel.b) << 16) |
                       (static_cast<uint32_t>(pixel.a) << 24);
        }
    }

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_FreeSurface(surface);
    if (texture) {
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    }
    return texture;
}

Colonize::RGBA toRGBA(SDL_Color color) {
    return Colonize::RGBA{color.r, color.g, color.b, color.a};
}

} // namespace SDLUtil
