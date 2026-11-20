#include "rendering/SettlementRenderer.h"
#include "rendering/EntityRenderer.h"

namespace Viceroy {

int SettlementRenderer::getColonySpriteIndex(uint8_t stockadeLevel) {
    return EntityRenderer::getColonySpriteIndex(stockadeLevel);
}

int SettlementRenderer::getIndianVillageSpriteIndex(uint8_t nation) {
    return EntityRenderer::getIndianVillageSpriteIndex(nation);
}

void SettlementRenderer::renderColony(SDL_Renderer* renderer,
                                      const CachedSpriteSheet& icons,
                                      uint8_t stockadeLevel, uint8_t nation,
                                      int targetX, int targetY,
                                      const ColonyRenderOptions& options) {
    EntityRenderer::renderColony(renderer, icons, stockadeLevel, nation,
                                 targetX, targetY, options.zoomFactor,
                                 options.scaleX, options.scaleY,
                                 options.centerOverCell, options.cellW, options.cellH,
                                 options.targetInScreenPixels);
}

void SettlementRenderer::renderIndianVillage(SDL_Renderer* renderer,
                                             const CachedSpriteSheet& icons,
                                             uint8_t nation, int mission, bool isCapital,
                                             int targetX, int targetY,
                                             const VillageRenderOptions& options) {
    EntityRenderer::renderIndianVillage(renderer, icons, nation, mission, isCapital,
                                        targetX, targetY, options.zoomFactor,
                                        options.scaleX, options.scaleY,
                                        options.centerOverCell, options.palette,
                                        options.gameData, options.exclamCount,
                                        options.exclamColor, options.rivalNationBg,
                                        options.exclamThreatValue,
                                        options.targetInScreenPixels);
}

} // namespace Viceroy
