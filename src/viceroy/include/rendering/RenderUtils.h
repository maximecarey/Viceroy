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
// Resource & Commodity Rendering
// ========================================================================

/**
 * Draw repeating resource icons with generic compacting, optional count badge, and optional overlay.
 *
 * @param renderer Active SDL renderer.
 * @param assetManager Active asset manager.
 * @param fontManager Active font manager.
 * @param textCache Optional text cache.
 * @param sheetName Sprite sheet name (e.g. "ICONS.SS").
 * @param spriteIdx Sprite index in the sprite sheet.
 * @param count Number of resource units to represent.
 * @param startX Left virtual X coordinate.
 * @param startY Top virtual Y coordinate.
 * @param availableWidth Maximum virtual width available for rendering.
 * @param drawNumber If true, draws a solid black badge with the count in white tiny font on top when compacted.
 * @param scaleX Horizontal scale factor.
 * @param scaleY Vertical scale factor.
 * @param overlaySpriteIdx Optional overlay sprite index (e.g. Red X = 55 for food deficit, or -1 for none).
 * @param center If true and icons fit within availableWidth, centers them within availableWidth.
 * @param defaultStep Default spacing between icons when uncompacted (0 to auto-detect from sprite width).
 * @param minStep Minimum spacing between icons when compacted (0 to auto-detect).
 * @return Virtual width consumed by the rendered icons.
 */
int drawResourceIcons(SDL_Renderer* renderer,
                      AssetManager* assetManager,
                      FontManager* fontManager,
                      TextCache* textCache,
                      const std::string& sheetName,
                      size_t spriteIdx,
                      int count,
                      int startX, int startY,
                      int availableWidth,
                      bool drawNumber = false,
                      float scaleX = 1.0f,
                      float scaleY = 1.0f,
                      int overlaySpriteIdx = -1,
                      bool center = false,
                      int defaultStep = 0,
                      int minStep = 0,
                      bool suppressBadge = false);

/**
 * Draws a heterogeneous sequence of repeating resource icons horizontally with space fitting.
 *
 * @param renderer SDL renderer.
 * @param assetManager Asset manager to load sprites.
 * @param fontManager Font manager for number mode.
 * @param textCache Text cache for text rendering.
 * @param sheetName Sprite sheet name (e.g. "ICONS.SS").
 * @param spriteIndices Vector of sprite indices for each icon.
 * @param startX Starting X position in virtual coordinates.
 * @param startY Starting Y position in virtual coordinates.
 * @param availableWidth Maximum width allowed for this group.
 * @param drawNumber True if count badge should be drawn over the icons.
 * @param scaleX Horizontal render scale.
 * @param scaleY Vertical render scale.
 * @param overlaySpriteIdx Optional overlay sprite index (-1 for none).
 * @param center Center icons within availableWidth if total span < availableWidth.
 * @param defaultStep Default spacing between consecutive icon origins.
 * @param minStep Minimum allowable spacing between icon origins when compressed.
 * @return Virtual width consumed by the rendered icons.
 */
int drawResourceIconSequence(SDL_Renderer* renderer,
                             AssetManager* assetManager,
                             FontManager* fontManager,
                             TextCache* textCache,
                             const std::string& sheetName,
                             const std::vector<size_t>& spriteIndices,
                             int startX, int startY,
                             int availableWidth,
                             bool drawNumber = false,
                             float scaleX = 1.0f,
                             float scaleY = 1.0f,
                             int overlaySpriteIdx = -1,
                             bool center = false,
                             int defaultStep = 0,
                             int minStep = 0,
                             bool suppressBadge = false);

/**
 * Result of computing the authentic MS-DOS resource icon strip layout
 * (VICEROY.EXE FUN_1097_0004 / FUN_1097_0174).
 */
struct DosResourceIconLayout {
    int numIcons = 0;
    int step = 0;
    int shift = 0;
    int totalSpan = 0;
    int startXOffset = 0;
    bool forceBadge = false;
};

/**
 * Compute authentic MS-DOS resource icon spacing, halving shift, centering
 * offset, and forced number badge flag (`step == 1 && count > 1`).
 */
DosResourceIconLayout computeDosResourceIconLayout(int spriteW,
                                                   int count,
                                                   int availableWidth,
                                                   int centerWidth);

/**
 * Render homogeneous resource icons using exact MS-DOS Colonization layout and
 * badge rules (`FUN_1097_0004` / `FUN_1097_0174` / `FUN_1097_00de`).
 */
int drawDosResourceIcons(SDL_Renderer* renderer,
                         AssetManager* assetManager,
                         FontManager* fontManager,
                         TextCache* textCache,
                         const std::string& sheetName,
                         size_t spriteIdx,
                         int count,
                         int startX, int startY,
                         int availableWidth,
                         int centerWidth,
                         bool alwaysShowNumbers,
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