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
#include "RoadRenderer.h"
#include "TerrainBlender.h"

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
        _camera = std::move(other._camera);
        _terrainBlender = std::move(other._terrainBlender);
        _terrainSpriteData = std::move(other._terrainSpriteData);
        _physSpriteData = std::move(other._physSpriteData);
        _iconsSpriteData = std::move(other._iconsSpriteData);
        _showHiddenTerrain = other._showHiddenTerrain;
        _masterMapTexture = other._masterMapTexture;
        _mapDirty = other._mapDirty;
        _orderGlyphCache = std::move(other._orderGlyphCache);
        _tileGroups = std::move(other._tileGroups);
        _colonyTileIndices = std::move(other._colonyTileIndices);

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
    _terrainBlender.clearCache();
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

    _camera.setSelectedTile(std::clamp(targetTileX, 0, Colonize::MAP_WIDTH - 1),
                            std::clamp(targetTileY, 0, Colonize::MAP_HEIGHT - 1));

    centerOnTile(_camera.getSelectedTileX(), _camera.getSelectedTileY());

    // Seed edge-scroll with a safe in-viewport position until first mouse motion event.
    int screenWidth = 320;
    int screenHeight = 200;
    if (SDL_Window* window = getFocusedWindow()) {
        SDL_GetWindowSize(window, &screenWidth, &screenHeight);
    }
    const SDL_Rect viewportRect = getViewportRect(screenWidth, screenHeight);
    _camera.setMouseScreenPos(viewportRect.x + (viewportRect.w / 2),
                              viewportRect.y + (viewportRect.h / 2));
}

void MapViewportWidget::handleMouseMotion(int screenX, int screenY) {
    _camera.setMouseScreenPos(screenX, screenY);
}

void MapViewportWidget::handleMouseWheel(int wheelDelta) {
    if (wheelDelta == 0) {
        return;
    }
    changeZoomLevel(gameState().getZoomLevel() + (wheelDelta > 0 ? -1 : 1),
                    _camera.getMouseScreenX(), _camera.getMouseScreenY());
}

void MapViewportWidget::handleMouseClick(int screenX, int screenY) {
    int tileX = 0;
    int tileY = 0;
    if (screenPointToMapTile(screenX, screenY, tileX, tileY)) {
        _camera.setSelectedTile(tileX, tileY);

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
        _camera.setSelectedTile(tileX, tileY);
        gameState().setActiveUnitIndex(-1);
        centerOnSelectedTile();
    }
}

void MapViewportWidget::nudgeScroll(int nativePixelsX, int nativePixelsY) {
    _camera.nudgeScroll(nativePixelsX, nativePixelsY, gameState().getZoomLevel());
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

    const float oldX = _camera.getScrollTileX();
    const float oldY = _camera.getScrollTileY();
    _camera.updateAutoScroll(deltaTime, gameState().getZoomLevel(), screenWidth, screenHeight);
    if (_camera.getScrollTileX() != oldX || _camera.getScrollTileY() != oldY) {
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

    // Allocate or reallocate the 928x1152 master texture (58x72 tiles @ 16x16)
    if (!_masterMapTexture) {
        _masterMapTexture = SDL_CreateTexture(
            renderer,
            SDL_PIXELFORMAT_RGBA8888,
            SDL_TEXTUREACCESS_TARGET,
            Colonize::MAP_WIDTH * 16,
            Colonize::MAP_HEIGHT * 16
        );
        if (!_masterMapTexture) {
            std::cerr << "MapViewportWidget: failed to create master texture: " << SDL_GetError() << "\n";
            return;
        }
    }

    SDL_Texture* prevTarget = SDL_GetRenderTarget(renderer);
    SDL_SetRenderTarget(renderer, _masterMapTexture);

    // Clear background to black
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);

    // 1. Render base terrain tiles (Pass 1)
    for (int tileY = 0; tileY < Colonize::MAP_HEIGHT; ++tileY) {
        for (int tileX = 0; tileX < Colonize::MAP_WIDTH; ++tileX) {
            const uint8_t terrainByte = getTerrainByte(tileX, tileY);
            const int spriteIndex = getTerrainTileIndex(terrainByte, tileY);

            SDL_Texture* texture = terrain->getSprite(static_cast<size_t>(spriteIndex));
            if (texture) {
                SDL_Rect dstRect{tileX * 16, tileY * 16, 16, 16};
                SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
            }
        }
    }

    // 2. Render terrain blending (Pass 2)
    for (int tileY = 0; tileY < Colonize::MAP_HEIGHT; ++tileY) {
        for (int tileX = 0; tileX < Colonize::MAP_WIDTH; ++tileX) {
            renderTerrainBlendingToMaster(renderer, assetManager, tileX, tileY);
        }
    }

    // 3. Render shorelines and river mouths (Pass 3)
    if (phys) {
        for (int tileY = 0; tileY < Colonize::MAP_HEIGHT; ++tileY) {
            for (int tileX = 0; tileX < Colonize::MAP_WIDTH; ++tileX) {
                renderShorelinesToMaster(renderer, assetManager, tileX, tileY, *phys);
            }
        }
    }

    // 4. Render physical features: hills, mountains, forests, and inland rivers (Pass 4)
    if (phys) {
        for (int tileY = 0; tileY < Colonize::MAP_HEIGHT; ++tileY) {
            for (int tileX = 0; tileX < Colonize::MAP_WIDTH; ++tileX) {
                SDL_Rect dstRect{tileX * 16, tileY * 16, 16, 16};
                for (int physIndex : getPhysSpriteIndices(tileX, tileY)) {
                    SDL_Texture* texture = phys->getSprite(static_cast<size_t>(physIndex));
                    if (texture) {
                        SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
                    }
                }
            }
        }
    }

    // 5. Render tile improvements & prime resources
    if (phys) {
        for (int tileY = 0; tileY < Colonize::MAP_HEIGHT; ++tileY) {
            for (int tileX = 0; tileX < Colonize::MAP_WIDTH; ++tileX) {
                SDL_Rect dstRect{tileX * 16, tileY * 16, 16, 16};

                // Plowed fields / mines
                const int impIndex = getImprovementSpriteIndex(tileX, tileY);
                if (impIndex >= 0) {
                    SDL_Texture* texture = phys->getSprite(static_cast<size_t>(impIndex));
                    if (texture) {
                        SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
                    }
                }

                // Natural resources / bonus icons / lost city rumours
                const int resIndex = getResourceSpriteIndex(tileX, tileY);
                if (resIndex >= 0) {
                    SDL_Texture* texture = phys->getSprite(static_cast<size_t>(resIndex));
                    if (texture) {
                        SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
                    }
                }
            }
        }
    }

    // 6. Render roads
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

    const float scrollX = _camera.getScrollTileX();
    const float scrollY = _camera.getScrollTileY();

    const int srcX = static_cast<int>(std::floor(scrollX * 16.0f));
    const int srcY = static_cast<int>(std::floor(scrollY * 16.0f));

    const int startTileX = std::max(0, static_cast<int>(std::floor(scrollX)) - 1);
    const int startTileY = std::max(0, static_cast<int>(std::floor(scrollY)) - 1);
    const int endTileX = std::min(Colonize::MAP_WIDTH, static_cast<int>(std::ceil(scrollX + visibleTilesW)) + 1);
    const int endTileY = std::min(Colonize::MAP_HEIGHT, static_cast<int>(std::ceil(scrollY + visibleTilesH)) + 1);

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

    const float scrollX = _camera.getScrollTileX();
    const float scrollY = _camera.getScrollTileY();

    const int startTileX = std::max(0, static_cast<int>(std::floor(scrollX)) - 1);
    const int startTileY = std::max(0, static_cast<int>(std::floor(scrollY)) - 1);
    const int endTileX = std::min(Colonize::MAP_WIDTH, static_cast<int>(std::ceil(scrollX + visibleTilesW)) + 1);
    const int endTileY = std::min(Colonize::MAP_HEIGHT, static_cast<int>(std::ceil(scrollY + visibleTilesH)) + 1);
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
        return viewportRect.x + static_cast<int>(std::lround((tileCoord - scrollX) * nativeTileSize * scaleX));
    };
    auto getScreenY = [&](float tileCoord) {
        return viewportRect.y + static_cast<int>(std::lround((tileCoord - scrollY) * nativeTileSize * scaleY));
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

    const float scrollX = _camera.getScrollTileX();
    const float scrollY = _camera.getScrollTileY();

    SDL_Rect srcRect{
        static_cast<int>(std::floor(scrollX * 16.0f)),
        static_cast<int>(std::floor(scrollY * 16.0f)),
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
    const int startTileX = std::max(0, static_cast<int>(std::floor(scrollX)));
    const int startTileY = std::max(0, static_cast<int>(std::floor(scrollY)));
    const int endTileX = std::min(Colonize::MAP_WIDTH, static_cast<int>(std::ceil(scrollX + visibleTilesW)) + 1);
    const int endTileY = std::min(Colonize::MAP_HEIGHT, static_cast<int>(std::ceil(scrollY + visibleTilesH)) + 1);

    const int activeUnitIdx = gameState().getActiveUnitIndex();
    const auto* activeUnit = gameState().getUnit(activeUnitIdx);
    const bool unitSelected = (activeUnit != nullptr && activeUnit->type != 0xFF);

    const int selX = _camera.getSelectedTileX();
    const int selY = _camera.getSelectedTileY();

    if (!unitSelected && isSelectionBlinkVisible() &&
        selX >= startTileX && selX < endTileX &&
        selY >= startTileY && selY < endTileY) {
        auto getScreenX = [&](float tileCoord) {
            return viewportRect.x + static_cast<int>(std::lround((tileCoord - scrollX) * nativeTileSize * scaleX));
        };
        auto getScreenY = [&](float tileCoord) {
            return viewportRect.y + static_cast<int>(std::lround((tileCoord - scrollY) * nativeTileSize * scaleY));
        };
        SDL_Rect selectionRect{
            getScreenX(static_cast<float>(selX)),
            getScreenY(static_cast<float>(selY)),
            getScreenX(static_cast<float>(selX + 1)) - getScreenX(static_cast<float>(selX)),
            getScreenY(static_cast<float>(selY + 1)) - getScreenY(static_cast<float>(selY))
        };
        SDL_Color selectionColor = {255, 255, 255, 255};
        if (const auto pal = assetManager.getDefaultPalette()) {
            const auto c = pal->getColor(PaletteIndex::White);
            selectionColor = SDL_Color{c.r, c.g, c.b, 255};
        }
        SDL_SetRenderDrawColor(renderer, selectionColor.r, selectionColor.g, selectionColor.b, selectionColor.a);
        const int thickness = std::max(1, static_cast<int>(std::lround(std::min(scaleX, scaleY))));
        for (int i = 0; i < thickness; ++i) {
            SDL_Rect r{selectionRect.x + i, selectionRect.y + i, selectionRect.w - 2 * i, selectionRect.h - 2 * i};
            SDL_RenderDrawRect(renderer, &r);
        }
    }

    // Restore clip rect
    SDL_RenderSetClipRect(renderer, nullptr);

    // Redraw screen border frame
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderDrawRect(renderer, &viewportRect);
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

    _camera.changeZoomLevel(gameState().getZoomLevel(), clampedZoomLevel,
                            anchorScreenX, anchorScreenY, screenWidth, screenHeight);
    gameState().setZoomLevel(clampedZoomLevel);
    syncViewportState();
}

void MapViewportWidget::centerOnTile(int tileX, int tileY) {
    _camera.centerOnTile(tileX, tileY, gameState().getZoomLevel());
    syncViewportState();
}

void MapViewportWidget::centerOnSelectedTile() {
    _camera.centerOnSelectedTile(gameState().getZoomLevel());
    syncViewportState();
}

float MapViewportWidget::getVisibleTilesW() const {
    return _camera.getVisibleTilesW(gameState().getZoomLevel());
}

float MapViewportWidget::getVisibleTilesH() const {
    return _camera.getVisibleTilesH(gameState().getZoomLevel());
}

int MapViewportWidget::getNativeTileSize() const {
    return _camera.getNativeTileSize(gameState().getZoomLevel());
}

void MapViewportWidget::clampScroll() {
    _camera.clampScroll(gameState().getZoomLevel());
}

void MapViewportWidget::syncViewportState() {
    const float halfVisibleTilesX = (static_cast<float>(kViewportWidth) / static_cast<float>(getNativeTileSize())) * 0.5f;
    const float halfVisibleTilesY = (static_cast<float>(kViewportHeight) / static_cast<float>(getNativeTileSize())) * 0.5f;
    const int centerTileX = std::clamp(static_cast<int>(std::round(_camera.getScrollTileX() + halfVisibleTilesX)), 0, Colonize::MAP_WIDTH - 1);
    const int centerTileY = std::clamp(static_cast<int>(std::round(_camera.getScrollTileY() + halfVisibleTilesY)), 0, Colonize::MAP_HEIGHT - 1);
    gameState().setViewport(centerTileX, centerTileY);
    gameState().setActiveUnitMapPosition(_camera.getSelectedTileX(), _camera.getSelectedTileY());
}

bool MapViewportWidget::screenPointToMapTile(int screenX, int screenY, int& tileX, int& tileY) const {
    int windowWidth = 320;
    int windowHeight = 200;
    if (SDL_Window* window = getFocusedWindow()) {
        SDL_GetWindowSize(window, &windowWidth, &windowHeight);
    }
    return _camera.screenPointToMapTile(screenX, screenY, tileX, tileY,
                                        gameState().getZoomLevel(), windowWidth, windowHeight);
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
    return TerrainBlender::getBaseTerrainType(terrainByte, tileY);
}

int MapViewportWidget::getAssignedLandTileIndex(uint8_t terrainByte, int tileY) const {
    return TerrainBlender::getAssignedLandTileIndex(terrainByte, tileY);
}

int MapViewportWidget::getNeighborBlendTerrainType(int fromTileX, int fromTileY, int neighborTileX, int neighborTileY, int centerType) const {
    return TerrainBlender::getNeighborBlendTerrainType(gameState(), fromTileX, fromTileY, neighborTileX, neighborTileY, centerType);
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
    return RoadRenderer::isRoadAt(gameState(), tileX, tileY);
}

bool MapViewportWidget::isRoadOrColonyAt(int tileX, int tileY) const {
    return RoadRenderer::isRoadOrColonyAt(gameState(), tileX, tileY);
}

std::vector<int> MapViewportWidget::getRoadSpriteIndices(int tileX, int tileY) const {
    return RoadRenderer::getRoadSpriteIndices(gameState(), tileX, tileY);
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
    _terrainBlender.renderTerrainBlendingToMaster(renderer, assetManager, gameState(), tileX, tileY,
                                                  _physSpriteData.get(), _terrainSpriteData.get());
}

void MapViewportWidget::renderShorelinesToMaster(SDL_Renderer* renderer, AssetManager& assetManager,
                                                 int tileX, int tileY,
                                                 const CachedSpriteSheet& physTextures) {
    _terrainBlender.renderShorelinesToMaster(renderer, assetManager, gameState(), tileX, tileY,
                                             physTextures, _physSpriteData.get(), _terrainSpriteData.get());
}

} // namespace Viceroy