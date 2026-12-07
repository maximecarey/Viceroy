#include "RenderUtils.h"

#include <algorithm>
#include <cassert>
#include <cmath>

#include "AssetManager.h"
#include "EntityRenderer.h"
#include "FontManager.h"
#include "PaletteConstants.h"
#include "RenderedTextTexture.h"
#include "TextCache.h"
#include "colonize/Font.h"

namespace Viceroy {

// ============================================================================
// Rectangle & Primitive Drawing
// ============================================================================

bool drawFilledRect(SDL_Renderer* renderer,
                    SDL_Color color,
                    int x, int y, int width, int height,
                    float scaleX,
                    float scaleY) {
    if (!renderer || width <= 0 || height <= 0) {
        return false;
    }

    const int scaledX = static_cast<int>(x * scaleX);
    const int scaledY = static_cast<int>(y * scaleY);
    const int scaledW = std::max(1, static_cast<int>(width * scaleX));
    const int scaledH = std::max(1, static_cast<int>(height * scaleY));

    SDL_Rect r{scaledX, scaledY, scaledW, scaledH};
    Uint8 prevR = 0, prevG = 0, prevB = 0, prevA = 0;
    SDL_GetRenderDrawColor(renderer, &prevR, &prevG, &prevB, &prevA);
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_RenderFillRect(renderer, &r);
    SDL_SetRenderDrawColor(renderer, prevR, prevG, prevB, prevA);
    return true;
}

bool drawFilledRect(SDL_Renderer* renderer,
                    SDL_Color color,
                    const SDL_Rect& rect,
                    float scaleX,
                    float scaleY) {
    return drawFilledRect(renderer, color, rect.x, rect.y, rect.w, rect.h, scaleX, scaleY);
}

bool drawStrokedRect(SDL_Renderer* renderer,
                     SDL_Color color,
                     int strokeWidth,
                     int x, int y,
                     int width,
                     int height,
                     float scaleX,
                     float scaleY) {
    if (!renderer || width <= 0 || height <= 0 || strokeWidth <= 0) {
        return false;
    }

    strokeWidth = std::max(1, std::min(strokeWidth, std::min(width, height) / 2));

    const int scaledX = static_cast<int>(x * scaleX);
    const int scaledY = static_cast<int>(y * scaleY);
    const int scaledW = std::max(1, static_cast<int>(width * scaleX));
    const int scaledH = std::max(1, static_cast<int>(height * scaleY));
    const int scaledStrokeW = std::max(1, static_cast<int>(strokeWidth * scaleX));
    const int scaledStrokeH = std::max(1, static_cast<int>(strokeWidth * scaleY));

    Uint8 prevR = 0, prevG = 0, prevB = 0, prevA = 0;
    SDL_GetRenderDrawColor(renderer, &prevR, &prevG, &prevB, &prevA);
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);

    // Top border
    SDL_Rect topRect = {scaledX, scaledY, scaledW, scaledStrokeH};
    SDL_RenderFillRect(renderer, &topRect);

    // Bottom border
    SDL_Rect bottomRect = {scaledX, scaledY + scaledH - scaledStrokeH, scaledW, scaledStrokeH};
    SDL_RenderFillRect(renderer, &bottomRect);

    // Left border (between top and bottom)
    const int middleH = std::max(0, scaledH - 2 * scaledStrokeH);
    if (middleH > 0) {
        SDL_Rect leftRect = {scaledX, scaledY + scaledStrokeH, scaledStrokeW, middleH};
        SDL_RenderFillRect(renderer, &leftRect);

        // Right border (between top and bottom)
        SDL_Rect rightRect = {scaledX + scaledW - scaledStrokeW, scaledY + scaledStrokeH, scaledStrokeW, middleH};
        SDL_RenderFillRect(renderer, &rightRect);
    }

    SDL_SetRenderDrawColor(renderer, prevR, prevG, prevB, prevA);
    return true;
}

bool drawStrokedRect(SDL_Renderer* renderer,
                     SDL_Color color,
                     int strokeWidth,
                     const SDL_Rect& rect,
                     float scaleX,
                     float scaleY) {
    return drawStrokedRect(renderer, color, strokeWidth, rect.x, rect.y, rect.w, rect.h, scaleX, scaleY);
}

// ============================================================================
// Texture & Pattern Tiling
// ============================================================================

bool fillTiledTexture(SDL_Renderer* renderer,
                      SDL_Texture* texture,
                      const SDL_Rect& destRect,
                      const SDL_Rect* srcTile,
                      float scaleX,
                      float scaleY) {
    if (!renderer || !texture || destRect.w <= 0 || destRect.h <= 0) {
        return false;
    }

    int tileW = 0, tileH = 0;
    if (srcTile) {
        tileW = srcTile->w;
        tileH = srcTile->h;
    } else {
        SDL_QueryTexture(texture, nullptr, nullptr, &tileW, &tileH);
    }
    if (tileW <= 0 || tileH <= 0) {
        return false;
    }

    const int scaledTileW = std::max(1, static_cast<int>(tileW * scaleX));
    const int scaledTileH = std::max(1, static_cast<int>(tileH * scaleY));

    int startX = destRect.x - (destRect.x % scaledTileW);
    int startY = destRect.y - (destRect.y % scaledTileH);
    if (startX > destRect.x) startX -= scaledTileW;
    if (startY > destRect.y) startY -= scaledTileH;

    for (int ty = startY; ty < destRect.y + destRect.h; ty += scaledTileH) {
        for (int tx = startX; tx < destRect.x + destRect.w; tx += scaledTileW) {
            int x1 = std::max(tx, destRect.x);
            int y1 = std::max(ty, destRect.y);
            int x2 = std::min(tx + scaledTileW, destRect.x + destRect.w);
            int y2 = std::min(ty + scaledTileH, destRect.y + destRect.h);
            if (x2 <= x1 || y2 <= y1) continue;

            SDL_Rect dst = { x1, y1, x2 - x1, y2 - y1 };
            int srcOffX = static_cast<int>((x1 - tx) / scaleX);
            int srcOffY = static_cast<int>((y1 - ty) / scaleY);
            int srcW = static_cast<int>(dst.w / scaleX);
            int srcH = static_cast<int>(dst.h / scaleY);
            SDL_Rect src = {
                (srcTile ? srcTile->x : 0) + srcOffX,
                (srcTile ? srcTile->y : 0) + srcOffY,
                std::max(1, srcW),
                std::max(1, srcH)
            };
            SDL_RenderCopy(renderer, texture, &src, &dst);
        }
    }
    return true;
}

bool fillTiledRect(SDL_Renderer* renderer,
                   AssetManager* assetManager,
                   const SDL_Rect& destRect,
                   const std::string& spriteSheetFile,
                   size_t spriteIndex,
                   float scaleX,
                   float scaleY,
                   bool scaled) {
    if (!renderer || !assetManager || destRect.w <= 0 || destRect.h <= 0) {
        return false;
    }
    auto ss = assetManager->loadSpriteSheet(spriteSheetFile);
    if (!ss || spriteIndex >= ss->getSpriteCount()) {
        return false;
    }
    SDL_Texture* tile = ss->getSprite(spriteIndex);
    if (!tile) {
        return false;
    }

    SDL_Rect screenRect = scaled ? SDL_Rect{
        static_cast<int>(destRect.x * scaleX),
        static_cast<int>(destRect.y * scaleY),
        std::max(1, static_cast<int>(destRect.w * scaleX)),
        std::max(1, static_cast<int>(destRect.h * scaleY))
    } : destRect;
    return fillTiledTexture(renderer, tile, screenRect, nullptr, scaleX, scaleY);
}

// ============================================================================
// Sprite Drawing
// ============================================================================

bool drawSprite(SDL_Renderer* renderer,
                AssetManager* assetManager,
                const std::string& sheetName,
                size_t spriteIdx,
                int vx, int vy,
                float scaleX,
                float scaleY) {
    if (!renderer || !assetManager) return false;
    auto ss = assetManager->loadSpriteSheet(sheetName);
    if (!ss || spriteIdx >= ss->getSpriteCount()) return false;
    SDL_Texture* tex = ss->getSprite(spriteIdx);
    if (!tex) return false;

    int sw = 0, sh = 0;
    if (ss->data && spriteIdx < ss->data->getSpriteCount()) {
        sw = ss->data->getSprite(spriteIdx).getWidth();
        sh = ss->data->getSprite(spriteIdx).getHeight();
    } else {
        SDL_QueryTexture(tex, nullptr, nullptr, &sw, &sh);
    }
    if (sw <= 0 || sh <= 0) return false;

    SDL_Rect r{
        static_cast<int>(std::lround(vx * scaleX)),
        static_cast<int>(std::lround(vy * scaleY)),
        static_cast<int>(std::lround(sw * scaleX)),
        static_cast<int>(std::lround(sh * scaleY))
    };
    SDL_RenderCopy(renderer, tex, nullptr, &r);
    return true;
}

bool drawSpriteScaled(SDL_Renderer* renderer,
                      AssetManager* assetManager,
                      const std::string& sheetName,
                      size_t spriteIdx,
                      int vx, int vy,
                      int vw, int vh,
                      float scaleX,
                      float scaleY) {
    if (!renderer || !assetManager) return false;
    auto ss = assetManager->loadSpriteSheet(sheetName);
    if (!ss || spriteIdx >= ss->getSpriteCount()) return false;
    SDL_Texture* tex = ss->getSprite(spriteIdx);
    if (!tex) return false;

    SDL_Rect r{
        static_cast<int>(std::lround(vx * scaleX)),
        static_cast<int>(std::lround(vy * scaleY)),
        static_cast<int>(std::lround(vw * scaleX)),
        static_cast<int>(std::lround(vh * scaleY))
    };
    SDL_RenderCopy(renderer, tex, nullptr, &r);
    return true;
}

bool drawSpriteShadow(SDL_Renderer* renderer,
                      AssetManager* assetManager,
                      const std::string& sheetName,
                      size_t spriteIdx,
                      int vx, int vy,
                      int shadowOffsetX,
                      float scaleX,
                      float scaleY) {
    if (!renderer || !assetManager) return false;
    auto ss = assetManager->loadSpriteSheet(sheetName);
    if (!ss || spriteIdx >= ss->getSpriteCount()) return false;
    SDL_Texture* tex = ss->getSprite(spriteIdx);
    if (!tex) return false;

    int sw = 0, sh = 0;
    if (ss->data && spriteIdx < ss->data->getSpriteCount()) {
        sw = ss->data->getSprite(spriteIdx).getWidth();
        sh = ss->data->getSprite(spriteIdx).getHeight();
    } else {
        SDL_QueryTexture(tex, nullptr, nullptr, &sw, &sh);
    }
    if (sw <= 0 || sh <= 0) return false;

    SDL_Rect shadowR{
        static_cast<int>(std::lround((vx - shadowOffsetX) * scaleX)),
        static_cast<int>(std::lround(vy * scaleY)),
        static_cast<int>(std::lround(sw * scaleX)),
        static_cast<int>(std::lround(sh * scaleY))
    };
    SDL_SetTextureColorMod(tex, 0, 0, 0);
    SDL_RenderCopy(renderer, tex, nullptr, &shadowR);
    SDL_SetTextureColorMod(tex, 255, 255, 255);

    SDL_Rect r{
        static_cast<int>(std::lround(vx * scaleX)),
        static_cast<int>(std::lround(vy * scaleY)),
        static_cast<int>(std::lround(sw * scaleX)),
        static_cast<int>(std::lround(sh * scaleY))
    };
    SDL_RenderCopy(renderer, tex, nullptr, &r);
    return true;
}

// ============================================================================
// Text Rendering & Measurement
// ============================================================================

int measureText(const FontManager* fontManager,
                const std::string& text,
                FontType fontType) {
    if (!fontManager || !fontManager->isReady() || text.empty()) return 0;

    const Colonize::Font* font = fontManager->getFont(fontType);
    if (!font) font = fontManager->getNormalFont();
    if (!font) return 0;

    return font->measureTextWidth(text, 0);
}

int getLineHeight(const FontManager* fontManager,
                  FontType fontType) {
    if (!fontManager || !fontManager->isReady()) return 16;

    const Colonize::Font* font = fontManager->getFont(fontType);
    if (!font) font = fontManager->getNormalFont();
    if (!font) return 16;

    return font->getMaxHeight();
}

int drawText(SDL_Renderer* renderer,
             FontManager* fontManager,
             TextCache* textCache,
             const std::string& text,
             int x, int y,
             SDL_Color color,
             FontType fontType,
             TextAlign align,
             float scaleX,
             float scaleY,
             SDL_Color highlightColor,
             SDL_Color shadowColor) {
    if (!renderer || !fontManager || !fontManager->isReady() || text.empty()) {
        return 0;
    }

    const Colonize::Font* font = fontManager->getFont(fontType);
    if (!font) font = fontManager->getNormalFont();
    if (!font) return 0;

    if (highlightColor.a == 0) {
        highlightColor = EntityRenderer::getPaletteColor(nullptr, fontManager, PaletteIndex::BrownHighlight);
    }
    if (shadowColor.a == 0) {
        shadowColor = EntityRenderer::getPaletteColor(nullptr, fontManager, PaletteIndex::Black);
    }

    // Check cache for a pre-rendered texture
    const CachedTextEntry* cached = nullptr;
    if (textCache) {
        cached = textCache->find(text, color, fontType, scaleX, scaleY, highlightColor, shadowColor);
    }

    if (cached && cached->texture) {
        int startX = x;
        if (align == TextAlign::Center) {
            startX = x - cached->width / 2;
        } else if (align == TextAlign::Right) {
            startX = x - cached->width;
        }

        SDL_Rect dstRect = {startX, y, cached->width, cached->height};
        SDL_RenderCopy(renderer, cached->texture, nullptr, &dstRect);
        return cached->height;
    }

    Colonize::TextRenderOptions renderOptions;
    renderOptions.textColor = SDLUtil::toRGBA(color);
    renderOptions.highlightColor = SDLUtil::toRGBA(highlightColor);
    renderOptions.shadowColor = SDLUtil::toRGBA(shadowColor);

    Colonize::RenderedText renderedText = font->renderText(text, renderOptions);
    int scaledTextWidth = static_cast<int>(renderedText.width * scaleX);
    int scaledTextHeight = static_cast<int>(renderedText.height * scaleY);

    if (scaledTextWidth <= 0 || scaledTextHeight <= 0) {
        return 0;
    }

    SDL_Texture* texture = SDLUtil::createTextureFromRenderedText(renderer, renderedText);
    if (!texture) {
        return 0;
    }

    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);

    int startX = x;
    if (align == TextAlign::Center) {
        startX = x - scaledTextWidth / 2;
    } else if (align == TextAlign::Right) {
        startX = x - scaledTextWidth;
    }

    SDL_Rect dstRect = {startX, y, scaledTextWidth, scaledTextHeight};
    SDL_RenderCopy(renderer, texture, nullptr, &dstRect);

    if (textCache) {
        CachedTextEntry entry;
        entry.texture = texture;
        entry.width = scaledTextWidth;
        entry.height = scaledTextHeight;
        textCache->store(text, color, fontType, scaleX, scaleY, std::move(entry), highlightColor, shadowColor);
    } else {
        SDL_DestroyTexture(texture);
    }

    return scaledTextHeight;
}

int drawTextVirtual(SDL_Renderer* renderer,
                    FontManager* fontManager,
                    TextCache* textCache,
                    const std::string& text,
                    int vx, int vy,
                    SDL_Color color,
                    FontType fontType,
                    TextAlign align,
                    float scaleX,
                    float scaleY,
                    SDL_Color highlightColor,
                    SDL_Color shadowColor) {
    int screenX = static_cast<int>(std::lround(vx * scaleX));
    int screenY = static_cast<int>(std::lround(vy * scaleY));
    return drawText(renderer, fontManager, textCache, text, screenX, screenY,
                    color, fontType, align, scaleX, scaleY, highlightColor, shadowColor);
}

int drawOption(SDL_Renderer* renderer,
               FontManager* fontManager,
               TextCache* textCache,
               const std::string& text,
               int x, int y, int width,
               bool selected,
               SDL_Color textColor,
               SDL_Color highlightColor,
               FontType fontType,
               float scaleX,
               float scaleY,
               SDL_Color textHighlightColor,
               SDL_Color textShadowColor) {
    if (!renderer) return 0;
    int lineHeight = getLineHeight(fontManager, fontType);

    if (selected) {
        drawFilledRect(renderer, highlightColor, x, y, width, lineHeight, scaleX, scaleY);
    }

    int indent = 5;
    int screenX = static_cast<int>((x + indent) * scaleX);
    int screenY = static_cast<int>(y * scaleY);
    drawText(renderer, fontManager, textCache, text, screenX, screenY, textColor,
             fontType, TextAlign::Left, scaleX, scaleY, textHighlightColor, textShadowColor);

    return lineHeight;
}

int drawResourceIconSequence(SDL_Renderer* renderer,
                             AssetManager* assetManager,
                             FontManager* fontManager,
                             TextCache* textCache,
                             const std::string& sheetName,
                             const std::vector<size_t>& spriteIndices,
                             int startX, int startY,
                             int availableWidth,
                             bool drawNumber,
                             float scaleX,
                             float scaleY,
                             int overlaySpriteIdx,
                             bool center,
                             int defaultStep,
                             int minStep,
                             bool suppressBadge) {
    if (!renderer || spriteIndices.empty() || availableWidth <= 0) {
        return 0;
    }

    int count = static_cast<int>(spriteIndices.size());

    // 1. Determine sprite dimensions from sprite sheet
    int spriteW = 8;
    if (assetManager) {
        auto sheet = assetManager->loadSpriteSheet(sheetName);
        if (sheet && sheet->data && !spriteIndices.empty() && spriteIndices[0] < sheet->data->getSpriteCount()) {
            spriteW = sheet->data->getSprite(spriteIndices[0]).getWidth();
        }
    }

    if (defaultStep <= 0) {
        defaultStep = spriteW;
    }
    if (minStep <= 0) {
        minStep = std::max(2, spriteW / 2);
    }

    int actualStartX = startX;
    int boxW = 0;
    int boxH = 7;
    int textOffsetX = 1;
    int textW = 0;
    std::string countStr;

    if (fontManager) {
        countStr = std::to_string(count);
        textW = measureText(fontManager, countStr, FontType::Tiny);
        boxW = (count < 10) ? 5 : (textW + 2);
    }

    int availableSpan = std::max(0, availableWidth - spriteW);
    int effectiveMinStep = std::max(1, minStep);
    int maxPossible = (availableWidth >= spriteW) ? (1 + availableSpan / effectiveMinStep) : 1;
    int numIcons = std::clamp(count, 1, maxPossible);
    bool isCompacted = (count > numIcons);

    int step = defaultStep;
    int iconsStartX = actualStartX;
    int totalSpan = spriteW;

    if (numIcons > 1) {
        int totalWithDef = (numIcons - 1) * defaultStep;
        if (totalWithDef <= availableSpan) {
            step = defaultStep;
            totalSpan = spriteW + totalWithDef;
        } else {
            step = std::max(effectiveMinStep, availableSpan / (numIcons - 1));
            totalSpan = spriteW + (numIcons - 1) * step;
        }
    } else {
        step = 0;
        totalSpan = spriteW;
    }

    if (center && totalSpan < availableWidth) {
        int centerShift = (availableWidth - totalSpan) / 2;
        actualStartX += centerShift;
        iconsStartX += centerShift;
    }

    bool isCompressed = (numIcons > 1) && (step < defaultStep);
    bool shouldDrawNumber = drawNumber || (!suppressBadge && ((overlaySpriteIdx == 55) || isCompacted || isCompressed));

    // 3. Draw repeating resource icons
    for (int i = 0; i < numIcons; ++i) {
        int ix = iconsStartX + i * step;
        size_t sIdx = spriteIndices[i];
        int spriteDrawY = (sIdx == 22) ? (startY - 2) : (startY - 1);
        drawSprite(renderer, assetManager, sheetName, sIdx, ix, spriteDrawY, scaleX, scaleY);
        if (overlaySpriteIdx >= 0) {
            drawSprite(renderer, assetManager, sheetName, static_cast<size_t>(overlaySpriteIdx), ix, spriteDrawY, scaleX, scaleY);
        }
    }

    // 4. If drawNumber is requested or item is compacted, draw solid black badge
    if (shouldDrawNumber && fontManager) {
        int boxX = actualStartX;
        int boxY = startY;

        SDL_Color blackCol = EntityRenderer::getPaletteColor(assetManager, fontManager, PaletteIndex::Black);
        SDL_Color textCol = (overlaySpriteIdx == 55)
            ? EntityRenderer::getPaletteColor(assetManager, fontManager, PaletteIndex::DeficitRed)
            : EntityRenderer::getPaletteColor(assetManager, fontManager, PaletteIndex::White);

        drawFilledRect(renderer, blackCol, boxX, boxY, boxW, boxH, scaleX, scaleY);
        drawTextVirtual(renderer, fontManager, textCache, countStr, boxX + textOffsetX, boxY + 1,
                         textCol, FontType::Tiny, TextAlign::Left, scaleX, scaleY);
    }

    int finalSpan = std::max(totalSpan, shouldDrawNumber ? boxW : 0);
    return std::min(finalSpan, availableWidth);
}

int drawResourceIcons(SDL_Renderer* renderer,
                      AssetManager* assetManager,
                      FontManager* fontManager,
                      TextCache* textCache,
                      const std::string& sheetName,
                      size_t spriteIdx,
                      int count,
                      int startX, int startY,
                      int availableWidth,
                      bool drawNumber,
                      float scaleX,
                      float scaleY,
                      int overlaySpriteIdx,
                      bool center,
                      int defaultStep,
                      int minStep,
                      bool suppressBadge) {
    if (count <= 0) return 0;
    std::vector<size_t> indices(count, spriteIdx);
    return drawResourceIconSequence(renderer, assetManager, fontManager, textCache,
                                    sheetName, indices, startX, startY, availableWidth,
                                    drawNumber, scaleX, scaleY, overlaySpriteIdx,
                                    center, defaultStep, minStep, suppressBadge);
}

DosResourceIconLayout computeDosResourceIconLayout(int spriteW,
                                                   int count,
                                                   int availableWidth,
                                                   int centerWidth) {
    DosResourceIconLayout layout{};
    if (count <= 0 || spriteW <= 0 || availableWidth <= 0) {
        return layout;
    }

    const int availableSpan = availableWidth - spriteW;
    int step = 1;
    if (count > 1) {
        const int rawStep = (availableSpan > 0) ? (availableSpan / (count - 1)) : 1;
        step = std::clamp(rawStep, 1, spriteW + 1);
    }

    const int rawSpanWithoutSprite = (count - 1) * step;
    int shift = 0;
    while (availableSpan >= 0 && (rawSpanWithoutSprite >> shift) > availableSpan && shift < 15) {
        ++shift;
    }

    const int shiftedSpan = rawSpanWithoutSprite >> shift;
    layout.shift = shift;
    layout.step = step;
    layout.totalSpan = shiftedSpan + spriteW;
    layout.numIcons = std::max(1, count >> shift);

    const int boxWidth = (layout.totalSpan < centerWidth - 1) ? centerWidth : availableWidth;
    const int remainder = boxWidth - layout.totalSpan;
    layout.startXOffset = (centerWidth != 0)
        ? ((remainder >= 0) ? (remainder / 2) : -((-remainder + 1) / 2))
        : 0;
    layout.forceBadge = (step == 1 && count > 1);
    return layout;
}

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
                         float scaleX,
                         float scaleY) {
    if (!renderer || count <= 0 || availableWidth <= 0) {
        return 0;
    }

    int spriteW = 8;
    if (assetManager) {
        auto sheet = assetManager->loadSpriteSheet(sheetName);
        if (sheet && sheet->data && spriteIdx < sheet->data->getSpriteCount()) {
            spriteW = sheet->data->getSprite(spriteIdx).getWidth();
        }
    }

    const DosResourceIconLayout layout =
        computeDosResourceIconLayout(spriteW, count, availableWidth, centerWidth);
    if (layout.numIcons <= 0) {
        return 0;
    }

    const int iconsStartX = startX + layout.startXOffset;
    for (int i = 0; i < layout.numIcons; ++i) {
        const int ix = iconsStartX + i * layout.step;
        drawSprite(renderer, assetManager, sheetName, spriteIdx, ix, startY + 1, scaleX, scaleY);
    }

    const bool shouldDrawBadge = alwaysShowNumbers || layout.forceBadge;
    if (shouldDrawBadge && fontManager) {
        const std::string countStr = std::to_string(count);
        const int textW = measureText(fontManager, countStr, FontType::Tiny);
        const int boxW = (count < 10) ? 5 : (textW + 2);
        const int boxH = 7;
        const int boxX = iconsStartX + 2;
        const int boxY = startY + 2;

        const SDL_Color blackCol =
            EntityRenderer::getPaletteColor(assetManager, fontManager, PaletteIndex::Black);
        const SDL_Color whiteCol =
            EntityRenderer::getPaletteColor(assetManager, fontManager, PaletteIndex::White);

        drawFilledRect(renderer, blackCol, boxX, boxY, boxW, boxH, scaleX, scaleY);
        drawTextVirtual(renderer, fontManager, textCache, countStr, boxX + 1, boxY + 1,
                        whiteCol, FontType::Tiny, TextAlign::Left, scaleX, scaleY);
    }

    return std::min(layout.totalSpan, availableWidth);
}

} // namespace Viceroy