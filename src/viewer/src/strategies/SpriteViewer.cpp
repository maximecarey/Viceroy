#include "strategies/SpriteViewer.h"
#include <algorithm>

void SpriteViewer::handleSpriteEvent(const SDL_Event& event, size_t maxFrames, bool& running) {
    switch (event.type) {
        case SDL_QUIT:
            running = false;
            break;
        case SDL_KEYDOWN:
            switch (event.key.keysym.sym) {
                case SDLK_ESCAPE:
                    running = false;
                    break;
                case SDLK_RIGHT:
                case SDLK_DOWN:
                case SDLK_SPACE:
                    if (maxFrames > 0) {
                        _currentFrame = static_cast<int>((static_cast<size_t>(_currentFrame) + 1) % maxFrames);
                    }
                    break;
                case SDLK_LEFT:
                case SDLK_UP:
                    if (maxFrames > 0) {
                        _currentFrame = static_cast<int>((static_cast<size_t>(_currentFrame) + maxFrames - 1) % maxFrames);
                    }
                    break;
                case SDLK_PLUS:
                case SDLK_EQUALS:
                case SDLK_KP_PLUS:
                    _zoomLevel = std::min(_zoomLevel + 1, 16);
                    break;
                case SDLK_MINUS:
                case SDLK_KP_MINUS:
                    _zoomLevel = std::max(_zoomLevel - 1, 1);
                    break;
                case SDLK_1: _zoomLevel = 1; break;
                case SDLK_2: _zoomLevel = 2; break;
                case SDLK_3: _zoomLevel = 4; break;
                case SDLK_4: _zoomLevel = 8; break;
                case SDLK_5: _zoomLevel = 16; break;
                case SDLK_t: _showOverlay = !_showOverlay; break;
                default: break;
            }
            break;
        case SDL_MOUSEWHEEL:
            if (event.wheel.y > 0) {
                _zoomLevel = std::min(_zoomLevel + 1, 16);
            } else if (event.wheel.y < 0) {
                _zoomLevel = std::max(_zoomLevel - 1, 1);
            }
            break;
        default:
            break;
    }
}

void SpriteViewer::renderSprite(const Colonize::Sprite& sprite, int zoomLevel, const Colonize::Palette& palette, ViewerContext& ctx) {
    if (sprite.getWidth() == 0 || sprite.getHeight() == 0) {
        return;
    }

    SDL_Texture* texture = ctx.createTextureFromPixels(sprite.getPixels(),
                                                       sprite.getWidth(),
                                                       sprite.getHeight(),
                                                       palette);

    SDL_Window* window = ctx.getWindow();
    SDL_Renderer* renderer = ctx.getRenderer();

    int windowWidth, windowHeight;
    SDL_GetWindowSize(window, &windowWidth, &windowHeight);

    SDL_Rect dstRect;
    dstRect.w = sprite.getWidth() * zoomLevel;
    dstRect.h = sprite.getHeight() * zoomLevel;
    dstRect.x = (windowWidth - dstRect.w) / 2;
    dstRect.y = (windowHeight - dstRect.h) / 2;

    SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
    SDL_DestroyTexture(texture);
}

void SpriteViewer::view(const Colonize::MadsPack& pack, ViewerContext& ctx) {
    bool running = true;
    _currentFrame = 0;
    _zoomLevel = 4;
    _showOverlay = true;

    Colonize::SpriteSheet spriteSheet(pack);
    const size_t totalFrames = spriteSheet.getSpriteCount();
    if (totalFrames == 0) {
        return;
    }

    const Colonize::Palette& palette = spriteSheet.hasPalette() ? spriteSheet.getPalette() : ctx.getDefaultPalette();

    SDL_Window* window = ctx.getWindow();
    SDL_Renderer* renderer = ctx.getRenderer();

    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            handleSpriteEvent(event, totalFrames, running);
        }

        const SDL_Color black = ctx.getPaletteColor(0);
        SDL_SetRenderDrawColor(renderer, black.r, black.g, black.b, black.a);
        SDL_RenderClear(renderer);

        const auto& sprite = spriteSheet.getSprite(static_cast<size_t>(_currentFrame));
        std::string title = "Sprite Viewer | " + 
                           std::to_string(sprite.getWidth()) + "x" + 
                           std::to_string(sprite.getHeight()) +
                           " | Zoom: " + std::to_string(_zoomLevel) + "x" +
                           " | +/-: zoom, arrows: navigate, T: toggle overlay";
        SDL_SetWindowTitle(window, title.c_str());

        renderSprite(sprite, _zoomLevel, palette, ctx);

        if (_showOverlay) {
            int windowWidth, windowHeight;
            SDL_GetWindowSize(window, &windowWidth, &windowHeight);

            std::string counter = std::to_string(_currentFrame + 1) + "/" + std::to_string(totalFrames);
            ctx.renderText(counter, windowWidth - 10, 10, true);
        }

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }
}

