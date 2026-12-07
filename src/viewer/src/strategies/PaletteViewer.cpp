#include "strategies/PaletteViewer.h"
#include <fstream>
#include <stdexcept>
#include <algorithm>

void PaletteViewer::view(const std::string& palFilePath, ViewerContext& ctx) {
    std::ifstream palFile(palFilePath, std::ios::binary);
    if (!palFile) {
        throw std::runtime_error("Cannot open palette file: " + palFilePath);
    }

    Colonize::Palette palette(palFile);

    bool running = true;
    int scrollY = 0;

    // Layout constants
    const int colorSize = 64;        // 64x64 color squares
    const int textHeight = 20;       // Height for text below color (2 lines)
    const int cellWidth = 110;       // Width of each cell (color + text)
    const int cellHeight = colorSize + textHeight + 4;  // Total cell height
    const int margin = 10;           // Margin around the grid

    SDL_Window* window = ctx.getWindow();
    SDL_Renderer* renderer = ctx.getRenderer();

    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ctx.handleBasicEvent(event, running);

            if (event.type == SDL_KEYDOWN) {
                const int scrollSpeed = 50;
                switch (event.key.keysym.sym) {
                    case SDLK_UP:
                        scrollY = std::max(0, scrollY - scrollSpeed);
                        break;
                    case SDLK_DOWN:
                        scrollY += scrollSpeed;
                        break;
                    case SDLK_HOME:
                        scrollY = 0;
                        break;
                    default:
                        break;
                }
            } else if (event.type == SDL_MOUSEWHEEL) {
                scrollY = std::max(0, scrollY - event.wheel.y * 30);
            }
        }

        // Clear screen with dark gray background from palette
        const SDL_Color bg = ctx.getPaletteColor(44);
        const SDL_Color border = ctx.getPaletteColor(32);
        SDL_SetRenderDrawColor(renderer, bg.r, bg.g, bg.b, bg.a);
        SDL_RenderClear(renderer);

        int windowWidth = 800, windowHeight = 600;
        SDL_GetWindowSize(window, &windowWidth, &windowHeight);

        // Calculate how many columns fit in the window
        int colsPerRow = std::max(1, (windowWidth - margin) / cellWidth);

        // Render each color
        for (size_t i = 0; i < palette.size(); ++i) {
            int col = static_cast<int>(i % colsPerRow);
            int row = static_cast<int>(i / colsPerRow);

            int x = margin + col * cellWidth;
            int y = margin + row * cellHeight - scrollY;

            // Skip if off-screen
            if (y + cellHeight < 0 || y > windowHeight) continue;

            // Get the color
            Colonize::Color color = palette.getColor(static_cast<uint8_t>(i));

            // Draw color square
            SDL_Rect colorRect = { x, y, colorSize, colorSize };
            SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, 255);
            SDL_RenderFillRect(renderer, &colorRect);

            // Draw border around color square
            SDL_SetRenderDrawColor(renderer, border.r, border.g, border.b, border.a);
            SDL_RenderDrawRect(renderer, &colorRect);

            // Render palette index and RGB below color
            char indexStr[8];
            snprintf(indexStr, sizeof(indexStr), "%3d", static_cast<int>(i));
            ctx.renderPaletteText(indexStr, x, y + colorSize + 2);

            char rgbStr[20];
            snprintf(rgbStr, sizeof(rgbStr), "(%d,%d,%d)", color.r, color.g, color.b);
            ctx.renderPaletteText(rgbStr, x, y + colorSize + 11);
        }

        // Update title
        std::string title = "Palette Viewer | " + 
                           std::to_string(palette.size()) + " colors" +
                           " | Arrow keys/scroll: navigate, Esc: exit";
        SDL_SetWindowTitle(window, title.c_str());

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }
}

