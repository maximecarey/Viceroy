#include "rendering/ResourceRenderer.h"
#include "rendering/RenderUtils.h"

namespace Viceroy {

int ResourceRenderer::renderSequence(SDL_Renderer* renderer,
                                     const std::string& sheetName,
                                     const std::vector<size_t>& spriteIndices,
                                     int startX, int startY,
                                     const ResourceRenderOptions& options) const {
    return drawResourceIconSequence(renderer, _assetManager, _fontManager, _textCache,
                                    sheetName, spriteIndices, startX, startY,
                                    options.availableWidth, options.drawNumber,
                                    options.scaleX, options.scaleY,
                                    options.overlaySpriteIdx, options.center,
                                    options.defaultStep, options.minStep,
                                    options.suppressBadge);
}

int ResourceRenderer::renderIcons(SDL_Renderer* renderer,
                                  const std::string& sheetName,
                                  size_t spriteIdx,
                                  int count,
                                  int startX, int startY,
                                  const ResourceRenderOptions& options) const {
    return drawResourceIcons(renderer, _assetManager, _fontManager, _textCache,
                             sheetName, spriteIdx, count, startX, startY,
                             options.availableWidth, options.drawNumber,
                             options.scaleX, options.scaleY,
                             options.overlaySpriteIdx, options.center,
                             options.defaultStep, options.minStep,
                             options.suppressBadge);
}

} // namespace Viceroy
