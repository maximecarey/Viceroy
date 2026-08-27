#include "MapViewportWidget.h"

#include "colonize/MadsPack.h"
#include "colonize/Palette.h"
#include "colonize/PhysSprites.h"

#include <cassert>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>

#include "PaletteConstants.h"
#include "AssetManager.h"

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
        _showHiddenTerrain = other._showHiddenTerrain;
        _masterMapTexture = other._masterMapTexture;
        _mapDirty = other._mapDirty;
        _blendTextureCache = std::move(other._blendTextureCache);
        _shorelineTextureCache = std::move(other._shorelineTextureCache);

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
    _mapDirty = true;
}

void MapViewportWidget::initialize() {
    gameState().setZoomLevel(std::clamp(gameState().getZoomLevel(), 0, 3));
    _scrollTileX = static_cast<float>(gameState().getViewportX());
    _scrollTileY = static_cast<float>(gameState().getViewportY());
    clampScroll();

    // Seed edge-scroll with a safe in-viewport position until first mouse motion event.
    int screenWidth = 320;
    int screenHeight = 200;
    if (SDL_Window* window = getFocusedWindow()) {
        SDL_GetWindowSize(window, &screenWidth, &screenHeight);
    }
    const SDL_Rect viewportRect = getViewportRect(screenWidth, screenHeight);
    _mouseScreenX = viewportRect.x + (viewportRect.w / 2);
    _mouseScreenY = viewportRect.y + (viewportRect.h / 2);

    const int visibleTilesX = std::max(1, kViewportWidth / getNativeTileSize());
    const int visibleTilesY = std::max(1, kViewportHeight / getNativeTileSize());
    _selectedTileX = std::clamp(static_cast<int>(std::floor(_scrollTileX)) + (visibleTilesX / 2), 0, Colonize::MAP_WIDTH - 1);
    _selectedTileY = std::clamp(static_cast<int>(std::floor(_scrollTileY)) + (visibleTilesY / 2), 0, Colonize::MAP_HEIGHT - 1);
    syncViewportState();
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

    // 4. Render features and resources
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

    SDL_SetRenderTarget(renderer, prevTarget);
    _mapDirty = false;
}

void MapViewportWidget::render(SDL_Renderer* renderer, AssetManager& assetManager) {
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

    // Draw selection frame on top
    const int startTileX = std::max(0, static_cast<int>(std::floor(_scrollTileX)));
    const int startTileY = std::max(0, static_cast<int>(std::floor(_scrollTileY)));
    const int endTileX = std::min(Colonize::MAP_WIDTH, static_cast<int>(std::ceil(_scrollTileX + visibleTilesW)) + 1);
    const int endTileY = std::min(Colonize::MAP_HEIGHT, static_cast<int>(std::ceil(_scrollTileY + visibleTilesH)) + 1);

    if (_selectedTileX >= startTileX && _selectedTileX < endTileX &&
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
        SDL_Color selectionColor = {255, 255, 141, 255};
        if (const auto pal = assetManager.getDefaultPalette()) {
            const auto c = pal->getColor(PaletteIndex::GoldHighlight);
            selectionColor = SDL_Color{c.r, c.g, c.b, 255};
        }
        SDL_SetRenderDrawColor(renderer, selectionColor.r, selectionColor.g, selectionColor.b, selectionColor.a);
        SDL_RenderDrawRect(renderer, &selectionRect);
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
    gameState().setViewport(static_cast<int>(std::floor(_scrollTileX)), static_cast<int>(std::floor(_scrollTileY)));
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

    _terrainSpriteData = terrain->data;
    _physSpriteData = phys->data;
    return (_terrainSpriteData != nullptr && _physSpriteData != nullptr);
}

int MapViewportWidget::getBaseTerrainType(uint8_t terrainByte) const {
    const bool isWater = (terrainByte & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isWater) {
        return -1;
    }
    return terrainByte & Colonize::TerrainFeature::TerrainTypeMask;
}

uint8_t MapViewportWidget::getTerrainAt(int tileX, int tileY) const {
    if (tileX < 0 || tileX >= Colonize::MAP_WIDTH || tileY < 0 || tileY >= Colonize::MAP_HEIGHT) {
        return 0xFF;
    }
    return gameState().getTile(0, tileX, tileY).full;
}

uint8_t MapViewportWidget::getTerrainByte(int tileX, int tileY) const {
    if (tileX < 0 || tileX >= Colonize::MAP_WIDTH || tileY < 0 || tileY >= Colonize::MAP_HEIGHT) {
        return 0;
    }
    return gameState().getTile(0, tileX, tileY).full;
}

int MapViewportWidget::getTerrainTileIndex(uint8_t terrainByte, int tileY) const {
    int baseTile = terrainByte & Colonize::TerrainFeature::TerrainTypeMask;
    const bool isSea = (terrainByte & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isSea) {
        baseTile += 9;
    }

    if (baseTile == 1) {
        const bool hasForest = (terrainByte & Colonize::TerrainFeature::LightForest) != 0 ||
                               (terrainByte & Colonize::TerrainFeature::HeavyForest) != 0;
        if (hasForest) {
            baseTile = 8;
        }
    }

    if (tileY == 0 || tileY == Colonize::MAP_HEIGHT - 1) {
        baseTile = 9;
    }

    return std::clamp(baseTile, 0, 17);
}

bool MapViewportWidget::hasFeatureAt(int tileX, int tileY, uint8_t featureMask) const {
    if (tileX < 0 || tileX >= Colonize::MAP_WIDTH || tileY < 0 || tileY >= Colonize::MAP_HEIGHT) {
        return false;
    }

    const uint8_t terrainByte = getTerrainAt(tileX, tileY);
    const bool isWater = (terrainByte & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isWater && featureMask != Colonize::TerrainFeature::River) {
        return false;
    }

    if (featureMask == Colonize::TerrainFeature::Mountain) {
        const bool isMajorRiver = (terrainByte & Colonize::TerrainFeature::MajorRiver) == Colonize::TerrainFeature::MajorRiver;
        if (isMajorRiver) {
            return false;
        }
    }

    if (featureMask == Colonize::TerrainFeature::Hills) {
        const bool hasMountain = (terrainByte & Colonize::TerrainFeature::Mountain) != 0;
        const bool isMajorRiver = (terrainByte & Colonize::TerrainFeature::MajorRiver) == Colonize::TerrainFeature::MajorRiver;
        if (hasMountain && !isMajorRiver) {
            return false;
        }
    }

    return (terrainByte & featureMask) != 0;
}

std::vector<int> MapViewportWidget::getPhysSpriteIndices(int tileX, int tileY) const {
    std::vector<int> indices;

    const uint8_t tile = getTerrainByte(tileX, tileY);
    Colonize::TerrainInfo info;
    info.tileType = (tile & Colonize::TerrainFeature::TerrainTypeMask);
    info.hasLightForest = (tile & Colonize::TerrainFeature::LightForest) != 0;
    info.hasHeavyForest = (tile & Colonize::TerrainFeature::HeavyForest) != 0;
    info.isWater = (tile & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    info.hasHills = (tile & Colonize::TerrainFeature::Hills) != 0;
    info.hasRiver = (tile & Colonize::TerrainFeature::River) != 0;
    info.hasMountain = (tile & Colonize::TerrainFeature::Mountain) != 0;
    info.hasMajorRiver = (tile & Colonize::TerrainFeature::MajorRiver) == Colonize::TerrainFeature::MajorRiver;

    if (info.isWater) {
        return indices;
    }

    auto getConnections = [this](int x, int y, uint8_t featureMask) {
        uint8_t connections = 0;
        if (hasFeatureAt(x + 1, y, featureMask)) connections |= Colonize::PhysConnection::East;
        if (hasFeatureAt(x - 1, y, featureMask)) connections |= Colonize::PhysConnection::West;
        if (hasFeatureAt(x, y + 1, featureMask)) connections |= Colonize::PhysConnection::South;
        if (hasFeatureAt(x, y - 1, featureMask)) connections |= Colonize::PhysConnection::North;
        return connections;
    };

    const bool isDesertWithForest = (info.tileType == 1) && info.hasForest();
    if (info.hasForest() && !isDesertWithForest) {
        auto hasForestAt = [this](int x, int y) {
            if (x < 0 || x >= Colonize::MAP_WIDTH || y < 0 || y >= Colonize::MAP_HEIGHT) {
                return false;
            }
            const uint8_t neighbor = getTerrainByte(x, y);
            const bool hasForest = ((neighbor & Colonize::TerrainFeature::LightForest) != 0 ||
                                    (neighbor & Colonize::TerrainFeature::HeavyForest) != 0) &&
                                   ((neighbor & Colonize::TerrainFeature::Sea) != Colonize::TerrainFeature::Sea);
            const bool isDesertCacti = (neighbor & Colonize::TerrainFeature::TerrainTypeMask) == 1 && hasForest;
            return hasForest && !isDesertCacti;
        };

        uint8_t forestConnections = 0;
        if (hasForestAt(tileX + 1, tileY)) forestConnections |= Colonize::PhysConnection::East;
        if (hasForestAt(tileX - 1, tileY)) forestConnections |= Colonize::PhysConnection::West;
        if (hasForestAt(tileX, tileY + 1)) forestConnections |= Colonize::PhysConnection::South;
        if (hasForestAt(tileX, tileY - 1)) forestConnections |= Colonize::PhysConnection::North;
        indices.push_back(Colonize::PhysBase::Forest + forestConnections);
    }

    if (info.hasMountain && !info.hasMajorRiver) {
        indices.push_back(Colonize::PhysBase::Mountain + getConnections(tileX, tileY, Colonize::TerrainFeature::Mountain));
    } else if (info.hasHills) {
        indices.push_back(Colonize::PhysBase::Hill + getConnections(tileX, tileY, Colonize::TerrainFeature::Hills));
    }

    if (info.hasMajorRiver) {
        uint8_t connections = 0;
        if (hasFeatureAt(tileX + 1, tileY, Colonize::TerrainFeature::River)) connections |= Colonize::PhysConnection::East;
        if (hasFeatureAt(tileX - 1, tileY, Colonize::TerrainFeature::River)) connections |= Colonize::PhysConnection::West;
        if (hasFeatureAt(tileX, tileY + 1, Colonize::TerrainFeature::River)) connections |= Colonize::PhysConnection::South;
        if (hasFeatureAt(tileX, tileY - 1, Colonize::TerrainFeature::River)) connections |= Colonize::PhysConnection::North;
        indices.push_back(Colonize::PhysBase::MajorRiver + connections);
    } else if (info.hasRiver) {
        indices.push_back(Colonize::PhysBase::SmallRiver + getConnections(tileX, tileY, Colonize::TerrainFeature::River));
    }

    return indices;
}

int MapViewportWidget::getResourceSpriteIndex(int tileX, int tileY) const {
    const uint8_t resourceByte = gameState().getTile(2, tileX, tileY).full;
    const bool isWater = (getTerrainAt(tileX, tileY) & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (resourceByte == 0 || (resourceByte & 0xF0) == 0xF0 || isWater) {
        return -1;
    }

    if (resourceByte == 0x01) {
        return Colonize::PhysSpecial::LostCityRumour;
    }

    if ((resourceByte & 0xF0) != 0x60) {
        return -1;
    }

    switch (resourceByte & 0x0F) {
        case 1: return Colonize::PhysResource::Oasis;
        case 2: return Colonize::PhysResource::Wheat;
        case 3: return Colonize::PhysResource::Cotton;
        case 4: return Colonize::PhysResource::Tobacco;
        case 5: return Colonize::PhysResource::SugarCane;
        case 6: return Colonize::PhysResource::IronOre;
        case 7: return Colonize::PhysResource::Fishery;
        case 8: return Colonize::PhysResource::Fur;
        case 9: return Colonize::PhysResource::Deer;
        case 10:
        case 11: return Colonize::PhysResource::Pine;
        case 12: return Colonize::PhysResource::BigSilver;
        case 13: return Colonize::PhysResource::SmallSilver;
        default: return -1;
    }
}

void MapViewportWidget::renderTerrainBlendingToMaster(SDL_Renderer* renderer, AssetManager& assetManager,
                                                      int tileX, int tileY) {
    if (!_physSpriteData || !_terrainSpriteData) {
        return;
    }

    const uint8_t centerTerrain = getTerrainAt(tileX, tileY);
    const int centerType = getBaseTerrainType(centerTerrain);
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
        const uint8_t neighborTerrain = getTerrainAt(neighborX, neighborY);
        const int neighborType = getBaseTerrainType(neighborTerrain);
        if (neighborType < 0 || neighborType == centerType) {
            continue;
        }

        const int neighborTileIndex = getTerrainTileIndex(neighborTerrain, neighborY);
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

    const uint8_t tile = getTerrainAt(tileX, tileY);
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
        const uint8_t riverTile = getTerrainAt(x, y);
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

        const uint8_t landTile = getTerrainAt(x, y);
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
        const int landTileIndex = getTerrainTileIndex(landTerrain, landTerrainY);
        if (landTileIndex < 0 || landTileIndex >= static_cast<int>(_terrainSpriteData->getSpriteCount())) {
            return false;
        }

        const int landType = getBaseTerrainType(landTerrain);
        const int blendType = getBaseTerrainType(blendTerrain);
        bool needsBlend = (landType >= 0 && blendType >= 0 && landType != blendType);
        int blendTileIndex = -1;
        int maskSpriteIndex = -1;
        if (needsBlend) {
            blendTileIndex = getTerrainTileIndex(blendTerrain, blendTerrainY);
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
                                    uint8_t landTerrain, int landTerrainY) {
        if (spriteIndex < 0 || spriteIndex >= static_cast<int>(_physSpriteData->getSpriteCount())) {
            return;
        }
        const int landTileIndex = getTerrainTileIndex(landTerrain, landTerrainY);
        if (landTileIndex < 0 || landTileIndex >= static_cast<int>(_terrainSpriteData->getSpriteCount())) {
            SDL_Texture* texture = physTextures.getSprite(static_cast<size_t>(spriteIndex));
            if (texture) {
                SDL_Rect dstRect{screenX + cornerX, screenY + cornerY, cornerWidth, cornerHeight};
                SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
            }
            return;
        }

        const uint64_t key = (static_cast<uint64_t>(spriteIndex) << 32) |
                             (static_cast<uint64_t>(landTileIndex) << 16) |
                             0x80000000ULL;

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

            int landOffsetX = 0;
            int landOffsetY = 0;
            if (cornerX == 0 && cornerY == 0) {
                landOffsetX = 8;
                landOffsetY = 8;
            } else if (cornerX != 0 && cornerY == 0) {
                landOffsetY = 8;
            } else if (cornerX == 0 && cornerY != 0) {
                landOffsetX = 8;
            }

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
                            row[px] = 0;
                        } else if (paletteIndex == 255) {
                            const int sampleX = std::min(landOffsetX + px, landSprite.getWidth() - 1);
                            const int sampleY = std::min(landOffsetY + py, landSprite.getHeight() - 1);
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

    {
        int spriteIndex = -1;
        uint8_t landTerrain = 0;
        int landTerrainY = tileY;
        if (landN && landW) {
            spriteIndex = Colonize::PhysShoreline::InnerSE;
            landTerrain = terrainN;
            landTerrainY = tileY - 1;
        } else if (landN) {
            spriteIndex = Colonize::PhysShoreline::ExtendSouth;
            landTerrain = terrainN;
            landTerrainY = tileY - 1;
        } else if (landW) {
            spriteIndex = Colonize::PhysShoreline::ExtendEast;
            landTerrain = terrainW;
        } else if (landNW) {
            spriteIndex = Colonize::PhysShoreline::CornerSE;
            landTerrain = terrainNW;
            landTerrainY = tileY - 1;
        }
        if (spriteIndex >= 0) {
            renderCornerWithMask(spriteIndex, 0, 0, halfWidth, halfHeight, landTerrain, landTerrainY);
        }
    }

    {
        int spriteIndex = -1;
        uint8_t landTerrain = 0;
        int landTerrainY = tileY;
        if (landN && landE) {
            spriteIndex = Colonize::PhysShoreline::InnerSW;
            landTerrain = terrainN;
            landTerrainY = tileY - 1;
        } else if (landN) {
            spriteIndex = Colonize::PhysShoreline::ExtendSouth;
            landTerrain = terrainN;
            landTerrainY = tileY - 1;
        } else if (landE) {
            spriteIndex = Colonize::PhysShoreline::ExtendWest;
            landTerrain = terrainE;
        } else if (landNE) {
            spriteIndex = Colonize::PhysShoreline::CornerSW;
            landTerrain = terrainNE;
            landTerrainY = tileY - 1;
        }
        if (spriteIndex >= 0) {
            renderCornerWithMask(spriteIndex, halfWidth, 0, tileScreenWidth - halfWidth, halfHeight, landTerrain, landTerrainY);
        }
    }

    {
        int spriteIndex = -1;
        uint8_t landTerrain = 0;
        int landTerrainY = tileY;
        if (landS && landW) {
            spriteIndex = Colonize::PhysShoreline::InnerNE;
            landTerrain = terrainS;
            landTerrainY = tileY + 1;
        } else if (landS) {
            spriteIndex = Colonize::PhysShoreline::ExtendNorth;
            landTerrain = terrainS;
            landTerrainY = tileY + 1;
        } else if (landW) {
            spriteIndex = Colonize::PhysShoreline::ExtendEast;
            landTerrain = terrainW;
        } else if (landSW) {
            spriteIndex = Colonize::PhysShoreline::CornerNE;
            landTerrain = terrainSW;
            landTerrainY = tileY + 1;
        }
        if (spriteIndex >= 0) {
            renderCornerWithMask(spriteIndex, 0, halfHeight, halfWidth, tileScreenHeight - halfHeight, landTerrain, landTerrainY);
        }
    }

    {
        int spriteIndex = -1;
        uint8_t landTerrain = 0;
        int landTerrainY = tileY;
        if (landS && landE) {
            spriteIndex = Colonize::PhysShoreline::InnerNW;
            landTerrain = terrainS;
            landTerrainY = tileY + 1;
        } else if (landS) {
            spriteIndex = Colonize::PhysShoreline::ExtendNorth;
            landTerrain = terrainS;
            landTerrainY = tileY + 1;
        } else if (landE) {
            spriteIndex = Colonize::PhysShoreline::ExtendWest;
            landTerrain = terrainE;
        } else if (landSE) {
            spriteIndex = Colonize::PhysShoreline::CornerNW;
            landTerrain = terrainSE;
            landTerrainY = tileY + 1;
        }
        if (spriteIndex >= 0) {
            renderCornerWithMask(spriteIndex, halfWidth, halfHeight, tileScreenWidth - halfWidth, tileScreenHeight - halfHeight, landTerrain, landTerrainY);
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