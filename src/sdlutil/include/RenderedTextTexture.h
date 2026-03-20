#pragma once

#include <SDL2/SDL.h>
#include <colonize/Font.h>

namespace SDLUtil {

Colonize::RGBA toRGBA(SDL_Color color);
SDL_Texture* createTextureFromRenderedText(SDL_Renderer* renderer, const Colonize::RenderedText& renderedText);

} // namespace SDLUtil
