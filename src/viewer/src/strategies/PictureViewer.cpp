#include "strategies/PictureViewer.h"
#include <algorithm>

void PictureViewer::renderPicture(const Colonize::Picture& picture, int zoomLevel, ViewerContext& ctx) {
    const auto& palette = picture.hasPalette() ? picture.getPalette() : ctx.getDefaultPalette();
    SDL_Texture* texture = ctx.createTextureFromPixels(picture.getPixels(),
                                                       picture.getWidth(),
                                                       picture.getHeight(),
                                                       palette);

    SDL_Window* window = ctx.getWindow();
    SDL_Renderer* renderer = ctx.getRenderer();

    // Get window size for scaling
    int windowWidth, windowHeight;
    SDL_GetWindowSize(window, &windowWidth, &windowHeight);

    // Calculate destination rectangle with zoom
    SDL_Rect dstRect;
    dstRect.w = static_cast<int>(picture.getWidth() * zoomLevel);
    dstRect.h = static_cast<int>(picture.getHeight() * zoomLevel);
    dstRect.x = (windowWidth - dstRect.w) / 2;
    dstRect.y = (windowHeight - dstRect.h) / 2;

    // Clear screen
    const SDL_Color black = ctx.getPaletteColor(0);
    SDL_SetRenderDrawColor(renderer, black.r, black.g, black.b, black.a);
    SDL_RenderClear(renderer);

    // Render the texture
    SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
    SDL_DestroyTexture(texture);
}

void PictureViewer::view(const Colonize::MadsPack& pack, ViewerContext& ctx) {
    bool running = true;
    _zoomLevel = 1;
    _showOverlay = true;

    Colonize::Picture picture(pack);

    SDL_Window* window = ctx.getWindow();
    SDL_Renderer* renderer = ctx.getRenderer();

    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
                case SDL_QUIT:
                    running = false;
                    break;
                case SDL_KEYDOWN:
                    switch (event.key.keysym.sym) {
                        case SDLK_ESCAPE:
                            running = false;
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

        renderPicture(picture, _zoomLevel, ctx);

        // Render overlay
        if (_showOverlay) {
            int windowWidth, windowHeight;
            SDL_GetWindowSize(window, &windowWidth, &windowHeight);

            std::string info = std::to_string(picture.getWidth()) + "x" + std::to_string(picture.getHeight());
            ctx.renderText(info, windowWidth - 10, 10, true);
        }

        // Update title
        std::string title = "Picture Viewer | " + 
                           std::to_string(picture.getWidth()) + "x" + 
                           std::to_string(picture.getHeight()) +
                           " | Zoom: " + std::to_string(_zoomLevel) + "x" +
                           " | +/-: zoom, T: toggle overlay";
        SDL_SetWindowTitle(window, title.c_str());

        SDL_RenderPresent(renderer);
        SDL_Delay(16);  // ~60 FPS cap
    }
}

