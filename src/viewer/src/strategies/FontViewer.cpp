#include "strategies/FontViewer.h"
#include "RenderedTextTexture.h"
#include <algorithm>

void FontViewer::renderFontGrid(const Colonize::Font& font, int zoomLevel, ViewerContext& ctx) {
    static const char characters[] = "!\"$%()+,-./:;?01234567890ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    const size_t numChars = sizeof(characters) - 1;

    const uint8_t height = font.getMaxHeight();
    const uint8_t width = font.getMaxWidth();

    const int scaledWidth = width * zoomLevel;
    const int scaledHeight = height * zoomLevel;

    SDL_Window* window = ctx.getWindow();
    SDL_Renderer* renderer = ctx.getRenderer();

    int windowWidth, windowHeight;
    SDL_GetWindowSize(window, &windowWidth, &windowHeight);

    int x = 0;
    int y = 0;

    for (size_t i = 0; i < numChars; ++i) {
        char c = characters[i];
        Colonize::TextRenderOptions options;
        options.textColor = {255, 255, 255, 255};
        options.highlightColor = {192, 192, 192, 255};
        options.shadowColor = {0, 0, 0, 255};
        Colonize::RenderedText renderedGlyph = font.renderText(std::string(1, c), options);
        if (renderedGlyph.width <= 0 || renderedGlyph.height <= 0 || renderedGlyph.pixels.empty()) {
            continue;
        }

        uint8_t charWidth = font.getCharWidth(c);
        SDL_Texture* texture = SDLUtil::createTextureFromRenderedText(renderer, renderedGlyph);
        if (!texture) {
            continue;
        }

        int divider = windowWidth / (scaledWidth + 2);
        if (divider < 1) divider = 1;

        x = static_cast<int>(i % static_cast<size_t>(divider)) * (scaledWidth + 2);
        y = static_cast<int>(i / static_cast<size_t>(divider)) * (scaledHeight + 2);
        if (y >= windowHeight) {
            SDL_DestroyTexture(texture);
            break;
        }

        SDL_Rect dstRect;
        dstRect.x = x;
        dstRect.y = y;
        dstRect.w = charWidth * zoomLevel;
        dstRect.h = height * zoomLevel;

        SDL_Rect srcRect;
        srcRect.x = 0;
        srcRect.y = 0;
        srcRect.w = std::min<int>(charWidth, renderedGlyph.width);
        srcRect.h = renderedGlyph.height;

        SDL_RenderCopy(renderer, texture, &srcRect, &dstRect);
        SDL_DestroyTexture(texture);
    }
}

void FontViewer::view(const Colonize::MadsPack& pack, ViewerContext& ctx) {
    bool running = true;
    _zoomLevel = 2;
    _showOverlay = true;

    Colonize::Font font(pack);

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

        const SDL_Color black = ctx.getPaletteColor(0);
        SDL_SetRenderDrawColor(renderer, black.r, black.g, black.b, black.a);
        SDL_RenderClear(renderer);

        renderFontGrid(font, _zoomLevel, ctx);

        if (_showOverlay) {
            int windowWidth, windowHeight;
            SDL_GetWindowSize(window, &windowWidth, &windowHeight);

            std::string info = "H:" + std::to_string(font.getMaxHeight());
            ctx.renderText(info, windowWidth - 10, 10, true);
        }

        std::string title = "Font Viewer | Height: " + 
                           std::to_string(font.getMaxHeight()) +
                           " | Zoom: " + std::to_string(_zoomLevel) + "x" +
                           " | +/-: zoom, T: toggle overlay";
        SDL_SetWindowTitle(window, title.c_str());

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }
}

