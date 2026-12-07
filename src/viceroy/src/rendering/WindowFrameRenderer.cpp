#include "rendering/WindowFrameRenderer.h"
#include "rendering/RenderUtils.h"
#include <algorithm>

namespace Viceroy {

void WindowFrameRenderer::drawDialogFrame(SDL_Renderer* renderer,
                                          int x, int y, int width, int height,
                                          float scaleX, float /*scaleY*/,
                                          const FrameColors& colors) {
    if (!renderer) return;

    int p1 = std::max(1, static_cast<int>(scaleX * 1.0f));
    int p2 = std::max(1, static_cast<int>(scaleX * 2.0f));
    int p3 = std::max(1, static_cast<int>(scaleX * 3.0f));

    // Layer 1: Black outline (outermost, 1 native pixel)
    drawStrokedRect(renderer, colors.outer, p1, x, y, width, height);

    // Layer 2: Brown border (1 native pixel inward)
    drawStrokedRect(renderer, colors.border, p1, x + p1, y + p1, width - p2, height - p2);

    // Layer 3: Inner bevel (1 native pixel inward from brown)
    // Top: light brown
    drawFilledRect(renderer, colors.highlight, x + p2, y + p2, width - 2 * p2, p1);
    // Right: light brown
    drawFilledRect(renderer, colors.highlight, x + width - p3, y + p2, p1, height - 2 * p2);

    // Left: dark brown (start 1 pixel below top-left corner to keep it light)
    drawFilledRect(renderer, colors.shadow, x + p2, y + p3, p1, height - p3 - p2);
    // Bottom: dark brown
    drawFilledRect(renderer, colors.shadow, x + p2, y + height - p3, width - 2 * p2, p1);
}

void WindowFrameRenderer::drawDropShadow(SDL_Renderer* renderer,
                                        const SDL_Rect& rect,
                                        int offsetX, int offsetY,
                                        uint8_t alpha) {
    if (!renderer) return;
    SDL_Rect shadowRect{rect.x + offsetX, rect.y + offsetY, rect.w, rect.h};
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, alpha);
    SDL_RenderFillRect(renderer, &shadowRect);
}

void WindowFrameRenderer::drawBevelBox(SDL_Renderer* renderer,
                                      const SDL_Rect& rect,
                                      SDL_Color highlightCol,
                                      SDL_Color shadowCol,
                                      SDL_Color fillCol,
                                      int bevelWidth) {
    if (!renderer) return;

    // Fill interior
    SDL_SetRenderDrawColor(renderer, fillCol.r, fillCol.g, fillCol.b, fillCol.a);
    SDL_RenderFillRect(renderer, &rect);

    // Top & left edges (highlight)
    SDL_SetRenderDrawColor(renderer, highlightCol.r, highlightCol.g, highlightCol.b, highlightCol.a);
    SDL_Rect topEdge{rect.x, rect.y, rect.w, bevelWidth};
    SDL_Rect leftEdge{rect.x, rect.y, bevelWidth, rect.h};
    SDL_RenderFillRect(renderer, &topEdge);
    SDL_RenderFillRect(renderer, &leftEdge);

    // Bottom & right edges (shadow)
    SDL_SetRenderDrawColor(renderer, shadowCol.r, shadowCol.g, shadowCol.b, shadowCol.a);
    SDL_Rect bottomEdge{rect.x, rect.y + rect.h - bevelWidth, rect.w, bevelWidth};
    SDL_Rect rightEdge{rect.x + rect.w - bevelWidth, rect.y, bevelWidth, rect.h};
    SDL_RenderFillRect(renderer, &bottomEdge);
    SDL_RenderFillRect(renderer, &rightEdge);
}

} // namespace Viceroy
