#pragma once

#include <SDL2/SDL.h>
#include <algorithm>
#include <cstddef>
#include <string>

#include "FontManager.h"

namespace Viceroy {

class AssetManager;
class TextCache;

/**
 * Text alignment options for rendering.
 */
enum class TextAlign {
    Left,
    Center,
    Right
};

// ========================================================================
// Coordinate & Scaling Helpers (320x200 Virtual Resolution)
// ========================================================================

/**
 * Scale a rectangle from virtual 320x200 space to screen pixel space.
 */
inline SDL_Rect scaleRect(const SDL_Rect& rect, float scaleX, float scaleY) {
    return SDL_Rect{
        static_cast<int>(rect.x * scaleX),
        static_cast<int>(rect.y * scaleY),
        std::max(1, static_cast<int>(rect.w * scaleX)),
        std::max(1, static_cast<int>(rect.h * scaleY))
    };
}

/**
 * Scale a point from virtual 320x200 space to screen pixel space.
 */
inline SDL_Point scalePoint(int x, int y, float scaleX, float scaleY) {
    return SDL_Point{
        static_cast<int>(x * scaleX),
        static_cast<int>(y * scaleY)
    };
}

// ========================================================================
// Rectangle & Primitive Drawing
// ========================================================================

/**
 * Draw a solid filled rectangle.
 * @param renderer Active SDL renderer.
 * @param color Fill color.
 * @param x Left coordinate (scaled by scaleX).
 * @param y Top coordinate (scaled by scaleY).
 * @param width Width (scaled by scaleX).
 * @param height Height (scaled by scaleY).
 * @param scaleX Horizontal scale factor.
 * @param scaleY Vertical scale factor.
 * @return True on success.
 */
bool drawFilledRect(SDL_Renderer* renderer,
                    SDL_Color color,
                    int x, int y, int width, int height,
                    float scaleX = 1.0f,
                    float scaleY = 1.0f);

bool drawFilledRect(SDL_Renderer* renderer,
                    SDL_Color color,
                    const SDL_Rect& rect,
                    float scaleX = 1.0f,
                    float scaleY = 1.0f);

/**
 * Draw an outline / stroked rectangle using 4 border fill operations without render targets.
 * @param renderer Active SDL renderer.
 * @param color Outline color.
 * @param strokeWidth Border thickness in virtual pixels (unscaled).
 * @param x Left coordinate.
 * @param y Top coordinate.
 * @param width Width.
 * @param height Height.
 * @param scaleX Horizontal scale factor.
 * @param scaleY Vertical scale factor.
 * @return True on success.
 */
bool drawStrokedRect(SDL_Renderer* renderer,
                     SDL_Color color,
                     int strokeWidth,
                     int x,
                     int y,
                     int width,
                     int height,
                     float scaleX = 1.0f,
                     float scaleY = 1.0f);

bool drawStrokedRect(SDL_Renderer* renderer,
                     SDL_Color color,
                     int strokeWidth,
                     const SDL_Rect& rect,
                     float scaleX = 1.0f,
                     float scaleY = 1.0f);

// ========================================================================
// Texture & Pattern Tiling
// ========================================================================

/**
 * Tile an SDL texture across destRect.
 * Handles sub-rectangle source tiling and proper edge clipping.
 * @param renderer Active SDL renderer.
 * @param texture Texture to tile.
 * @param destRect Destination rectangle in screen coordinates (already scaled).
 * @param srcTile Optional source sub-rect in the texture.
 * @param scaleX Horizontal scale of each tile on screen.
 * @param scaleY Vertical scale of each tile on screen.
 * @return True on success.
 */
bool fillTiledTexture(SDL_Renderer* renderer,
                      SDL_Texture* texture,
                      const SDL_Rect& destRect,
                      const SDL_Rect* srcTile = nullptr,
                      float scaleX = 1.0f,
                      float scaleY = 1.0f);

/**
 * Tile a sprite from a sprite sheet across destRect (in virtual 320x200 coordinates).
 * Automatically loads the sheet via AssetManager and scales destRect to screen space.
 */
bool fillTiledRect(SDL_Renderer* renderer,
                   AssetManager* assetManager,
                   const SDL_Rect& destRect,
                   const std::string& spriteSheetFile = "WOODTILE.SS",
                   size_t spriteIndex = 0,
                   float scaleX = 1.0f,
                   float scaleY = 1.0f,
                   bool scaled = true);

// ========================================================================
// Sprite Drawing
// ========================================================================

/**
 * Draw a sprite from a sprite sheet at virtual 320x200 coordinates.
 */
bool drawSprite(SDL_Renderer* renderer,
                AssetManager* assetManager,
                const std::string& sheetName,
                size_t spriteIdx,
                int vx, int vy,
                float scaleX = 1.0f,
                float scaleY = 1.0f);

/**
 * Draw a sprite scaled to specific virtual width/height at virtual coordinates.
 */
bool drawSpriteScaled(SDL_Renderer* renderer,
                      AssetManager* assetManager,
                      const std::string& sheetName,
                      size_t spriteIdx,
                      int vx, int vy, int vw, int vh,
                      float scaleX = 1.0f,
                      float scaleY = 1.0f);

/**
 * Draw a sprite with a drop shadow at virtual coordinates.
 */
bool drawSpriteShadow(SDL_Renderer* renderer,
                      AssetManager* assetManager,
                      const std::string& sheetName,
                      size_t spriteIdx,
                      int vx, int vy,
                      int shadowOffsetX = 2,
                      float scaleX = 1.0f,
                      float scaleY = 1.0f);

// ========================================================================
// Text Rendering & Measurement
// ========================================================================

/**
 * Measure text width in virtual pixels using a specified font type.
 */
int measureText(const FontManager* fontManager,
                const std::string& text,
                FontType fontType = FontType::Normal);

/**
 * Get line height in virtual pixels for a font type.
 */
int getLineHeight(const FontManager* fontManager,
                  FontType fontType = FontType::Normal);

/**
 * Draw text using FontManager and optional TextCache.
 * Positions (x, y) are in screen pixel space.
 * @return Height of the rendered text line in screen pixels.
 */
int drawText(SDL_Renderer* renderer,
             FontManager* fontManager,
             TextCache* textCache,
             const std::string& text,
             int x, int y,
             SDL_Color color,
             FontType fontType = FontType::Normal,
             TextAlign align = TextAlign::Left,
             float scaleX = 1.0f,
             float scaleY = 1.0f,
             SDL_Color highlightColor = {121, 72, 52, 255},
             SDL_Color shadowColor = {0, 0, 0, 255});

/**
 * Draw text using virtual 320x200 coordinates (vx, vy).
 * Automatically scales (vx, vy) by (scaleX, scaleY).
 */
int drawTextVirtual(SDL_Renderer* renderer,
                    FontManager* fontManager,
                    TextCache* textCache,
                    const std::string& text,
                    int vx, int vy,
                    SDL_Color color,
                    FontType fontType = FontType::Normal,
                    TextAlign align = TextAlign::Left,
                    float scaleX = 1.0f,
                    float scaleY = 1.0f,
                    SDL_Color highlightColor = {121, 72, 52, 255},
                    SDL_Color shadowColor = {0, 0, 0, 255});

/**
 * Draw a menu / list option with selection highlight.
 */
int drawOption(SDL_Renderer* renderer,
               FontManager* fontManager,
               TextCache* textCache,
               const std::string& text,
               int x, int y, int width,
               bool selected,
               SDL_Color textColor,
               SDL_Color highlightColor,
               FontType fontType = FontType::Normal,
               float scaleX = 1.0f,
               float scaleY = 1.0f,
               SDL_Color textHighlightColor = {121, 72, 52, 255},
               SDL_Color textShadowColor = {0, 0, 0, 255});

} // namespace Viceroy