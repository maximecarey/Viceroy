#include "MapViewportWidget.h"

#include "colonize/MadsPack.h"
#include "colonize/Palette.h"
#include "colonize/PhysSprites.h"

#include <cassert>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <unordered_set>

#include "PaletteConstants.h"
#include "AssetManager.h"
#include "FontManager.h"
#include "EntityRenderer.h"

namespace Viceroy {

namespace {

SDL_Window* getFocusedWindow() {
    if (SDL_Window* window = SDL_GetMouseFocus()) {
        return window;
    }
    return SDL_GetKeyboardFocus();
}

} // namespace

GameState& MapViewportWidget::gameState() {
    assert(_gameState && "MapViewportWidget must be bound to a GameState before use");
    return *_gameState;
}

const GameState& MapViewportWidget::gameState() const {
    assert(_gameState && "MapViewportWidget must be bound to a GameState before use");
    return *_gameState;
}

MapViewportWidget::~MapViewportWidget() {
    clearTextureCaches();
}

MapViewportWidget::MapViewportWidget(MapViewportWidget&& other) noexcept {
    *this = std::move(other);
}

MapViewportWidget& MapViewportWidget::operator=(MapViewportWidget&& other) noexcept {
    if (this != &other) {
        clearTextureCaches();
        _gameState = other._gameState;
        _assetsPath = std::move(other._assetsPath);
        _selectedTileX = other._selectedTileX;
        _selectedTileY = other._selectedTileY;
        _scrollTileX = other._scrollTileX;
        _scrollTileY = other._scrollTileY;
        _mouseScreenX = other._mouseScreenX;
        _mouseScreenY = other._mouseScreenY;
        _terrainSpriteData = std::move(other._terrainSpriteData);
        _physSpriteData = std::move(other._physSpriteData);
        _iconsSpriteData = std::move(other._iconsSpriteData);
        _showHiddenTerrain = other._showHiddenTerrain;
        _selectionBlinkBaseTime = other._selectionBlinkBaseTime;
        _masterMapTexture = other._masterMapTexture;
        _mapDirty = other._mapDirty;
        _blendTextureCache = std::move(other._blendTextureCache);
        _shorelineTextureCache = std::move(other._shorelineTextureCache);
        _orderGlyphCache = std::move(other._orderGlyphCache);

        other._masterMapTexture = nullptr;
        other._gameState = nullptr;
    }
    return *this;
}

void MapViewportWidget::clearTextureCaches() {
    if (_masterMapTexture) {
        SDL_DestroyTexture(_masterMapTexture);
        _masterMapTexture = nullptr;
    }
    for (auto& [key, texture] : _blendTextureCache) {
        if (texture) {
            SDL_DestroyTexture(texture);
        }
    }
    _blendTextureCache.clear();
    for (auto& [key, texture] : _shorelineTextureCache) {
        if (texture) {
            SDL_DestroyTexture(texture);
        }
    }
    _shorelineTextureCache.clear();
    EntityRenderer::clearOrderGlyphCache(_orderGlyphCache);
    _mapDirty = true;
}

void MapViewportWidget::initialize() {
    gameState().setZoomLevel(std::clamp(gameState().getZoomLevel(), 0, 3));

    int targetTileX = gameState().getActiveUnitMapX();
    int targetTileY = gameState().getActiveUnitMapY();
    if (targetTileX <= 0 && targetTileY <= 0) {
        targetTileX = gameState().getViewportX();
        targetTileY = gameState().getViewportY();
    }
    if (targetTileX <= 0 && targetTileY <= 0) {
        targetTileX = Colonize::MAP_WIDTH / 2;
        targetTileY = Colonize::MAP_HEIGHT / 2;
    }

    _selectedTileX = std::clamp(targetTileX, 0, Colonize::MAP_WIDTH - 1);
    _selectedTileY = std::clamp(targetTileY, 0, Colonize::MAP_HEIGHT - 1);
    resetSelectionBlink();

    centerOnTile(_selectedTileX, _selectedTileY);

    // Seed edge-scroll with a safe in-viewport position until first mouse motion event.
    int screenWidth = 320;
    int screenHeight = 200;
    if (SDL_Window* window = getFocusedWindow()) {
        SDL_GetWindowSize(window, &screenWidth, &screenHeight);
    }
    const SDL_Rect viewportRect = getViewportRect(screenWidth, screenHeight);
    _mouseScreenX = viewportRect.x + (viewportRect.w / 2);
    _mouseScreenY = viewportRect.y + (viewportRect.h / 2);
}

void MapViewportWidget::resetSelectionBlink() {
    _selectionBlinkBaseTime = SDL_GetTicks();
}

bool MapViewportWidget::isSelectionBlinkVisible(uint32_t currentTicks) const {
    return ((currentTicks - _selectionBlinkBaseTime) % 1000) < 500;
}

bool MapViewportWidget::isSelectionBlinkVisible() const {
    return isSelectionBlinkVisible(SDL_GetTicks());
}

void MapViewportWidget::handleMouseMotion(int screenX, int screenY) {
    _mouseScreenX = screenX;
    _mouseScreenY = screenY;
}

void MapViewportWidget::handleMouseWheel(int wheelDelta) {
    if (wheelDelta == 0) {
        return;
    }
    changeZoomLevel(gameState().getZoomLevel() + (wheelDelta > 0 ? -1 : 1), _mouseScreenX, _mouseScreenY);
}

void MapViewportWidget::handleMouseClick(int screenX, int screenY) {
    int tileX = 0;
    int tileY = 0;
    if (screenPointToMapTile(screenX, screenY, tileX, tileY)) {
        _selectedTileX = tileX;
        _selectedTileY = tileY;
        resetSelectionBlink();

        // Select / cycle through player's units at this tile
        const int humanNation = gameState().getHumanPlayerIndex();
        if (humanNation >= 0) {
            std::vector<int> playerUnitsAtTile;
            const auto& units = gameState().getUnits();
            for (int i = 0; i < static_cast<int>(units.size()); ++i) {
                const auto& u = units[i];
                if (u.type != 0xFF && u.x == tileX && u.y == tileY && u.owner == static_cast<uint8_t>(humanNation)) {
                    playerUnitsAtTile.push_back(i);
                }
            }
            if (!playerUnitsAtTile.empty()) {
                int nextUnit = playerUnitsAtTile[0];
                const int currentActive = gameState().getActiveUnitIndex();
                for (size_t k = 0; k < playerUnitsAtTile.size(); ++k) {
                    if (playerUnitsAtTile[k] == currentActive) {
                        nextUnit = playerUnitsAtTile[(k + 1) % playerUnitsAtTile.size()];
                        break;
                    }
                }
                gameState().setActiveUnitIndex(nextUnit);
            } else {
                gameState().setActiveUnitIndex(-1);
            }
        } else {
            gameState().setActiveUnitIndex(-1);
        }

        syncViewportState();
    }
}

void MapViewportWidget::handleRightClick(int screenX, int screenY) {
    int tileX = 0;
    int tileY = 0;
    if (screenPointToMapTile(screenX, screenY, tileX, tileY)) {
        _selectedTileX = tileX;
        _selectedTileY = tileY;
        resetSelectionBlink();
        gameState().setActiveUnitIndex(-1);
        centerOnSelectedTile();
    }
}

void MapViewportWidget::nudgeScroll(int nativePixelsX, int nativePixelsY) {
    _scrollTileX += static_cast<float>(nativePixelsX) / static_cast<float>(getNativeTileSize());
    _scrollTileY += static_cast<float>(nativePixelsY) / static_cast<float>(getNativeTileSize());
    clampScroll();
    syncViewportState();
}

void MapViewportWidget::updateAutoScroll(float deltaTime) {
    SDL_Window* window = getFocusedWindow();
    if (!window) {
        return;
    }

    int screenWidth = 320;
    int screenHeight = 200;
    SDL_GetWindowSize(window, &screenWidth, &screenHeight);

    const int edgeThreshold = std::max(4, static_cast<int>(1.0f * (static_cast<float>(screenWidth) / 320.0f)));
    const int nativeTileSize = getNativeTileSize();
    const float scrollPixelsPerSecond = 96.0f;
    float deltaX = 0.0f;
    float deltaY = 0.0f;

    if (_mouseScreenX <= edgeThreshold) {
        deltaX = -1.0f;
    } else if (_mouseScreenX >= screenWidth - edgeThreshold) {
        deltaX = 1.0f;
    }

    if (_mouseScreenY <= edgeThreshold) {
        deltaY = -1.0f;
    } else if (_mouseScreenY >= screenHeight - edgeThreshold) {
        deltaY = 1.0f;
    }

    if (deltaX != 0.0f || deltaY != 0.0f) {
        const float tileDelta = (scrollPixelsPerSecond * deltaTime) / static_cast<float>(nativeTileSize);
        _scrollTileX += deltaX * tileDelta;
        _scrollTileY += deltaY * tileDelta;
        clampScroll();
        syncViewportState();
    }
}

void MapViewportWidget::buildMasterMapTexture(SDL_Renderer* renderer, AssetManager& assetManager) {
    if (!ensureMapRenderAssetsLoaded(assetManager)) {
        return;
    }

    auto terrain = assetManager.loadSpriteSheet("TERRAIN.SS");
    auto phys = assetManager.loadSpriteSheet("PHYS0.SS");
    if (!terrain) {
        return;
    }

    const int masterWidth = Colonize::MAP_WIDTH * 16;
    const int masterHeight = Colonize::MAP_HEIGHT * 16;

    if (!_masterMapTexture) {
        _masterMapTexture = SDL_CreateTexture(
            renderer,
            SDL_PIXELFORMAT_RGBA8888,
            SDL_TEXTUREACCESS_TARGET,
            masterWidth,
            masterHeight
        );
        if (!_masterMapTexture) {
            return;
        }
        SDL_SetTextureBlendMode(_masterMapTexture, SDL_BLENDMODE_BLEND);
    }

    SDL_Texture* prevTarget = SDL_GetRenderTarget(renderer);
    if (SDL_SetRenderTarget(renderer, _masterMapTexture) != 0) {
        return;
    }

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);

    // 1. Render base terrain tiles
    for (int tileY = 0; tileY < Colonize::MAP_HEIGHT; ++tileY) {
        for (int tileX = 0; tileX < Colonize::MAP_WIDTH; ++tileX) {
            const int terrainIndex = getTerrainTileIndex(getTerrainByte(tileX, tileY), tileY);
            SDL_Texture* texture = terrain->getSprite(static_cast<size_t>(terrainIndex));
            if (!texture) {
                continue;
            }
            SDL_Rect dstRect{tileX * 16, tileY * 16, 16, 16};
            SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
        }
    }

    // 2. Render terrain blending
    for (int tileY = 0; tileY < Colonize::MAP_HEIGHT; ++tileY) {
        for (int tileX = 0; tileX < Colonize::MAP_WIDTH; ++tileX) {
            renderTerrainBlendingToMaster(renderer, assetManager, tileX, tileY);
        }
    }

    // 3. Render shorelines
    if (phys) {
        for (int tileY = 0; tileY < Colonize::MAP_HEIGHT; ++tileY) {
            for (int tileX = 0; tileX < Colonize::MAP_WIDTH; ++tileX) {
                renderShorelinesToMaster(renderer, assetManager, tileX, tileY, *phys);
            }
        }
    }

    // 4. Render improvements (plowed fields, mines)
    if (phys) {
        for (int tileY = 0; tileY < Colonize::MAP_HEIGHT; ++tileY) {
            for (int tileX = 0; tileX < Colonize::MAP_WIDTH; ++tileX) {
                SDL_Rect dstRect{tileX * 16, tileY * 16, 16, 16};

                // Improvements (Plowed field / Mine)
                const int impIndex = getImprovementSpriteIndex(tileX, tileY);
                if (impIndex >= 0) {
                    SDL_Texture* texture = phys->getSprite(static_cast<size_t>(impIndex));
                    if (texture) {
                        SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
                    }
                }
            }
        }
    }

    // 5. Render features and resources
    if (phys) {
        for (int tileY = 0; tileY < Colonize::MAP_HEIGHT; ++tileY) {
            for (int tileX = 0; tileX < Colonize::MAP_WIDTH; ++tileX) {
                SDL_Rect dstRect{tileX * 16, tileY * 16, 16, 16};

                // Physical features (hills, mountains, rivers, forests)
                for (int physIndex : getPhysSpriteIndices(tileX, tileY)) {
                    SDL_Texture* texture = phys->getSprite(static_cast<size_t>(physIndex));
                    if (texture) {
                        SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
                    }
                }

                // Natural resources and Lost City Rumors
                const int resourceIndex = getResourceSpriteIndex(tileX, tileY);
                if (resourceIndex >= 0) {
                    SDL_Texture* resourceTexture = phys->getSprite(static_cast<size_t>(resourceIndex));
                    if (resourceTexture) {
                        SDL_RenderCopy(renderer, resourceTexture, nullptr, &dstRect);
                    }
                }
            }
        }
    }

    // 6. Render roads (on top of features and resources)
    if (phys) {
        for (int tileY = 0; tileY < Colonize::MAP_HEIGHT; ++tileY) {
            for (int tileX = 0; tileX < Colonize::MAP_WIDTH; ++tileX) {
                SDL_Rect dstRect{tileX * 16, tileY * 16, 16, 16};

                // Roads (center hub + 8 directional spokes)
                for (int roadIndex : getRoadSpriteIndices(tileX, tileY)) {
                    SDL_Texture* texture = phys->getSprite(static_cast<size_t>(roadIndex));
                    if (texture) {
                        SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
                    }
                }
            }
        }
    }

    // 7. Render Indian villages and colonies
    auto icons = assetManager.loadSpriteSheet("ICONS.SS");
    if (icons) {
        renderIndianVillagesToMaster(renderer, *icons);
        renderColoniesToMaster(renderer, *icons);
    }

    SDL_SetRenderTarget(renderer, prevTarget);
    _mapDirty = false;
}

void MapViewportWidget::renderIndianVillagesToMaster(SDL_Renderer* renderer, const CachedSpriteSheet& iconTextures) {
    for (const auto& tr : gameState().getTribes()) {
        if (tr.x < 0 || tr.x >= Colonize::MAP_WIDTH || tr.y < 0 || tr.y >= Colonize::MAP_HEIGHT) {
            continue;
        }
        EntityRenderer::renderIndianVillage(renderer, iconTextures, tr.nation, tr.mission, tr.state.capital != 0,
                                            tr.x * 16, tr.y * 16, 1.0f, 1.0f, 1.0f, true);
    }
}

void MapViewportWidget::renderColoniesToMaster(SDL_Renderer* renderer, const CachedSpriteSheet& iconTextures) {
    for (const auto& col : gameState().getColonies()) {
        if (col.x < 0 || col.x >= Colonize::MAP_WIDTH || col.y < 0 || col.y >= Colonize::MAP_HEIGHT) {
            continue;
        }
        EntityRenderer::renderColony(renderer, iconTextures, col.buildings.stockade, col.nation,
                                     col.x * 16, col.y * 16, 1.0f, 1.0f, 1.0f, true);
    }
}

void MapViewportWidget::renderColonyLabels(SDL_Renderer* renderer, FontManager* fontManager,
                                          const SDL_Rect& viewportRect, float scaleX, float scaleY) {
    if (!fontManager || !fontManager->isReady()) {
        return;
    }

    const Colonize::Font* regularFont = fontManager->getFont(FontType::Normal);
    if (!regularFont) {
        regularFont = fontManager->getNormalFont();
    }
    const Colonize::Font* tinyFont = fontManager->getFont(FontType::Tiny);
    if (!tinyFont) {
        tinyFont = regularFont;
    }
    if (!regularFont && !tinyFont) {
        return;
    }

    const int nativeTileSize = getNativeTileSize();
    const float visibleTilesW = static_cast<float>(kViewportWidth) / static_cast<float>(nativeTileSize);
    const float visibleTilesH = static_cast<float>(kViewportHeight) / static_cast<float>(nativeTileSize);

    const int srcX = static_cast<int>(std::floor(_scrollTileX * 16.0f));
    const int srcY = static_cast<int>(std::floor(_scrollTileY * 16.0f));

    const int startTileX = std::max(0, static_cast<int>(std::floor(_scrollTileX)) - 1);
    const int startTileY = std::max(0, static_cast<int>(std::floor(_scrollTileY)) - 1);
    const int endTileX = std::min(Colonize::MAP_WIDTH, static_cast<int>(std::ceil(_scrollTileX + visibleTilesW)) + 1);
    const int endTileY = std::min(Colonize::MAP_HEIGHT, static_cast<int>(std::ceil(_scrollTileY + visibleTilesH)) + 1);

    for (const auto& col : gameState().getColonies()) {
        if (col.x < startTileX || col.x >= endTileX || col.y < startTileY || col.y >= endTileY) {
            continue;
        }

        const int screenCenterX = viewportRect.x + static_cast<int>(std::lround((col.x * 16 + 8 - srcX) * scaleX));
        const int screenCenterY = viewportRect.y + static_cast<int>(std::lround((col.y * 16 + 8 - srcY) * scaleY));
        const int screenBottomY = viewportRect.y + static_cast<int>(std::lround(((col.y + 1) * 16 - srcY) * scaleY));

        // 1. Draw Population number centered in the middle of the colony (pure unhinted glyph, no highlight, no shadow)
        if (tinyFont) {
            std::string popStr = std::to_string(col.population);
            Colonize::TextRenderOptions popOptions;
            popOptions.textColor = Colonize::RGBA{255, 255, 255, 255};
            popOptions.highlightColor = Colonize::RGBA{0, 0, 0, 0}; // No highlights
            popOptions.shadowColor = Colonize::RGBA{0, 0, 0, 0};    // No shadows
            Colonize::RenderedText renderedPop = tinyFont->renderText(popStr, popOptions);
            if (renderedPop.width > 0 && renderedPop.height > 0 && !renderedPop.pixels.empty()) {
                int minX = renderedPop.width, maxX = -1;
                int minY = renderedPop.height, maxY = -1;
                for (int y = 0; y < renderedPop.height; ++y) {
                    for (int x = 0; x < renderedPop.width; ++x) {
                        if (renderedPop.pixels[y * renderedPop.width + x].a > 0) {
                            minX = std::min(minX, x);
                            maxX = std::max(maxX, x);
                            minY = std::min(minY, y);
                            maxY = std::max(maxY, y);
                        }
                    }
                }
                if (maxX >= minX && maxY >= minY) {
                    SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormatFrom(
                        renderedPop.pixels.data(), renderedPop.width, renderedPop.height,
                        32, renderedPop.width * 4, SDL_PIXELFORMAT_RGBA32
                    );
                    if (surf) {
                        SDL_Texture* popTex = SDL_CreateTextureFromSurface(renderer, surf);
                        if (popTex) {
                            SDL_SetTextureBlendMode(popTex, SDL_BLENDMODE_BLEND);
                            const float visualCenterX = (minX + maxX + 1) / 2.0f;
                            const float visualCenterY = (minY + maxY + 1) / 2.0f;
                            const int posX = screenCenterX - static_cast<int>(std::lround(visualCenterX * scaleX));
                            const int posY = screenCenterY - static_cast<int>(std::lround(visualCenterY * scaleY));
                            const int texW = static_cast<int>(std::lround(renderedPop.width * scaleX));
                            const int texH = static_cast<int>(std::lround(renderedPop.height * scaleY));

                            // Pure white text without shadow
                            SDL_Rect popDst{posX, posY, texW, texH};
                            SDL_RenderCopy(renderer, popTex, nullptr, &popDst);

                            SDL_DestroyTexture(popTex);
                        }
                        SDL_FreeSurface(surf);
                    }
                }
            }
        }

        // 2. Draw Colony Name below tile using regular font (pure unhinted glyph, no highlight, 1px black drop shadow)
        if (regularFont) {
            std::string nameStr(col.name);
            if (!nameStr.empty()) {
                Colonize::TextRenderOptions nameOptions;
                nameOptions.textColor = Colonize::RGBA{255, 255, 255, 255};
                nameOptions.highlightColor = Colonize::RGBA{0, 0, 0, 0}; // No highlights
                nameOptions.shadowColor = Colonize::RGBA{0, 0, 0, 0};    // No internal glyph shadows
                Colonize::RenderedText renderedName = regularFont->renderText(nameStr, nameOptions);
                if (renderedName.width > 0 && renderedName.height > 0 && !renderedName.pixels.empty()) {
                    int minX = renderedName.width, maxX = -1;
                    for (int y = 0; y < renderedName.height; ++y) {
                        for (int x = 0; x < renderedName.width; ++x) {
                            if (renderedName.pixels[y * renderedName.width + x].a > 0) {
                                minX = std::min(minX, x);
                                maxX = std::max(maxX, x);
                            }
                        }
                    }
                    if (maxX >= minX) {
                        SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormatFrom(
                            renderedName.pixels.data(), renderedName.width, renderedName.height,
                            32, renderedName.width * 4, SDL_PIXELFORMAT_RGBA32
                        );
                        if (surf) {
                            SDL_Texture* nameTex = SDL_CreateTextureFromSurface(renderer, surf);
                            if (nameTex) {
                                SDL_SetTextureBlendMode(nameTex, SDL_BLENDMODE_BLEND);
                                const float visualCenterX = (minX + maxX + 1) / 2.0f;
                                const int posX = screenCenterX - static_cast<int>(std::lround(visualCenterX * scaleX));
                                const int posY = screenBottomY + static_cast<int>(std::lround(1.0f * scaleY));
                                const int texW = static_cast<int>(std::lround(renderedName.width * scaleX));
                                const int texH = static_cast<int>(std::lround(renderedName.height * scaleY));
                                const int shadowOffX = std::max(1, static_cast<int>(std::lround(1.0f * scaleX)));
                                const int shadowOffY = std::max(1, static_cast<int>(std::lround(1.0f * scaleY)));

                                // Black drop shadow (RGB 0, 0, 0)
                                SDL_Rect shadowDst{posX + shadowOffX, posY + shadowOffY, texW, texH};
                                SDL_SetTextureColorMod(nameTex, 0, 0, 0);
                                SDL_RenderCopy(renderer, nameTex, nullptr, &shadowDst);

                                // White foreground text (RGB 255, 255, 255)
                                SDL_Rect nameDst{posX, posY, texW, texH};
                                SDL_SetTextureColorMod(nameTex, 255, 255, 255);
                                SDL_RenderCopy(renderer, nameTex, nullptr, &nameDst);

                                SDL_DestroyTexture(nameTex);
                            }
                            SDL_FreeSurface(surf);
                        }
                    }
                }
            }
        }
    }
}

int MapViewportWidget::getUnitSpriteIndex(const Colonize::UnitData& unit) const {
    return EntityRenderer::getUnitSpriteIndex(unit);
}

SDL_Color MapViewportWidget::getUnitNationColor(const Colonize::UnitData& unit) const {
    return EntityRenderer::getUnitNationColor(unit);
}

char MapViewportWidget::getUnitOrderShortcut(uint8_t order) const {
    return EntityRenderer::getUnitOrderShortcut(order);
}

void MapViewportWidget::renderUnits(SDL_Renderer* renderer, AssetManager& assetManager, FontManager* fontManager,
                                   const SDL_Rect& viewportRect, float scaleX, float scaleY) {
    auto icons = assetManager.loadSpriteSheet("ICONS.SS");
    if (!icons) {
        return;
    }

    const Colonize::Font* tinyFont = nullptr;
    if (fontManager && fontManager->isReady()) {
        tinyFont = fontManager->getFont(FontType::Tiny);
        if (!tinyFont) {
            tinyFont = fontManager->getNormalFont();
        }
    }

    const int nativeTileSize = getNativeTileSize();
    const float visibleTilesW = static_cast<float>(kViewportWidth) / static_cast<float>(nativeTileSize);
    const float visibleTilesH = static_cast<float>(kViewportHeight) / static_cast<float>(nativeTileSize);

    const int startTileX = std::max(0, static_cast<int>(std::floor(_scrollTileX)) - 1);
    const int startTileY = std::max(0, static_cast<int>(std::floor(_scrollTileY)) - 1);
    const int endTileX = std::min(Colonize::MAP_WIDTH, static_cast<int>(std::ceil(_scrollTileX + visibleTilesW)) + 1);
    const int endTileY = std::min(Colonize::MAP_HEIGHT, static_cast<int>(std::ceil(_scrollTileY + visibleTilesH)) + 1);
    _colonyTileIndices.clear();
    for (const auto& col : gameState().getColonies()) {
        if (col.x >= 0 && col.x < Colonize::MAP_WIDTH && col.y >= 0 && col.y < Colonize::MAP_HEIGHT) {
            _colonyTileIndices.insert(col.y * Colonize::MAP_WIDTH + col.x);
        }
    }

    _tileGroups.clear();

    const auto& units = gameState().getUnits();
    const int activeUnitIdx = gameState().getActiveUnitIndex();

    for (int i = 0; i < static_cast<int>(units.size()); ++i) {
        const auto& u = units[i];
        if (u.type == 0xFF || u.x >= Colonize::MAP_WIDTH || u.y >= Colonize::MAP_HEIGHT) {
            continue;
        }
        if (u.x < startTileX || u.x >= endTileX || u.y < startTileY || u.y >= endTileY) {
            continue;
        }

        const int tileIdx = u.y * Colonize::MAP_WIDTH + u.x;
        auto& group = _tileGroups[tileIdx];
        group.unitCount++;

        if (i == activeUnitIdx) {
            group.hasActiveUnit = true;
            group.topUnitIdx = i;
        } else if (!group.hasActiveUnit) {
            if (group.topUnitIdx == -1) {
                group.topUnitIdx = i;
            } else {
                const auto& curTop = units[group.topUnitIdx];
                const uint8_t tileTerrain = getTerrainByte(u.x, u.y);
                const bool isWater = (tileTerrain & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;

                if (isWater) {
                    const bool curIsNaval = (curTop.type >= 13 && curTop.type <= 18);
                    const bool newIsNaval = (u.type >= 13 && u.type <= 18);
                    if (!curIsNaval && newIsNaval) {
                        group.topUnitIdx = i;
                    }
                } else {
                    const bool curFortified = (curTop.order == 5 || curTop.order == 6);
                    const bool newFortified = (u.order == 5 || u.order == 6);
                    if (!curFortified && newFortified) {
                        group.topUnitIdx = i;
                    }
                }
            }
        }
    }

    const bool blinkVisible = isSelectionBlinkVisible();

    auto getScreenX = [&](float tileCoord) {
        return viewportRect.x + static_cast<int>(std::lround((tileCoord - _scrollTileX) * nativeTileSize * scaleX));
    };
    auto getScreenY = [&](float tileCoord) {
        return viewportRect.y + static_cast<int>(std::lround((tileCoord - _scrollTileY) * nativeTileSize * scaleY));
    };

    const float zoomFactor = static_cast<float>(nativeTileSize) / 16.0f;

    for (const auto& [tileIdx, group] : _tileGroups) {
        if (group.topUnitIdx < 0) continue;

        const bool hasColony = (_colonyTileIndices.find(tileIdx) != _colonyTileIndices.end());
        // Units in colonies are garrisoned and represented by the colony icon, unless active
        if (hasColony && !group.hasActiveUnit) {
            continue;
        }

        // Active unit blinks on and off
        if (group.hasActiveUnit && !blinkVisible) {
            continue;
        }

        const int tileX = tileIdx % Colonize::MAP_WIDTH;
        const int tileY = tileIdx / Colonize::MAP_WIDTH;

        const int screenX0 = getScreenX(static_cast<float>(tileX));
        const int screenY0 = getScreenY(static_cast<float>(tileY));
        const int screenX1 = getScreenX(static_cast<float>(tileX + 1));
        const int screenY1 = getScreenY(static_cast<float>(tileY + 1));
        const int cellW = screenX1 - screenX0;
        const int cellH = screenY1 - screenY0;

        const auto& unit = units[group.topUnitIdx];
        const SDL_Color nationColor = getUnitNationColor(unit);

        // Highly zoomed out: render simple nation-colored dot
        if (nativeTileSize < 8) {
            SDL_SetRenderDrawColor(renderer, nationColor.r, nationColor.g, nationColor.b, 255);
            SDL_Rect r{screenX0, screenY0, cellW, cellH};
            SDL_RenderFillRect(renderer, &r);
            continue;
        }

        EntityRenderer::renderUnitComposite(renderer, *icons, tinyFont, _orderGlyphCache,
                                            unit, screenX0, screenY0, zoomFactor, scaleX, scaleY,
                                            group.unitCount > 1, assetManager.getDefaultPalette().get());
    }
}

int MapViewportWidget::getUnitShadowOffsetX(float zoomFactor, float scaleX) const {
    return EntityRenderer::getUnitShadowOffsetX(zoomFactor, scaleX);
}

SDL_Point MapViewportWidget::getUnitBadgeNativeOffset(const Colonize::UnitData& unit, int spriteW) const {
    return EntityRenderer::getUnitBadgeNativeOffset(unit, spriteW);
}

void MapViewportWidget::render(SDL_Renderer* renderer, AssetManager& assetManager, FontManager* fontManager) {
    if (_mapDirty || !_masterMapTexture) {
        buildMasterMapTexture(renderer, assetManager);
    }

    if (!_masterMapTexture) {
        return;
    }

    int screenWidth = 320;
    int screenHeight = 200;
    SDL_GetRendererOutputSize(renderer, &screenWidth, &screenHeight);
    const SDL_Rect viewportRect = getViewportRect(screenWidth, screenHeight);
    const float scaleX = static_cast<float>(screenWidth) / 320.0f;
    const float scaleY = static_cast<float>(screenHeight) / 200.0f;
    const int nativeTileSize = getNativeTileSize();

    const float visibleTilesW = static_cast<float>(kViewportWidth) / static_cast<float>(nativeTileSize);
    const float visibleTilesH = static_cast<float>(kViewportHeight) / static_cast<float>(nativeTileSize);

    SDL_Rect srcRect{
        static_cast<int>(std::floor(_scrollTileX * 16.0f)),
        static_cast<int>(std::floor(_scrollTileY * 16.0f)),
        static_cast<int>(std::ceil(visibleTilesW * 16.0f)),
        static_cast<int>(std::ceil(visibleTilesH * 16.0f))
    };

    if (srcRect.x < 0) srcRect.x = 0;
    if (srcRect.y < 0) srcRect.y = 0;
    if (srcRect.x + srcRect.w > Colonize::MAP_WIDTH * 16) {
        srcRect.w = (Colonize::MAP_WIDTH * 16) - srcRect.x;
    }
    if (srcRect.y + srcRect.h > Colonize::MAP_HEIGHT * 16) {
        srcRect.h = (Colonize::MAP_HEIGHT * 16) - srcRect.y;
    }

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderFillRect(renderer, &viewportRect);
    SDL_RenderSetClipRect(renderer, &viewportRect);

    SDL_RenderCopy(renderer, _masterMapTexture, &srcRect, &viewportRect);

    // Draw units on the map
    renderUnits(renderer, assetManager, fontManager, viewportRect, scaleX, scaleY);

    // Draw dynamic colony labels
    renderColonyLabels(renderer, fontManager, viewportRect, scaleX, scaleY);

    // Draw selection frame on top
    const int startTileX = std::max(0, static_cast<int>(std::floor(_scrollTileX)));
    const int startTileY = std::max(0, static_cast<int>(std::floor(_scrollTileY)));
    const int endTileX = std::min(Colonize::MAP_WIDTH, static_cast<int>(std::ceil(_scrollTileX + visibleTilesW)) + 1);
    const int endTileY = std::min(Colonize::MAP_HEIGHT, static_cast<int>(std::ceil(_scrollTileY + visibleTilesH)) + 1);

    const int activeUnitIdx = gameState().getActiveUnitIndex();
    const auto* activeUnit = gameState().getUnit(activeUnitIdx);
    const bool unitSelected = (activeUnit != nullptr && activeUnit->type != 0xFF);

    if (!unitSelected && isSelectionBlinkVisible() &&
        _selectedTileX >= startTileX && _selectedTileX < endTileX &&
        _selectedTileY >= startTileY && _selectedTileY < endTileY) {
        auto getScreenX = [&](float tileCoord) {
            return viewportRect.x + static_cast<int>(std::lround((tileCoord - _scrollTileX) * nativeTileSize * scaleX));
        };
        auto getScreenY = [&](float tileCoord) {
            return viewportRect.y + static_cast<int>(std::lround((tileCoord - _scrollTileY) * nativeTileSize * scaleY));
        };
        SDL_Rect selectionRect{
            getScreenX(static_cast<float>(_selectedTileX)),
            getScreenY(static_cast<float>(_selectedTileY)),
            getScreenX(static_cast<float>(_selectedTileX + 1)) - getScreenX(static_cast<float>(_selectedTileX)),
            getScreenY(static_cast<float>(_selectedTileY + 1)) - getScreenY(static_cast<float>(_selectedTileY))
        };
        SDL_Color selectionColor = {255, 255, 255, 255};
        if (const auto pal = assetManager.getDefaultPalette()) {
            const auto c = pal->getColor(PaletteIndex::White);
            selectionColor = SDL_Color{c.r, c.g, c.b, 255};
        }
        SDL_SetRenderDrawColor(renderer, selectionColor.r, selectionColor.g, selectionColor.b, selectionColor.a);
        const int thickness = std::max(1, static_cast<int>(std::lround(std::min(scaleX, scaleY))));
        for (int i = 0; i < thickness; ++i) {
            SDL_Rect r = {selectionRect.x + i, selectionRect.y + i, selectionRect.w - 2 * i, selectionRect.h - 2 * i};
            if (r.w > 0 && r.h > 0) {
                SDL_RenderDrawRect(renderer, &r);
            }
        }
    }

    SDL_RenderSetClipRect(renderer, nullptr);
}

void MapViewportWidget::changeZoomLevel(int newZoomLevel, int anchorScreenX, int anchorScreenY) {
    const int clampedZoomLevel = std::clamp(newZoomLevel, 0, 3);
    if (clampedZoomLevel == gameState().getZoomLevel()) {
        return;
    }

    int screenWidth = 320;
    int screenHeight = 200;
    if (SDL_Window* window = getFocusedWindow()) {
        SDL_GetWindowSize(window, &screenWidth, &screenHeight);
    }

    const SDL_Rect viewportRect = getViewportRect(screenWidth, screenHeight);
    if (anchorScreenX < viewportRect.x || anchorScreenX >= viewportRect.x + viewportRect.w ||
        anchorScreenY < viewportRect.y || anchorScreenY >= viewportRect.y + viewportRect.h) {
        anchorScreenX = viewportRect.x + (viewportRect.w / 2);
        anchorScreenY = viewportRect.y + (viewportRect.h / 2);
    }

    const float scaleX = static_cast<float>(screenWidth) / 320.0f;
    const float scaleY = static_cast<float>(screenHeight) / 200.0f;
    const float oldTileSize = static_cast<float>(getNativeTileSize());
    const float nativeAnchorX = static_cast<float>(anchorScreenX - viewportRect.x) / std::max(scaleX, 0.001f);
    const float nativeAnchorY = static_cast<float>(anchorScreenY - viewportRect.y) / std::max(scaleY, 0.001f);
    const float anchorWorldTileX = _scrollTileX + (nativeAnchorX / oldTileSize);
    const float anchorWorldTileY = _scrollTileY + (nativeAnchorY / oldTileSize);

    gameState().setZoomLevel(clampedZoomLevel);

    const float newTileSize = static_cast<float>(getNativeTileSize());
    _scrollTileX = anchorWorldTileX - (nativeAnchorX / newTileSize);
    _scrollTileY = anchorWorldTileY - (nativeAnchorY / newTileSize);
    clampScroll();
    syncViewportState();
}

void MapViewportWidget::centerOnTile(int tileX, int tileY) {
    const float halfVisibleTilesX = (static_cast<float>(kViewportWidth) / static_cast<float>(getNativeTileSize())) * 0.5f;
    const float halfVisibleTilesY = (static_cast<float>(kViewportHeight) / static_cast<float>(getNativeTileSize())) * 0.5f;
    _scrollTileX = static_cast<float>(tileX) - halfVisibleTilesX;
    _scrollTileY = static_cast<float>(tileY) - halfVisibleTilesY;
    clampScroll();
    syncViewportState();
}

void MapViewportWidget::centerOnSelectedTile() {
    centerOnTile(_selectedTileX, _selectedTileY);
}

SDL_Rect MapViewportWidget::getViewportRect(int screenWidth, int screenHeight) const {
    const float scaleX = static_cast<float>(screenWidth) / 320.0f;
    const float scaleY = static_cast<float>(screenHeight) / 200.0f;
    return SDL_Rect{
        static_cast<int>(std::lround(kViewportX * scaleX)),
        static_cast<int>(std::lround(kViewportY * scaleY)),
        static_cast<int>(std::lround(kViewportWidth * scaleX)),
        static_cast<int>(std::lround(kViewportHeight * scaleY))
    };
}

int MapViewportWidget::getNativeTileSize() const {
    return 16 >> std::clamp(gameState().getZoomLevel(), 0, 3);
}

void MapViewportWidget::clampScroll() {
    const float visibleTilesX = static_cast<float>(kViewportWidth) / static_cast<float>(getNativeTileSize());
    const float visibleTilesY = static_cast<float>(kViewportHeight) / static_cast<float>(getNativeTileSize());
    const float maxScrollX = std::max(0.0f, static_cast<float>(Colonize::MAP_WIDTH) - visibleTilesX);
    const float maxScrollY = std::max(0.0f, static_cast<float>(Colonize::MAP_HEIGHT) - visibleTilesY);

    _scrollTileX = std::clamp(_scrollTileX, 0.0f, maxScrollX);
    _scrollTileY = std::clamp(_scrollTileY, 0.0f, maxScrollY);
}

void MapViewportWidget::syncViewportState() {
    const float halfVisibleTilesX = (static_cast<float>(kViewportWidth) / static_cast<float>(getNativeTileSize())) * 0.5f;
    const float halfVisibleTilesY = (static_cast<float>(kViewportHeight) / static_cast<float>(getNativeTileSize())) * 0.5f;
    const int centerTileX = std::clamp(static_cast<int>(std::round(_scrollTileX + halfVisibleTilesX)), 0, Colonize::MAP_WIDTH - 1);
    const int centerTileY = std::clamp(static_cast<int>(std::round(_scrollTileY + halfVisibleTilesY)), 0, Colonize::MAP_HEIGHT - 1);
    gameState().setViewport(centerTileX, centerTileY);
    gameState().setActiveUnitMapPosition(_selectedTileX, _selectedTileY);
}

bool MapViewportWidget::screenPointToMapTile(int screenX, int screenY, int& tileX, int& tileY) const {
    int windowWidth = 320;
    int windowHeight = 200;
    if (SDL_Window* window = getFocusedWindow()) {
        SDL_GetWindowSize(window, &windowWidth, &windowHeight);
    }

    const SDL_Rect viewportRect = getViewportRect(windowWidth, windowHeight);
    if (screenX < viewportRect.x || screenX >= viewportRect.x + viewportRect.w ||
        screenY < viewportRect.y || screenY >= viewportRect.y + viewportRect.h) {
        return false;
    }

    const float scaleX = static_cast<float>(windowWidth) / 320.0f;
    const float scaleY = static_cast<float>(windowHeight) / 200.0f;
    const float localNativeX = static_cast<float>(screenX - viewportRect.x) / std::max(scaleX, 0.001f);
    const float localNativeY = static_cast<float>(screenY - viewportRect.y) / std::max(scaleY, 0.001f);
    const float tileXFloat = _scrollTileX + (localNativeX / static_cast<float>(getNativeTileSize()));
    const float tileYFloat = _scrollTileY + (localNativeY / static_cast<float>(getNativeTileSize()));

    tileX = std::clamp(static_cast<int>(std::floor(tileXFloat)), 0, Colonize::MAP_WIDTH - 1);
    tileY = std::clamp(static_cast<int>(std::floor(tileYFloat)), 0, Colonize::MAP_HEIGHT - 1);
    return true;
}

bool MapViewportWidget::ensureMapRenderAssetsLoaded(AssetManager& assetManager) {
    auto terrain = assetManager.loadSpriteSheet("TERRAIN.SS");
    if (!terrain) {
        return false;
    }
    auto phys = assetManager.loadSpriteSheet("PHYS0.SS");
    if (!phys) {
        return false;
    }
    auto icons = assetManager.loadSpriteSheet("ICONS.SS");
    if (!icons) {
        return false;
    }

    _terrainSpriteData = terrain->data;
    _physSpriteData = phys->data;
    _iconsSpriteData = icons->data;
    return (_terrainSpriteData != nullptr && _physSpriteData != nullptr && _iconsSpriteData != nullptr);
}

int MapViewportWidget::getBaseTerrainType(uint8_t terrainByte, int tileY) const {
    const bool isWater = (terrainByte & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    const bool isArctic = (tileY == 0 || tileY == Colonize::MAP_HEIGHT - 1);
    if (isWater && !isArctic) {
        return -1;
    }
    if (isArctic) {
        return 9; // Arctic
    }
    int baseTile = terrainByte & Colonize::TerrainFeature::TerrainTypeMask;
    if (baseTile == 1) {
        const bool hasForest = (terrainByte & Colonize::TerrainFeature::LightForest) != 0 ||
                               (terrainByte & Colonize::TerrainFeature::HeavyForest) != 0;
        if (hasForest) {
            baseTile = 8; // Cacti
        }
    }
    return baseTile;
}

int MapViewportWidget::getAssignedLandTileIndex(uint8_t terrainByte, int tileY) const {
    if (tileY == 0 || tileY == Colonize::MAP_HEIGHT - 1) {
        return 9; // Arctic
    }
    int baseTile = terrainByte & Colonize::TerrainFeature::TerrainTypeMask;
    if (baseTile == 1) {
        const bool hasForest = (terrainByte & Colonize::TerrainFeature::LightForest) != 0 ||
                               (terrainByte & Colonize::TerrainFeature::HeavyForest) != 0;
        if (hasForest) {
            baseTile = 8; // Cacti
        }
    }
    return std::clamp(baseTile, 0, 9);
}

int MapViewportWidget::getNeighborBlendTerrainType(int fromTileX, int fromTileY, int neighborTileX, int neighborTileY, int centerType) const {
    if (neighborTileX < 0 || neighborTileX >= Colonize::MAP_WIDTH ||
        neighborTileY < 0 || neighborTileY >= Colonize::MAP_HEIGHT) {
        if (neighborTileY < 0 || neighborTileY >= Colonize::MAP_HEIGHT) {
            return (centerType != 9) ? 9 : -1; // Arctic at top/bottom map edges
        }
        return -1;
    }

    const uint8_t neighborTerrain = getTerrainByte(neighborTileX, neighborTileY);
    const bool isNeighborArctic = (neighborTileY == 0 || neighborTileY == Colonize::MAP_HEIGHT - 1);
    const bool isNeighborWater = !isNeighborArctic && ((neighborTerrain & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea);

    if (!isNeighborWater) {
        // Direct land neighbor
        const int neighborType = getBaseTerrainType(neighborTerrain, neighborTileY);
        return (neighborType != centerType) ? neighborType : -1;
    }

    // Neighbor is a water tile (shoreline): check if this shoreline touches another land type
    static constexpr int s_dx[8] = {0, 1, 0, -1, 1, -1, 1, -1};
    static constexpr int s_dy[8] = {-1, 0, 1, 0, -1, -1, 1, 1};

    for (int i = 0; i < 8; ++i) {
        const int adjX = neighborTileX + s_dx[i];
        const int adjY = neighborTileY + s_dy[i];
        if (adjX == fromTileX && adjY == fromTileY) {
            continue; // Skip the origin land tile itself
        }
        if (adjX < 0 || adjX >= Colonize::MAP_WIDTH || adjY < 0 || adjY >= Colonize::MAP_HEIGHT) {
            if (adjY < 0 || adjY >= Colonize::MAP_HEIGHT) {
                if (centerType != 9) return 9; // Arctic
            }
            continue;
        }
        const uint8_t adjTerrain = getTerrainByte(adjX, adjY);
        const bool isAdjArctic = (adjY == 0 || adjY == Colonize::MAP_HEIGHT - 1);
        const bool isAdjLand = isAdjArctic || ((adjTerrain & Colonize::TerrainFeature::Sea) != Colonize::TerrainFeature::Sea);
        if (isAdjLand) {
            const int adjType = getBaseTerrainType(adjTerrain, adjY);
            if (adjType >= 0 && adjType != centerType) {
                return adjType;
            }
        }
    }

    return -1;
}

uint8_t MapViewportWidget::getTerrainByte(int tileX, int tileY) const {
    if (tileX < 0 || tileX >= Colonize::MAP_WIDTH || tileY < 0 || tileY >= Colonize::MAP_HEIGHT) {
        return 0xFF;
    }
    return gameState().getTile(0, tileX, tileY).full;
}

uint8_t MapViewportWidget::getLayer1Byte(int tileX, int tileY) const {
    if (tileX < 0 || tileX >= Colonize::MAP_WIDTH || tileY < 0 || tileY >= Colonize::MAP_HEIGHT) {
        return 0;
    }
    return gameState().getTile(1, tileX, tileY).full;
}

bool MapViewportWidget::isRoadAt(int tileX, int tileY) const {
    if (tileX < 0 || tileX >= Colonize::MAP_WIDTH || tileY < 0 || tileY >= Colonize::MAP_HEIGHT) {
        return false;
    }
    const uint8_t l0 = getTerrainByte(tileX, tileY);
    const bool isWater = (l0 & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isWater) {
        return false;
    }
    const uint8_t l1 = getLayer1Byte(tileX, tileY);
    return (l1 & 0x18) != 0;
}

bool MapViewportWidget::isRoadOrColonyAt(int tileX, int tileY) const {
    if (tileX < 0 || tileX >= Colonize::MAP_WIDTH || tileY < 0 || tileY >= Colonize::MAP_HEIGHT) {
        return false;
    }
    if (isRoadAt(tileX, tileY)) {
        return true;
    }
    for (const auto& col : gameState().getColonies()) {
        if (col.x == tileX && col.y == tileY) {
            return true;
        }
    }
    return false;
}

std::vector<int> MapViewportWidget::getRoadSpriteIndices(int tileX, int tileY) const {
    std::vector<int> indices;
    if (!isRoadAt(tileX, tileY)) {
        return indices;
    }

    // 8-directional road connections to adjacent roads or colonies
    if (isRoadOrColonyAt(tileX, tileY - 1))     indices.push_back(Colonize::PhysRoad::North);      // 81
    if (isRoadOrColonyAt(tileX + 1, tileY - 1)) indices.push_back(Colonize::PhysRoad::NorthEast);  // 82
    if (isRoadOrColonyAt(tileX + 1, tileY))     indices.push_back(Colonize::PhysRoad::East);       // 83
    if (isRoadOrColonyAt(tileX + 1, tileY + 1)) indices.push_back(Colonize::PhysRoad::SouthEast);  // 84
    if (isRoadOrColonyAt(tileX, tileY + 1))     indices.push_back(Colonize::PhysRoad::South);      // 85
    if (isRoadOrColonyAt(tileX - 1, tileY + 1)) indices.push_back(Colonize::PhysRoad::SouthWest);  // 86
    if (isRoadOrColonyAt(tileX - 1, tileY))     indices.push_back(Colonize::PhysRoad::West);       // 87
    if (isRoadOrColonyAt(tileX - 1, tileY - 1)) indices.push_back(Colonize::PhysRoad::NorthWest);  // 88

    // If completely isolated (no connections to neighbors or colonies), render isolated road dot (80)
    if (indices.empty()) {
        indices.push_back(Colonize::PhysRoad::Isolated); // 80
    }

    return indices;
}

int MapViewportWidget::getTerrainTileIndex(uint8_t terrainByte, int tileY) const {
    if (tileY == 0 || tileY == Colonize::MAP_HEIGHT - 1) {
        return 9; // Arctic ice land border
    }

    const bool isSea = (terrainByte & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isSea) {
        const int seaType = terrainByte & Colonize::TerrainFeature::TerrainTypeMask;
        if (seaType == 2) {
            return 11; // Sea Lane
        }
        return 10; // Ocean Water (Arctic Ocean 24 and Open Ocean 25 both use blue water base)
    }

    int baseTile = terrainByte & Colonize::TerrainFeature::TerrainTypeMask;
    if (baseTile == 1) {
        const bool hasForest = (terrainByte & Colonize::TerrainFeature::LightForest) != 0 ||
                               (terrainByte & Colonize::TerrainFeature::HeavyForest) != 0;
        if (hasForest) {
            baseTile = 8;
        }
    }

    return std::clamp(baseTile, 0, 11);
}

bool MapViewportWidget::hasFeatureAt(int tileX, int tileY, uint8_t featureMask) const {
    if (tileX < 0 || tileX >= Colonize::MAP_WIDTH || tileY < 0 || tileY >= Colonize::MAP_HEIGHT) {
        return false;
    }

    const uint8_t terrainByte = getTerrainByte(tileX, tileY);
    const bool isWater = (terrainByte & 0x10) != 0 && (terrainByte & 0x08) != 0;
    if (isWater && featureMask != Colonize::TerrainFeature::River) {
        return false;
    }

    if (featureMask == Colonize::TerrainFeature::Mountain) {
        return (terrainByte & 0xA0) == 0xA0; // Hills (0x20) + Prominent (0x80)
    }

    if (featureMask == Colonize::TerrainFeature::Hills) {
        return (terrainByte & 0x20) != 0 && (terrainByte & 0x80) == 0;
    }

    if (featureMask == Colonize::TerrainFeature::MajorRiver) {
        return (terrainByte & 0xC0) == 0xC0;
    }

    if (featureMask == Colonize::TerrainFeature::River) {
        return (terrainByte & 0x40) != 0;
    }

    return (terrainByte & featureMask) != 0;
}

std::vector<int> MapViewportWidget::getPhysSpriteIndices(int tileX, int tileY) const {
    std::vector<int> indices;

    const uint8_t tile = getTerrainByte(tileX, tileY);
    const bool isWater = (tile & 0x10) != 0 && (tile & 0x08) != 0;
    if (isWater) {
        return indices;
    }

    const int tileType = (tile & Colonize::TerrainFeature::TerrainTypeMask);
    const bool hasForest = (tile & 0x08) != 0 && (tile & 0x10) == 0;
    const bool isMountain = (tile & 0xA0) == 0xA0;
    const bool isHill = (tile & 0x20) != 0 && (tile & 0x80) == 0;
    const bool isMajorRiver = (tile & 0xC0) == 0xC0;
    const bool hasRiver = (tile & 0x40) != 0 && !isMajorRiver;

    auto getConnections = [this](int x, int y, uint8_t featureMask) {
        uint8_t connections = 0;
        if (hasFeatureAt(x + 1, y, featureMask)) connections |= Colonize::PhysConnection::East;
        if (hasFeatureAt(x - 1, y, featureMask)) connections |= Colonize::PhysConnection::West;
        if (hasFeatureAt(x, y + 1, featureMask)) connections |= Colonize::PhysConnection::South;
        if (hasFeatureAt(x, y - 1, featureMask)) connections |= Colonize::PhysConnection::North;
        return connections;
    };

    const bool isDesertWithForest = (tileType == 1) && hasForest;
    if (hasForest && !isDesertWithForest) {
        auto hasForestAt = [this](int x, int y) {
            if (x < 0 || x >= Colonize::MAP_WIDTH || y < 0 || y >= Colonize::MAP_HEIGHT) {
                return false;
            }
            const uint8_t neighbor = getTerrainByte(x, y);
            const bool neighborForest = (neighbor & 0x08) != 0 && (neighbor & 0x10) == 0;
            const bool isDesertCacti = (neighbor & Colonize::TerrainFeature::TerrainTypeMask) == 1 && neighborForest;
            return neighborForest && !isDesertCacti;
        };

        uint8_t forestConnections = 0;
        if (hasForestAt(tileX + 1, tileY)) forestConnections |= Colonize::PhysConnection::East;
        if (hasForestAt(tileX - 1, tileY)) forestConnections |= Colonize::PhysConnection::West;
        if (hasForestAt(tileX, tileY + 1)) forestConnections |= Colonize::PhysConnection::South;
        if (hasForestAt(tileX, tileY - 1)) forestConnections |= Colonize::PhysConnection::North;
        indices.push_back(Colonize::PhysBase::Forest + forestConnections);
    }

    if (isMountain) {
        indices.push_back(Colonize::PhysBase::Mountain + getConnections(tileX, tileY, Colonize::TerrainFeature::Mountain));
    } else if (isHill) {
        indices.push_back(Colonize::PhysBase::Hill + getConnections(tileX, tileY, Colonize::TerrainFeature::Hills));
    }

    if (isMajorRiver) {
        indices.push_back(Colonize::PhysBase::MajorRiver + getConnections(tileX, tileY, Colonize::TerrainFeature::MajorRiver));
    } else if (hasRiver) {
        indices.push_back(Colonize::PhysBase::SmallRiver + getConnections(tileX, tileY, Colonize::TerrainFeature::River));
    }

    return indices;
}

int MapViewportWidget::getImprovementSpriteIndex(int tileX, int tileY) const {
    if (tileX < 0 || tileX >= Colonize::MAP_WIDTH || tileY < 0 || tileY >= Colonize::MAP_HEIGHT) {
        return -1;
    }
    const uint8_t l1 = getLayer1Byte(tileX, tileY);
    const uint8_t l0 = getTerrainByte(tileX, tileY);
    const bool isWater = (l0 & 0x10) != 0 && (l0 & 0x08) != 0;
    if (isWater) {
        return -1;
    }

    const bool isImproved = (l1 & 0x40) != 0; // Plowed/Mined bit is 0x40
    if (!isImproved) {
        return -1;
    }

    const bool isMountain = (l0 & 0xA0) == 0xA0;
    const bool isHill = (l0 & 0x20) != 0 && (l0 & 0x80) == 0;
    if (isMountain || isHill) {
        return Colonize::PhysResource::SmallSilver; // Sprite 89 (Mine / Ore)
    }

    const bool isForest = (l0 & 0x08) != 0 && (l0 & 0x10) == 0;
    if (!isForest) {
        return Colonize::PhysMisc::PlowedField; // Sprite 149 (Plowed field)
    }

    return -1;
}

int MapViewportWidget::getResourceSpriteIndex(int tileX, int tileY) const {
    if (tileX < 1 || tileX >= Colonize::MAP_WIDTH - 1 || tileY < 1 || tileY >= Colonize::MAP_HEIGHT - 1) {
        return -1;
    }

    const uint8_t terrainByte = getTerrainByte(tileX, tileY);
    const uint8_t l1 = getLayer1Byte(tileX, tileY);
    const uint8_t l2 = gameState().getTile(2, tileX, tileY).full;
    const bool isWater = (terrainByte & 0x10) != 0 && (terrainByte & 0x08) != 0;
    const bool isForest = (terrainByte & 0x08) != 0 && (terrainByte & 0x10) == 0;
    const bool isDepleted = (l1 & 0x04) != 0;

    uint8_t offsetByte = gameState().getTail().unknown[0x264];
    if (offsetByte == 0) {
        offsetByte = gameState().getTail().unknown[0x6C];
    }
    const int prime = (offsetByte != 0) ? (offsetByte & 0x0F) : 8;
    const int lcr = (offsetByte != 0) ? ((offsetByte >> 4) & 0x0F) : 7;

    // 1. Lost City Rumours (only on land)
    if (!isWater) {
        static const int rumorPatterns[4][4] = {
            {2, 19, 96, 113},
            {36, 53, 70, 87},
            {10, 27, 104, 121},
            {44, 61, 78, 95}
        };
        const int rVal = (tileX + 64 * lcr + 68 * prime + (tileY / 4) * 12) % 128;
        const int rowMod = tileY % 4;
        bool isRumor = false;
        for (int i = 0; i < 4; ++i) {
            if (rumorPatterns[rowMod][i] == rVal) {
                isRumor = true;
                break;
            }
        }
        if (isRumor) {
            const uint8_t explorer = (l2 >> 4) & 0x0F;
            if (explorer == 0x0F) {
                return Colonize::PhysSpecial::LostCityRumour; // Sprite 103
            }
        }
    }

    // 2. Prime Resources
    static const int primePatterns[4][8] = {
        {0, 10, 17, 27, 34, 40, 51, 57},
        {4, 14, 21, 31, 38, 44, 55, 61},
        {2, 8, 19, 25, 32, 42, 49, 59},
        {6, 12, 23, 29, 36, 46, 53, 63}
    };

    const int rowMod = tileY % 4;

    if (isForest) {
        const int fVal = (tileX + 4 * prime + (tileY / 4) * 12 + 60) % 64;
        bool isPrime = false;
        for (int i = 0; i < 8; ++i) {
            if (primePatterns[rowMod][i] == fVal) {
                isPrime = true;
                break;
            }
        }
        if (isPrime && !isDepleted) {
            const int baseType = terrainByte & Colonize::TerrainFeature::TerrainTypeMask;
            switch (baseType) {
                case 0: return Colonize::PhysResource::Deer;     // Tundra / Boreal (Game)
                case 1: return Colonize::PhysResource::Oasis;    // Desert / Scrub (Oasis)
                case 2: return Colonize::PhysResource::Fur;      // Plains / Mixed (Beaver/Fur)
                case 3: return Colonize::PhysResource::Deer;     // Prairie / Broadleaf (Game)
                case 4: return Colonize::PhysResource::Pine;     // Grassland / Conifer (Timber/Pine)
                case 5: return Colonize::PhysResource::Pine;     // Savannah / Tropical (Timber/Pine)
                case 6: return Colonize::PhysResource::IronOre;  // Marsh / Wetland (Minerals)
                case 7: return Colonize::PhysResource::IronOre;  // Swamp / Rainforest (Minerals)
                default: return -1;
            }
        }
    } else {
        const int uVal = (tileX + 4 * prime + (tileY / 4) * 12) % 64;
        bool isPrime = false;
        for (int i = 0; i < 8; ++i) {
            if (primePatterns[rowMod][i] == uVal) {
                isPrime = true;
                break;
            }
        }
        if (isPrime) {
            if (isWater) {
                // Ocean / Sea: Fishery only if near land (within 2 tiles) and not depleted
                if (isDepleted) {
                    return -1;
                }
                bool nearLand = false;
                for (int dy = -2; dy <= 2 && !nearLand; ++dy) {
                    for (int dx = -2; dx <= 2; ++dx) {
                        int nx = tileX + dx;
                        int ny = tileY + dy;
                        if (nx >= 1 && nx < Colonize::MAP_WIDTH - 1 && ny >= 1 && ny < Colonize::MAP_HEIGHT - 1) {
                            uint8_t nTerrain = getTerrainByte(nx, ny);
                            if (!((nTerrain & 0x10) != 0 && (nTerrain & 0x08) != 0)) {
                                nearLand = true;
                                break;
                            }
                        }
                    }
                }
                if (nearLand) {
                    return Colonize::PhysResource::Fishery; // Sprite 96
                }
                return -1;
            }

            const bool isMountain = (terrainByte & 0xA0) == 0xA0;
            const bool isHill = (terrainByte & 0x20) != 0 && (terrainByte & 0x80) == 0;
            if (isMountain) {
                return isDepleted ? Colonize::PhysResource::SmallSilver : Colonize::PhysResource::BigSilver;
            }
            if (isHill) {
                return Colonize::PhysResource::IronOre;
            }

            if (isDepleted) {
                return -1;
            }

            const int baseType = terrainByte & Colonize::TerrainFeature::TerrainTypeMask;
            switch (baseType) {
                case 0: return Colonize::PhysResource::IronOre;    // Tundra (Minerals)
                case 1: return Colonize::PhysResource::Oasis;      // Desert (Oasis)
                case 2: return Colonize::PhysResource::Wheat;      // Plains (Wheat)
                case 3: return Colonize::PhysResource::Cotton;     // Prairie (Cotton)
                case 4: return Colonize::PhysResource::Tobacco;    // Grassland (Tobacco)
                case 5: return Colonize::PhysResource::SugarCane;  // Savannah (Sugar)
                case 6: return Colonize::PhysResource::IronOre;    // Marsh (Minerals)
                case 7: return Colonize::PhysResource::IronOre;    // Swamp (Minerals)
                default: return -1;
            }
        }
    }

    return -1;
}

int MapViewportWidget::getIndianVillageSpriteIndex(uint8_t nation) const {
    return EntityRenderer::getIndianVillageSpriteIndex(nation);
}

int MapViewportWidget::getColonySpriteIndex(uint8_t stockadeLevel) const {
    return EntityRenderer::getColonySpriteIndex(stockadeLevel);
}

void MapViewportWidget::renderTerrainBlendingToMaster(SDL_Renderer* renderer, AssetManager& assetManager,
                                                      int tileX, int tileY) {
    if (!_physSpriteData || !_terrainSpriteData) {
        return;
    }

    const uint8_t centerTerrain = getTerrainByte(tileX, tileY);
    const bool isCenterWater = (centerTerrain & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    const bool isCenterArctic = (tileY == 0 || tileY == Colonize::MAP_HEIGHT - 1);
    // Only land tiles (and arctic) receive dithered land blending
    if (isCenterWater && !isCenterArctic) {
        return;
    }

    const int centerType = getBaseTerrainType(centerTerrain, tileY);
    if (centerType < 0) {
        return;
    }

    const Colonize::Palette* terrainPalette = nullptr;
    if (_terrainSpriteData->hasPalette()) {
        terrainPalette = &_terrainSpriteData->getPalette();
    } else if (assetManager.getDefaultPalette()) {
        terrainPalette = assetManager.getDefaultPalette().get();
    }
    if (!terrainPalette) {
        return;
    }

    SDL_Rect dstRect{tileX * 16, tileY * 16, 16, 16};

    static constexpr int dx[4] = {0, 1, 0, -1};
    static constexpr int dy[4] = {-1, 0, 1, 0};

    for (int dir = 0; dir < 4; ++dir) {
        const int neighborX = tileX + dx[dir];
        const int neighborY = tileY + dy[dir];
        const int neighborType = getNeighborBlendTerrainType(tileX, tileY, neighborX, neighborY, centerType);
        if (neighborType < 0) {
            continue;
        }

        const int neighborTileIndex = (neighborType == 9) ? 9 : neighborType;
        const int maskSpriteIndex = Colonize::PhysSpecial::BlendNorth + dir;
        if (neighborTileIndex < 0 || neighborTileIndex >= static_cast<int>(_terrainSpriteData->getSpriteCount()) ||
            maskSpriteIndex < 0 || maskSpriteIndex >= static_cast<int>(_physSpriteData->getSpriteCount())) {
            continue;
        }

        const uint64_t key = (static_cast<uint64_t>(neighborTileIndex) << 32) |
                             (static_cast<uint64_t>(maskSpriteIndex) << 16) |
                             static_cast<uint64_t>(centerType);

        SDL_Texture* texture = nullptr;
        auto it = _blendTextureCache.find(key);
        if (it != _blendTextureCache.end()) {
            texture = it->second;
        } else {
            const auto& maskSprite = _physSpriteData->getSprite(static_cast<size_t>(maskSpriteIndex));
            const auto& terrainSprite = _terrainSpriteData->getSprite(static_cast<size_t>(neighborTileIndex));
            const auto& maskPixels = maskSprite.getPixels();
            const auto& terrainPixels = terrainSprite.getPixels();
            const int width = maskSprite.getWidth();
            const int height = maskSprite.getHeight();

            SDL_Surface* surface = SDL_CreateRGBSurface(0, width, height, 32,
                0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
            if (surface) {
                uint8_t* surfaceBytes = static_cast<uint8_t*>(surface->pixels);
                const int pitch = surface->pitch;
                for (int py = 0; py < height; ++py) {
                    uint32_t* row = reinterpret_cast<uint32_t*>(surfaceBytes + py * pitch);
                    for (int px = 0; px < width; ++px) {
                        const size_t index = static_cast<size_t>(py * width + px);
                        if (index >= maskPixels.size() || index >= terrainPixels.size()) {
                            break;
                        }
                        const uint8_t alpha = (maskPixels[index] == 0) ? 255 : 0;
                        const auto color = terrainPalette->getColor(terrainPixels[index]);
                        row[px] = color.r | (color.g << 8) | (color.b << 16) | (static_cast<uint32_t>(alpha) << 24);
                    }
                }

                texture = SDL_CreateTextureFromSurface(renderer, surface);
                SDL_FreeSurface(surface);
                if (texture) {
                    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
                    _blendTextureCache[key] = texture;
                }
            }
        }

        if (texture) {
            SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
        }
    }
}

void MapViewportWidget::renderShorelinesToMaster(SDL_Renderer* renderer, AssetManager& assetManager,
                                                 int tileX, int tileY,
                                                 const CachedSpriteSheet& physTextures) {
    if (!_physSpriteData || !_terrainSpriteData) {
        return;
    }

    const uint8_t tile = getTerrainByte(tileX, tileY);
    const bool isWater = (tile & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    const bool isArctic = (tileY == 0 || tileY == Colonize::MAP_HEIGHT - 1);
    if (!isWater || isArctic) {
        return;
    }

    const Colonize::Palette* terrainPalette = nullptr;
    const Colonize::Palette* physPalette = nullptr;
    if (_terrainSpriteData->hasPalette()) {
        terrainPalette = &_terrainSpriteData->getPalette();
    } else if (assetManager.getDefaultPalette()) {
        terrainPalette = assetManager.getDefaultPalette().get();
    }
    if (_physSpriteData->hasPalette()) {
        physPalette = &_physSpriteData->getPalette();
    } else if (assetManager.getDefaultPalette()) {
        physPalette = assetManager.getDefaultPalette().get();
    }
    if (!terrainPalette || !physPalette) {
        return;
    }

    const bool hasRiver = (tile & Colonize::TerrainFeature::River) != 0;
    const bool hasMajorRiver = (tile & Colonize::TerrainFeature::MajorRiver) == Colonize::TerrainFeature::MajorRiver;

    auto hasRiverAt = [this](int x, int y) {
        const uint8_t riverTile = getTerrainByte(x, y);
        const bool isLand = (riverTile & Colonize::TerrainFeature::Sea) != Colonize::TerrainFeature::Sea;
        const bool hasAnyRiver = (riverTile & Colonize::TerrainFeature::River) != 0 ||
                                 (riverTile & Colonize::TerrainFeature::MajorRiver) == Colonize::TerrainFeature::MajorRiver;
        return isLand && hasAnyRiver;
    };

    auto getLandTerrain = [this](int x, int y) -> std::pair<bool, uint8_t> {
        if (y < 0 || y >= Colonize::MAP_HEIGHT) {
            return {true, 0};
        }
        if (x < 0 || x >= Colonize::MAP_WIDTH) {
            return {false, 0};
        }

        const uint8_t landTile = getTerrainByte(x, y);
        const bool isArcticTile = (y == 0 || y == Colonize::MAP_HEIGHT - 1);
        const bool isLand = isArcticTile || ((landTile & Colonize::TerrainFeature::Sea) != Colonize::TerrainFeature::Sea);
        return {isLand, landTile};
    };

    const auto [landN, terrainN] = getLandTerrain(tileX, tileY - 1);
    const auto [landS, terrainS] = getLandTerrain(tileX, tileY + 1);
    const auto [landE, terrainE] = getLandTerrain(tileX + 1, tileY);
    const auto [landW, terrainW] = getLandTerrain(tileX - 1, tileY);
    const auto [landNE, terrainNE] = getLandTerrain(tileX + 1, tileY - 1);
    const auto [landNW, terrainNW] = getLandTerrain(tileX - 1, tileY - 1);
    const auto [landSE, terrainSE] = getLandTerrain(tileX + 1, tileY + 1);
    const auto [landSW, terrainSW] = getLandTerrain(tileX - 1, tileY + 1);
    if (!landN && !landS && !landE && !landW && !landNE && !landNW && !landSE && !landSW) {
        return;
    }

    const int screenX = tileX * 16;
    const int screenY = tileY * 16;
    constexpr int tileScreenWidth = 16;
    constexpr int tileScreenHeight = 16;
    constexpr int halfWidth = 8;
    constexpr int halfHeight = 8;

    int riverMouthSprite = -1;
    if (hasRiver || hasMajorRiver) {
        if (landN && hasRiverAt(tileX, tileY - 1)) {
            riverMouthSprite = hasMajorRiver ? Colonize::PhysRiverMouth::BigNorth : Colonize::PhysRiverMouth::SmallNorth;
        } else if (landS && hasRiverAt(tileX, tileY + 1)) {
            riverMouthSprite = hasMajorRiver ? Colonize::PhysRiverMouth::BigSouth : Colonize::PhysRiverMouth::SmallSouth;
        } else if (landE && hasRiverAt(tileX + 1, tileY)) {
            riverMouthSprite = hasMajorRiver ? Colonize::PhysRiverMouth::BigEast : Colonize::PhysRiverMouth::SmallEast;
        } else if (landW && hasRiverAt(tileX - 1, tileY)) {
            riverMouthSprite = hasMajorRiver ? Colonize::PhysRiverMouth::BigWest : Colonize::PhysRiverMouth::SmallWest;
        }
    }

    auto renderCoveWithMask = [&](int spriteIndex, uint8_t landTerrain, int landTerrainY,
                                  uint8_t blendTerrain, int blendTerrainY, int blendDirection) {
        if (spriteIndex < 0 || spriteIndex >= static_cast<int>(_physSpriteData->getSpriteCount())) {
            return false;
        }
        const int landTileIndex = getAssignedLandTileIndex(landTerrain, landTerrainY);
        if (landTileIndex < 0 || landTileIndex >= static_cast<int>(_terrainSpriteData->getSpriteCount())) {
            return false;
        }

        const int landType = getBaseTerrainType(landTerrain, landTerrainY);
        const int blendType = getBaseTerrainType(blendTerrain, blendTerrainY);
        bool needsBlend = (landType >= 0 && blendType >= 0 && landType != blendType);
        int blendTileIndex = -1;
        int maskSpriteIndex = -1;
        if (needsBlend) {
            blendTileIndex = getAssignedLandTileIndex(blendTerrain, blendTerrainY);
            maskSpriteIndex = Colonize::PhysSpecial::BlendNorth + blendDirection;
        }

        const uint64_t key = (static_cast<uint64_t>(spriteIndex) << 32) |
                             (static_cast<uint64_t>(landTileIndex) << 16) |
                             (needsBlend ? (static_cast<uint64_t>(blendTileIndex) << 8 | blendDirection) : 0);

        SDL_Texture* texture = nullptr;
        auto it = _shorelineTextureCache.find(key);
        if (it != _shorelineTextureCache.end()) {
            texture = it->second;
        } else {
            const auto& coveSprite = _physSpriteData->getSprite(static_cast<size_t>(spriteIndex));
            const auto& covePixels = coveSprite.getPixels();
            const auto& landSprite = _terrainSpriteData->getSprite(static_cast<size_t>(landTileIndex));
            const auto& landPixels = landSprite.getPixels();
            const int spriteWidth = coveSprite.getWidth();
            const int spriteHeight = coveSprite.getHeight();

            const std::vector<uint8_t>* blendTerrainPixels = nullptr;
            const std::vector<uint8_t>* blendMaskPixels = nullptr;
            if (needsBlend && blendTileIndex >= 0 && blendTileIndex < static_cast<int>(_terrainSpriteData->getSpriteCount()) &&
                maskSpriteIndex >= 0 && maskSpriteIndex < static_cast<int>(_physSpriteData->getSpriteCount())) {
                blendTerrainPixels = &_terrainSpriteData->getSprite(static_cast<size_t>(blendTileIndex)).getPixels();
                blendMaskPixels = &_physSpriteData->getSprite(static_cast<size_t>(maskSpriteIndex)).getPixels();
            } else {
                needsBlend = false;
            }

            SDL_Surface* surface = SDL_CreateRGBSurface(0, spriteWidth, spriteHeight, 32,
                0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
            if (surface) {
                uint8_t* surfaceBytes = static_cast<uint8_t*>(surface->pixels);
                const int pitch = surface->pitch;
                for (int py = 0; py < spriteHeight; ++py) {
                    uint32_t* row = reinterpret_cast<uint32_t*>(surfaceBytes + py * pitch);
                    for (int px = 0; px < spriteWidth; ++px) {
                        const size_t pixelIndex = static_cast<size_t>(py * spriteWidth + px);
                        const uint8_t paletteIndex = covePixels[pixelIndex];
                        if (paletteIndex == 255) {
                            const int sampleX = std::min(px, landSprite.getWidth() - 1);
                            const int sampleY = std::min(py, landSprite.getHeight() - 1);
                            const size_t sampleIndex = static_cast<size_t>(sampleY * landSprite.getWidth() + sampleX);
                            auto color = terrainPalette->getColor(landPixels[sampleIndex]);
                            if (needsBlend && sampleIndex < blendTerrainPixels->size() && sampleIndex < blendMaskPixels->size() &&
                                (*blendMaskPixels)[sampleIndex] == 0) {
                                color = terrainPalette->getColor((*blendTerrainPixels)[sampleIndex]);
                            }
                            row[px] = color.r | (color.g << 8) | (color.b << 16) | (0xFFu << 24);
                        } else {
                            const auto color = physPalette->getColor(paletteIndex);
                            row[px] = color.r | (color.g << 8) | (color.b << 16) | (0xFFu << 24);
                        }
                    }
                }

                texture = SDL_CreateTextureFromSurface(renderer, surface);
                SDL_FreeSurface(surface);
                if (texture) {
                    _shorelineTextureCache[key] = texture;
                }
            }
        }

        if (!texture) {
            return false;
        }

        SDL_Rect dstRect{screenX, screenY, tileScreenWidth, tileScreenHeight};
        SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
        return true;
    };

    bool renderedCove = false;
    if (landN && landNW && landW && !landS && !landE) {
        renderedCove = renderCoveWithMask(Colonize::PhysMisc::CoveSE, terrainW, tileY, terrainN, tileY - 1, 0);
    } else if (landN && landNE && landE && !landS && !landW) {
        renderedCove = renderCoveWithMask(Colonize::PhysMisc::CoveSW, terrainE, tileY, terrainN, tileY - 1, 0);
    } else if (landS && landSW && landW && !landN && !landE) {
        renderedCove = renderCoveWithMask(Colonize::PhysMisc::CoveNE, terrainW, tileY, terrainS, tileY + 1, 2);
    } else if (landS && landSE && landE && !landN && !landW) {
        renderedCove = renderCoveWithMask(Colonize::PhysMisc::CoveNW, terrainE, tileY, terrainS, tileY + 1, 2);
    }

    if (renderedCove) {
        if (riverMouthSprite >= 0) {
            SDL_Texture* texture = physTextures.getSprite(static_cast<size_t>(riverMouthSprite));
            if (texture) {
                SDL_Rect dstRect{screenX, screenY, tileScreenWidth, tileScreenHeight};
                SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
            }
        }
        return;
    }

    auto renderCornerWithMask = [&](int spriteIndex, int cornerX, int cornerY, int cornerWidth, int cornerHeight,
                                    uint8_t landTerrain, int landTerrainY, int sampleOffsetX, int sampleOffsetY) {
        if (spriteIndex < 0 || spriteIndex >= static_cast<int>(_physSpriteData->getSpriteCount())) {
            return;
        }
        const int landTileIndex = getAssignedLandTileIndex(landTerrain, landTerrainY);
        if (landTileIndex < 0 || landTileIndex >= static_cast<int>(_terrainSpriteData->getSpriteCount())) {
            SDL_Texture* texture = physTextures.getSprite(static_cast<size_t>(spriteIndex));
            if (texture) {
                SDL_Rect dstRect{screenX + cornerX, screenY + cornerY, cornerWidth, cornerHeight};
                SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
            }
            return;
        }

        const uint64_t key = (static_cast<uint64_t>(spriteIndex) << 48) |
                             (static_cast<uint64_t>(landTileIndex) << 32) |
                             (static_cast<uint64_t>(sampleOffsetX) << 16) |
                             static_cast<uint64_t>(sampleOffsetY);

        SDL_Texture* texture = nullptr;
        auto it = _shorelineTextureCache.find(key);
        if (it != _shorelineTextureCache.end()) {
            texture = it->second;
        } else {
            const auto& shorelineSprite = _physSpriteData->getSprite(static_cast<size_t>(spriteIndex));
            const auto& shorelinePixels = shorelineSprite.getPixels();
            const auto& landSprite = _terrainSpriteData->getSprite(static_cast<size_t>(landTileIndex));
            const auto& landPixels = landSprite.getPixels();
            const int spriteWidth = shorelineSprite.getWidth();
            const int spriteHeight = shorelineSprite.getHeight();

            SDL_Surface* surface = SDL_CreateRGBSurface(0, spriteWidth, spriteHeight, 32,
                0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
            if (surface) {
                uint8_t* surfaceBytes = static_cast<uint8_t*>(surface->pixels);
                const int pitch = surface->pitch;
                for (int py = 0; py < spriteHeight; ++py) {
                    uint32_t* row = reinterpret_cast<uint32_t*>(surfaceBytes + py * pitch);
                    for (int px = 0; px < spriteWidth; ++px) {
                        const uint8_t paletteIndex = shorelinePixels[py * spriteWidth + px];
                        if (paletteIndex == 0) {
                            row[px] = 0; // Transparent - show water beneath
                        } else if (paletteIndex == 255) {
                            const int sampleX = std::clamp(sampleOffsetX + px, 0, landSprite.getWidth() - 1);
                            const int sampleY = std::clamp(sampleOffsetY + py, 0, landSprite.getHeight() - 1);
                            const auto color = terrainPalette->getColor(landPixels[sampleY * landSprite.getWidth() + sampleX]);
                            row[px] = color.r | (color.g << 8) | (color.b << 16) | (0xFFu << 24);
                        } else {
                            const auto color = physPalette->getColor(paletteIndex);
                            row[px] = color.r | (color.g << 8) | (color.b << 16) | (0xFFu << 24);
                        }
                    }
                }

                texture = SDL_CreateTextureFromSurface(renderer, surface);
                SDL_FreeSurface(surface);
                if (texture) {
                    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
                    _shorelineTextureCache[key] = texture;
                }
            }
        }

        if (texture) {
            SDL_Rect dstRect{screenX + cornerX, screenY + cornerY, cornerWidth, cornerHeight};
            SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
        }
    };

    // NW Quadrant (0, 0)
    {
        int spriteIndex = -1;
        uint8_t landTerrain = 0;
        int landTerrainY = tileY;
        int sampleOffX = 0, sampleOffY = 0;
        if (landN && landW) {
            spriteIndex = Colonize::PhysShoreline::InnerSE;
            landTerrain = terrainN;
            landTerrainY = tileY - 1;
            sampleOffX = 0;
            sampleOffY = 8;
        } else if (landN) {
            spriteIndex = Colonize::PhysShoreline::ExtendSouth;
            landTerrain = terrainN;
            landTerrainY = tileY - 1;
            sampleOffX = 0;
            sampleOffY = 8;
        } else if (landW) {
            spriteIndex = Colonize::PhysShoreline::ExtendEast;
            landTerrain = terrainW;
            sampleOffX = 8;
            sampleOffY = 0;
        } else if (landNW) {
            spriteIndex = Colonize::PhysShoreline::CornerSE;
            landTerrain = terrainNW;
            landTerrainY = tileY - 1;
            sampleOffX = 8;
            sampleOffY = 8;
        }
        if (spriteIndex >= 0) {
            renderCornerWithMask(spriteIndex, 0, 0, halfWidth, halfHeight, landTerrain, landTerrainY, sampleOffX, sampleOffY);
        }
    }

    // NE Quadrant (8, 0)
    {
        int spriteIndex = -1;
        uint8_t landTerrain = 0;
        int landTerrainY = tileY;
        int sampleOffX = 0, sampleOffY = 0;
        if (landN && landE) {
            spriteIndex = Colonize::PhysShoreline::InnerSW;
            landTerrain = terrainN;
            landTerrainY = tileY - 1;
            sampleOffX = 8;
            sampleOffY = 8;
        } else if (landN) {
            spriteIndex = Colonize::PhysShoreline::ExtendSouth;
            landTerrain = terrainN;
            landTerrainY = tileY - 1;
            sampleOffX = 8;
            sampleOffY = 8;
        } else if (landE) {
            spriteIndex = Colonize::PhysShoreline::ExtendWest;
            landTerrain = terrainE;
            sampleOffX = 0;
            sampleOffY = 0;
        } else if (landNE) {
            spriteIndex = Colonize::PhysShoreline::CornerSW;
            landTerrain = terrainNE;
            landTerrainY = tileY - 1;
            sampleOffX = 0;
            sampleOffY = 8;
        }
        if (spriteIndex >= 0) {
            renderCornerWithMask(spriteIndex, halfWidth, 0, tileScreenWidth - halfWidth, halfHeight, landTerrain, landTerrainY, sampleOffX, sampleOffY);
        }
    }

    // SW Quadrant (0, 8)
    {
        int spriteIndex = -1;
        uint8_t landTerrain = 0;
        int landTerrainY = tileY;
        int sampleOffX = 0, sampleOffY = 0;
        if (landS && landW) {
            spriteIndex = Colonize::PhysShoreline::InnerNE;
            landTerrain = terrainS;
            landTerrainY = tileY + 1;
            sampleOffX = 0;
            sampleOffY = 0;
        } else if (landS) {
            spriteIndex = Colonize::PhysShoreline::ExtendNorth;
            landTerrain = terrainS;
            landTerrainY = tileY + 1;
            sampleOffX = 0;
            sampleOffY = 0;
        } else if (landW) {
            spriteIndex = Colonize::PhysShoreline::ExtendEast;
            landTerrain = terrainW;
            sampleOffX = 8;
            sampleOffY = 8;
        } else if (landSW) {
            spriteIndex = Colonize::PhysShoreline::CornerNE;
            landTerrain = terrainSW;
            landTerrainY = tileY + 1;
            sampleOffX = 8;
            sampleOffY = 0;
        }
        if (spriteIndex >= 0) {
            renderCornerWithMask(spriteIndex, 0, halfHeight, halfWidth, tileScreenHeight - halfHeight, landTerrain, landTerrainY, sampleOffX, sampleOffY);
        }
    }

    // SE Quadrant (8, 8)
    {
        int spriteIndex = -1;
        uint8_t landTerrain = 0;
        int landTerrainY = tileY;
        int sampleOffX = 0, sampleOffY = 0;
        if (landS && landE) {
            spriteIndex = Colonize::PhysShoreline::InnerNW;
            landTerrain = terrainS;
            landTerrainY = tileY + 1;
            sampleOffX = 8;
            sampleOffY = 0;
        } else if (landS) {
            spriteIndex = Colonize::PhysShoreline::ExtendNorth;
            landTerrain = terrainS;
            landTerrainY = tileY + 1;
            sampleOffX = 8;
            sampleOffY = 0;
        } else if (landE) {
            spriteIndex = Colonize::PhysShoreline::ExtendWest;
            landTerrain = terrainE;
            sampleOffX = 0;
            sampleOffY = 8;
        } else if (landSE) {
            spriteIndex = Colonize::PhysShoreline::CornerNW;
            landTerrain = terrainSE;
            landTerrainY = tileY + 1;
            sampleOffX = 0;
            sampleOffY = 0;
        }
        if (spriteIndex >= 0) {
            renderCornerWithMask(spriteIndex, halfWidth, halfHeight, tileScreenWidth - halfWidth, tileScreenHeight - halfHeight, landTerrain, landTerrainY, sampleOffX, sampleOffY);
        }
    }

    if (riverMouthSprite >= 0) {
        SDL_Texture* texture = physTextures.getSprite(static_cast<size_t>(riverMouthSprite));
        if (texture) {
            SDL_Rect dstRect{screenX, screenY, tileScreenWidth, tileScreenHeight};
            SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
        }
    }
}

} // namespace Viceroy