#include "rendering/UnitRenderer.h"
#include "rendering/EntityRenderer.h"

namespace Viceroy {

UnitRenderer::~UnitRenderer() {
    clearCache();
}

UnitRenderer::UnitRenderer(UnitRenderer&& other) noexcept
    : _glyphCache(std::move(other._glyphCache)) {
    other._glyphCache.clear();
}

UnitRenderer& UnitRenderer::operator=(UnitRenderer&& other) noexcept {
    if (this != &other) {
        clearCache();
        _glyphCache = std::move(other._glyphCache);
        other._glyphCache.clear();
    }
    return *this;
}

void UnitRenderer::clearCache() {
    EntityRenderer::clearOrderGlyphCache(_glyphCache);
}

void UnitRenderer::render(SDL_Renderer* renderer,
                          const CachedSpriteSheet& icons,
                          const Colonize::Font* tinyFont,
                          const Colonize::UnitData& unit,
                          int screenCellX, int screenCellY,
                          float zoomFactor, float scaleX, float scaleY,
                          bool isStacked,
                          const Colonize::Palette* palette,
                          const Colonize::GameData* gameData,
                          int humanNation) {
    EntityRenderer::renderUnitComposite(renderer, icons, tinyFont, _glyphCache, unit,
                                        screenCellX, screenCellY, zoomFactor, scaleX, scaleY,
                                        isStacked, palette, gameData, humanNation);
}

void UnitRenderer::renderVirtual(SDL_Renderer* renderer,
                                 const CachedSpriteSheet& icons,
                                 const Colonize::Font* tinyFont,
                                 const Colonize::UnitData& unit,
                                 int virtualX, int virtualY,
                                 float scaleX, float scaleY,
                                 bool isStacked,
                                 const Colonize::Palette* palette,
                                 const Colonize::GameData* gameData,
                                 int humanNation) {
    EntityRenderer::renderUnitCompositeVirtual(renderer, icons, tinyFont, _glyphCache, unit,
                                               virtualX, virtualY, scaleX, scaleY,
                                               isStacked, palette, gameData, humanNation);
}

} // namespace Viceroy
