#include "MapViewportWidget.h"
#include "Screen.h"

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
#include "rendering/TileRenderer.h"
#include "rendering/SettlementRenderer.h"
#include "rendering/RenderUtils.h"
#include "game/ClientConfig.h"
#include "game/FogOfWarSystem.h"
#include "models/Colony.h"
#include "game/UnitActionSystem.h"
#include "game/MovementSystem.h"
#include "game/NativeSystem.h"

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

MapViewportWidget& MapViewportWidget::getDefaultViewport() {
    static MapViewportWidget sDefaultViewport(Screen::getDefaultScreen());
    return sDefaultViewport;
}

MapViewportWidget::MapViewportWidget(Screen& screen)
    : _screen(screen) {
}

MapViewportWidget::MapViewportWidget()
    : MapViewportWidget(Screen::getDefaultScreen()) {
}

MapViewportWidget::~MapViewportWidget() {
    clearTextureCaches();
}

void MapViewportWidget::clearTextureCaches() {
    if (_masterMapTexture) {
        SDL_DestroyTexture(_masterMapTexture);
        _masterMapTexture = nullptr;
    }
    _terrainBlender.clearCache();
    _unitRenderer.clearCache();
    _masterMapWidth = 0;
    _masterMapHeight = 0;
    _lastScaleMode = -1;
    std::fill(_tileHasCycling.begin(), _tileHasCycling.end(), 0);
    std::fill(_tileCycleGen.begin(), _tileCycleGen.end(), 0);
    _mapDirty = true;
}

void MapViewportWidget::initialize() {
    const int initialZoom = std::clamp(gameState().getZoomLevel(), 0, 3);
    gameState().setZoomLevel(initialZoom);
    _lastSyncedDiscreteZoom = initialZoom;
    _currentZoom = static_cast<float>(initialZoom);
    _targetZoom = _currentZoom;

    const int mapW = gameState().getMapWidth();
    const int mapH = gameState().getMapHeight();
    int targetTileX = gameState().getActiveUnitMapX();
    int targetTileY = gameState().getActiveUnitMapY();
    if (targetTileX < 0 || targetTileX >= mapW || targetTileY < 0 || targetTileY >= mapH ||
        (targetTileX == 0 && targetTileY == 0)) {
        targetTileX = gameState().getViewportX();
        targetTileY = gameState().getViewportY();
    }
    if (targetTileX < 0 || targetTileX >= mapW || targetTileY < 0 || targetTileY >= mapH ||
        (targetTileX == 0 && targetTileY == 0)) {
        targetTileX = mapW / 2;
        targetTileY = mapH / 2;
    }

    _camera.setSelectedTile(std::clamp(targetTileX, 0, std::max(0, mapW - 1)),
                            std::clamp(targetTileY, 0, std::max(0, mapH - 1)), mapW, mapH);

    syncCameraViewportMetrics();
    centerOnTile(_camera.getSelectedTileX(), _camera.getSelectedTileY());

    // Seed edge-scroll with a safe in-viewport position until first mouse motion event.
    int screenWidth = 320;
    int screenHeight = 200;
    if (_screen.getScreenManager() != nullptr || _screen.getRenderer() != nullptr) {
        _screen.getScreenSize(screenWidth, screenHeight);
    } else if (SDL_Window* window = getFocusedWindow()) {
        SDL_GetWindowSize(window, &screenWidth, &screenHeight);
    }
    const SDL_Rect viewportRect = getViewportRect(screenWidth, screenHeight);
    _camera.setMouseScreenPos(viewportRect.x + (viewportRect.w / 2),
                              viewportRect.y + (viewportRect.h / 2));
    _camera.setMouseInWindow(false);
}

void MapViewportWidget::handleMouseMotion(int screenX, int screenY) {
    _camera.setMouseScreenPos(screenX, screenY);
    _camera.setMouseInWindow(true);
}

void MapViewportWidget::handleMouseLeave() {
    _camera.setMouseInWindow(false);
}

void MapViewportWidget::handleMouseWheel(int wheelDelta) {
    if (wheelDelta == 0) {
        return;
    }
    const auto* cfg = _screen.getClientConfig();
    if (cfg && cfg->isSmoothMouseWheelZoomEnabled()) {
        const float current = getEffectiveZoom();
        if (_lastSyncedDiscreteZoom < 0) {
            _currentZoom = current;
            _targetZoom = current;
            _lastSyncedDiscreteZoom = std::clamp(gameState().getZoomLevel(), 0, 3);
        }
        const float step = (wheelDelta > 0) ? -0.25f : 0.25f;
        _targetZoom = std::clamp(_targetZoom + step, 0.0f, 3.0f);
        _zoomAnchorX = _camera.getMouseScreenX();
        _zoomAnchorY = _camera.getMouseScreenY();
        const int rounded = std::clamp(static_cast<int>(std::lround(_targetZoom)), 0, 3);
        _lastSyncedDiscreteZoom = rounded;
        gameState().setZoomLevel(rounded);
        return;
    }
    changeZoomLevel(gameState().getZoomLevel() + (wheelDelta > 0 ? -1 : 1),
                    _camera.getMouseScreenX(), _camera.getMouseScreenY());
}

void MapViewportWidget::handleMouseClick(int screenX, int screenY) {
    int tileX = 0;
    int tileY = 0;
    if (screenPointToMapTile(screenX, screenY, tileX, tileY)) {
        _camera.setSelectedTile(tileX, tileY, gameState().getMapWidth(), gameState().getMapHeight());

        // Select / cycle through player's units at this tile
        const int humanNation = gameState().getHumanPlayerIndex();
        if (humanNation >= 0) {
            const auto* gd = gameState().getGameData() ? gameState().getGameData() : _screen.getGameData().get();
            std::vector<int> playerUnitsAtTile;
            const auto& units = gameState().getUnits();
            for (int i = 0; i < static_cast<int>(units.size()); ++i) {
                const auto& u = units[i];
                if (u.type != 0xFF && !u.isInEuropeOrTransit() && u.x == tileX && u.y == tileY &&
                    u.owner == static_cast<uint8_t>(humanNation) &&
                    !UnitActionSystem::isREFUnit(gameState(), u)) {
                    if (gd) {
                        if (MovementSystem::getCarrierUnitIndex(gameState(), *gd, i) >= 0) {
                            continue;
                        }
                    } else {
                        if (MovementSystem::getCarrierUnitIndex(gameState(), i) >= 0) {
                            continue;
                        }
                    }
                    playerUnitsAtTile.push_back(i);
                }
            }
            std::stable_partition(playerUnitsAtTile.begin(), playerUnitsAtTile.end(), [&](int idx) {
                const auto* unit = gameState().getUnit(idx);
                return unit != nullptr && unit->order == UnitActionSystem::kOrderNone;
            });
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
                auto* selUnit = gameState().getUnit(nextUnit);
                if (selUnit && selUnit->order == UnitActionSystem::kOrderGoTo) {
                    selUnit->order = UnitActionSystem::kOrderNone;
                    selUnit->setGotoTarget(0, 0);
                    selUnit->setGoToEurope(false);
                }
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
        _camera.setSelectedTile(tileX, tileY, gameState().getMapWidth(), gameState().getMapHeight());
        gameState().setActiveUnitIndex(-1);
        centerOnSelectedTile();
    }
}

void MapViewportWidget::ensureMoveVisibleInViewport(int fromX, int fromY, int toX, int toY) {
    if (!_gameState) {
        return;
    }
    const int minX = std::min(fromX, toX);
    const int maxX = std::max(fromX, toX);
    const int minY = std::min(fromY, toY);
    const int maxY = std::max(fromY, toY);

    const float scrollX = getScrollTileX();
    const float scrollY = getScrollTileY();
    const float visW = getVisibleTilesW();
    const float visH = getVisibleTilesH();
    const int mapW = gameState().getMapWidth();
    const int mapH = gameState().getMapHeight();

    const bool outLeft = (static_cast<float>(minX) < scrollX + 2.0f) && (scrollX > 1.0f);
    const bool outTop = (static_cast<float>(minY) < scrollY + 2.0f) && (scrollY > 1.0f);
    const bool outRight = (static_cast<float>(maxX) > scrollX + visW - 2.0f) &&
                          (scrollX + visW < static_cast<float>(mapW - 1));
    const bool outBottom = (static_cast<float>(maxY) > scrollY + visH - 2.0f) &&
                           (scrollY + visH < static_cast<float>(mapH - 1));

    if (outLeft || outTop || outRight || outBottom) {
        centerOnTile(fromX, fromY);
    }
}

void MapViewportWidget::nudgeScroll(int nativePixelsX, int nativePixelsY) {
    syncCameraViewportMetrics();
    _camera.nudgeScrollFloat(nativePixelsX, nativePixelsY, getEffectiveZoom(), gameState().getMapWidth(), gameState().getMapHeight());
    syncViewportState();
}

void MapViewportWidget::updateZoom(float deltaTime) {
    if (!_gameState) {
        return;
    }
    const auto* cfg = _screen.getClientConfig();
    const bool smoothEnabled = (cfg && cfg->isSmoothMouseWheelZoomEnabled());
    if (!smoothEnabled) {
        const float discreteZoom = static_cast<float>(std::clamp(gameState().getZoomLevel(), 0, 3));
        const bool wasFractional = (std::abs(_currentZoom - discreteZoom) > 0.001f);
        _currentZoom = discreteZoom;
        _targetZoom = discreteZoom;
        _lastSyncedDiscreteZoom = gameState().getZoomLevel();
        if (wasFractional) {
            clampScroll();
            syncViewportState();
        }
        return;
    }

    (void)getEffectiveZoom();
    if (std::abs(_targetZoom - _currentZoom) <= 0.0005f) {
        return;
    }

    syncCameraViewportMetrics();
    int screenWidth = 320;
    int screenHeight = 200;
    if (_screen.getScreenManager() != nullptr || _screen.getRenderer() != nullptr) {
        _screen.getScreenSize(screenWidth, screenHeight);
    } else if (SDL_Window* window = getFocusedWindow()) {
        SDL_GetWindowSize(window, &screenWidth, &screenHeight);
    }

    const float clampedDt = std::clamp(deltaTime, 0.0f, 0.1f);
    const float alpha = 1.0f - std::exp(-16.0f * clampedDt);
    float nextZoom = _currentZoom + (_targetZoom - _currentZoom) * alpha;
    if (std::abs(_targetZoom - nextZoom) < 0.002f) {
        nextZoom = _targetZoom;
    }

    _camera.changeZoomLevelFloat(_currentZoom, nextZoom, _zoomAnchorX, _zoomAnchorY,
                                 screenWidth, screenHeight,
                                 gameState().getMapWidth(), gameState().getMapHeight());
    _currentZoom = nextZoom;
    syncViewportState();
}

void MapViewportWidget::updateAutoScroll(float deltaTime) {
    if (const auto* cfg = _screen.getClientConfig()) {
        if (cfg->getEdgeScrollMode() == EdgeScrollMode::Off) {
            return;
        }
        if (cfg->getEdgeScrollMode() == EdgeScrollMode::FullscreenOnly) {
            bool isFullscreenNow = cfg->isFullscreen();
            SDL_Window* win = _screen.getScreenManager()
                ? _screen.getScreenManager()->getWindow()
                : getFocusedWindow();
            if (win) {
                const Uint32 flags = SDL_GetWindowFlags(win);
                isFullscreenNow =
                    (flags & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP)) != 0;
            }
            if (!isFullscreenNow) {
                return;
            }
        }
    }
    if (_screen.getScreenManager() == nullptr) {
        SDL_Window* window = SDL_GetMouseFocus();
        if (!window) {
            _camera.setMouseInWindow(false);
            return;
        }
    }
    if (!_camera.isMouseInWindow()) {
        return;
    }

    syncCameraViewportMetrics();
    int screenWidth = 320;
    int screenHeight = 200;
    if (_screen.getScreenManager() != nullptr || _screen.getRenderer() != nullptr) {
        _screen.getScreenSize(screenWidth, screenHeight);
    } else if (SDL_Window* window = getFocusedWindow()) {
        SDL_GetWindowSize(window, &screenWidth, &screenHeight);
    }

    const float scrollTilesPerSecond = _screen.getClientConfig()
        ? _screen.getClientConfig()->getEdgeScrollTilesPerSecond()
        : ClientConfig::edgeScrollSpeedToTilesPerSecond(EdgeScrollSpeed::Normal);

    const float oldX = _camera.getScrollTileX();
    const float oldY = _camera.getScrollTileY();
    _camera.updateAutoScrollFloat(deltaTime, getEffectiveZoom(), screenWidth, screenHeight,
                                  gameState().getMapWidth(), gameState().getMapHeight(), scrollTilesPerSecond);
    if (_camera.getScrollTileX() != oldX || _camera.getScrollTileY() != oldY) {
        syncViewportState();
    }
}

void MapViewportWidget::renderTileBaseAndFeaturesToMaster(SDL_Renderer* renderer, AssetManager& assetManager,
                                                          const CachedSpriteSheet& terrain, const CachedSpriteSheet* phys,
                                                          int tileX, int tileY) {
    const SDL_Rect dstRect{tileX * 16, tileY * 16, 16, 16};
    const uint8_t terrainByte = getTerrainByte(tileX, tileY);
    const int spriteIndex = getTerrainTileIndex(terrainByte, tileY);
    if (SDL_Texture* baseTex = terrain.getSprite(static_cast<size_t>(spriteIndex))) {
        SDL_RenderCopy(renderer, baseTex, nullptr, &dstRect);
    }

    renderTerrainBlendingToMaster(renderer, assetManager, tileX, tileY);

    if (phys) {
        renderShorelinesToMaster(renderer, assetManager, tileX, tileY, *phys);

        for (int physIndex : getPhysSpriteIndices(tileX, tileY)) {
            if (SDL_Texture* texture = phys->getSprite(static_cast<size_t>(physIndex))) {
                SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
            }
        }

        const int impIndex = getImprovementSpriteIndex(tileX, tileY);
        if (impIndex >= 0) {
            if (SDL_Texture* texture = phys->getSprite(static_cast<size_t>(impIndex))) {
                SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
            }
        }

        const int resIndex = getResourceSpriteIndex(tileX, tileY);
        if (resIndex >= 0) {
            if (SDL_Texture* texture = phys->getSprite(static_cast<size_t>(resIndex))) {
                SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
            }
        }

        for (int roadIndex : getRoadSpriteIndices(tileX, tileY)) {
            if (SDL_Texture* texture = phys->getSprite(static_cast<size_t>(roadIndex))) {
                SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
            }
        }
    }
}

void MapViewportWidget::renderFogOfWarTileToMaster(SDL_Renderer* renderer, AssetManager& assetManager,
                                                   SDL_Texture* fowSprite, int tileX, int tileY, uint8_t playerMask) {
    const SDL_Rect dstRect{tileX * 16, tileY * 16, 16, 16};
    SDL_Color blackCol = _screen.getColor(PaletteIndex::Black);
    if (const auto pal = assetManager.getDefaultPalette()) {
        const auto c = pal->getColor(PaletteIndex::Black);
        blackCol = SDL_Color{c.r, c.g, c.b, 255};
    }
    SDL_SetRenderDrawColor(renderer, blackCol.r, blackCol.g, blackCol.b, blackCol.a);
    SDL_RenderFillRect(renderer, &dstRect);
    if (fowSprite) {
        SDL_RenderCopy(renderer, fowSprite, nullptr, &dstRect);
    }
    renderFogOfWarBlendingToMaster(renderer, assetManager, tileX, tileY, playerMask);
}

bool MapViewportWidget::computeTileHasCycling(int tileX, int tileY, const CachedSpriteSheet& terrain,
                                              const CachedSpriteSheet* phys) const {
    const int humanNation = gameState().getHumanPlayerIndex();
    const uint8_t playerMask = (humanNation >= 0) ? static_cast<uint8_t>(0x10 << humanNation) : 0;
    const bool isShrouded = (!_showHiddenTerrain && humanNation >= 0 &&
                             (gameState().getTile(3, tileX, tileY).full & playerMask) == 0);

    static constexpr int dx[4] = {0, 1, 0, -1};
    static constexpr int dy[4] = {-1, 0, 1, 0};

    if (isShrouded) {
        for (int dir = 0; dir < 4; ++dir) {
            const int nx = tileX + dx[dir];
            const int ny = tileY + dy[dir];
            if (nx < 0 || nx >= gameState().getMapWidth() || ny < 0 || ny >= gameState().getMapHeight()) {
                continue;
            }
            if ((gameState().getTile(3, nx, ny).full & playerMask) != 0) {
                const uint8_t nL0 = getTerrainByte(nx, ny);
                if (terrain.hasCycledSprite(static_cast<size_t>(getTerrainTileIndex(nL0, ny)))) {
                    return true;
                }
            }
        }
        return false;
    }

    const uint8_t l0 = getTerrainByte(tileX, tileY);
    if (terrain.hasCycledSprite(static_cast<size_t>(getTerrainTileIndex(l0, tileY)))) {
        return true;
    }

    if (phys) {
        for (int physIdx : getPhysSpriteIndices(tileX, tileY)) {
            if (physIdx >= 0 && phys->hasCycledSprite(static_cast<size_t>(physIdx))) {
                return true;
            }
        }
    }

    const bool isArctic = TileRenderer::isArcticTile(l0, tileY, gameState().getMapHeight());
    const bool isWater = !isArctic && ((l0 & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea);

    if (!isWater) {
        for (int dir = 0; dir < 4; ++dir) {
            const int nx = tileX + dx[dir];
            const int ny = tileY + dy[dir];
            if (nx < 0 || nx >= gameState().getMapWidth() || ny < 0 || ny >= gameState().getMapHeight()) {
                continue;
            }
            const uint8_t nL0 = getTerrainByte(nx, ny);
            const bool nArctic = TileRenderer::isArcticTile(nL0, ny, gameState().getMapHeight());
            const bool nWater = !nArctic && ((nL0 & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea);
            if (!nWater && terrain.hasCycledSprite(static_cast<size_t>(getTerrainTileIndex(nL0, ny)))) {
                return true;
            }
        }
    } else if (phys) {
        auto isLandAt = [&](int x, int y) {
            if (y < 0 || y >= gameState().getMapHeight()) return true;
            if (x < 0 || x >= gameState().getMapWidth()) return false;
            const uint8_t t = getTerrainByte(x, y);
            return TileRenderer::isArcticTile(t, y, gameState().getMapHeight()) ||
                   ((t & Colonize::TerrainFeature::Sea) != Colonize::TerrainFeature::Sea);
        };
        const bool landN = isLandAt(tileX, tileY - 1);
        const bool landS = isLandAt(tileX, tileY + 1);
        const bool landE = isLandAt(tileX + 1, tileY);
        const bool landW = isLandAt(tileX - 1, tileY);
        const bool landNE = isLandAt(tileX + 1, tileY - 1);
        const bool landNW = isLandAt(tileX - 1, tileY - 1);
        const bool landSE = isLandAt(tileX + 1, tileY + 1);
        const bool landSW = isLandAt(tileX - 1, tileY + 1);
        if ((landN && landNW && landW && !landS && !landE) ||
            (landN && landNE && landE && !landS && !landW) ||
            (landS && landSW && landW && !landN && !landE) ||
            (landS && landSE && landE && !landN && !landW)) {
            return true;
        }
    }

    return false;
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

    const int mapW = gameState().getMapWidth();
    const int mapH = gameState().getMapHeight();
    if (!_masterMapTexture || _masterMapWidth != mapW || _masterMapHeight != mapH) {
        if (_masterMapTexture) {
            SDL_DestroyTexture(_masterMapTexture);
            _masterMapTexture = nullptr;
        }
        _masterMapWidth = 0;
        _masterMapHeight = 0;
        _lastScaleMode = -1;

        SDL_RendererInfo rendererInfo{};
        if (SDL_GetRendererInfo(renderer, &rendererInfo) == 0) {
            const int texW = mapW * 16;
            const int texH = mapH * 16;
            if ((rendererInfo.max_texture_width > 0 && texW > rendererInfo.max_texture_width) ||
                (rendererInfo.max_texture_height > 0 && texH > rendererInfo.max_texture_height)) {
                std::cerr << "MapViewportWidget: map texture " << texW << "x" << texH
                          << " exceeds renderer limit " << rendererInfo.max_texture_width
                          << "x" << rendererInfo.max_texture_height << "\n";
                return;
            }
        }

        _masterMapTexture = SDL_CreateTexture(
            renderer,
            SDL_PIXELFORMAT_RGBA8888,
            SDL_TEXTUREACCESS_TARGET,
            mapW * 16,
            mapH * 16
        );
        if (!_masterMapTexture) {
            std::cerr << "MapViewportWidget: failed to create master texture: " << SDL_GetError() << "\n";
            return;
        }
        _masterMapWidth = mapW;
        _masterMapHeight = mapH;
    }
    const size_t tileTotal = static_cast<size_t>(mapW) * static_cast<size_t>(mapH);
    _tileHasCycling.assign(tileTotal, 0);
    _tileCycleGen.assign(tileTotal, 0);

    SDL_Texture* prevTarget = SDL_GetRenderTarget(renderer);
    SDL_SetRenderTarget(renderer, _masterMapTexture);

    // Clear background to palette black
    SDL_Color clearBlack = _screen.getColor(PaletteIndex::Black);
    if (const auto pal = assetManager.getDefaultPalette()) {
        const auto c = pal->getColor(PaletteIndex::Black);
        clearBlack = SDL_Color{c.r, c.g, c.b, 255};
    }
    SDL_SetRenderDrawColor(renderer, clearBlack.r, clearBlack.g, clearBlack.b, clearBlack.a);
    SDL_RenderClear(renderer);

    // 1. Render base terrain tiles (Pass 1)
    for (int tileY = 0; tileY < gameState().getMapHeight(); ++tileY) {
        for (int tileX = 0; tileX < gameState().getMapWidth(); ++tileX) {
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
    for (int tileY = 0; tileY < gameState().getMapHeight(); ++tileY) {
        for (int tileX = 0; tileX < gameState().getMapWidth(); ++tileX) {
            renderTerrainBlendingToMaster(renderer, assetManager, tileX, tileY);
        }
    }

    // 3. Render shorelines and river mouths (Pass 3)
    if (phys) {
        for (int tileY = 0; tileY < gameState().getMapHeight(); ++tileY) {
            for (int tileX = 0; tileX < gameState().getMapWidth(); ++tileX) {
                renderShorelinesToMaster(renderer, assetManager, tileX, tileY, *phys);
            }
        }
    }

    // 4. Render physical features: hills, mountains, forests, and inland rivers (Pass 4)
    if (phys) {
        for (int tileY = 0; tileY < gameState().getMapHeight(); ++tileY) {
            for (int tileX = 0; tileX < gameState().getMapWidth(); ++tileX) {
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
        for (int tileY = 0; tileY < gameState().getMapHeight(); ++tileY) {
            for (int tileX = 0; tileX < gameState().getMapWidth(); ++tileX) {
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
        for (int tileY = 0; tileY < gameState().getMapHeight(); ++tileY) {
            for (int tileX = 0; tileX < gameState().getMapWidth(); ++tileX) {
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

    // 8. Render Fog of War Shroud if not displaying hidden terrain
    if (!_showHiddenTerrain) {
        const int humanNation = gameState().getHumanPlayerIndex();
        if (humanNation >= 0) {
            const uint8_t playerMask = static_cast<uint8_t>(0x10 << humanNation);
            SDL_Texture* fowSprite = phys ? phys->getSprite(static_cast<size_t>(Colonize::PhysMisc::FogOfWar)) : nullptr;
            for (int tileY = 0; tileY < gameState().getMapHeight(); ++tileY) {
                for (int tileX = 0; tileX < gameState().getMapWidth(); ++tileX) {
                    const uint8_t vis = gameState().getTile(3, tileX, tileY).full;
                    if ((vis & playerMask) == 0) {
                        renderFogOfWarTileToMaster(renderer, assetManager, fowSprite, tileX, tileY, playerMask);
                    }
                }
            }
        }
    }

    for (int tileY = 0; tileY < gameState().getMapHeight(); ++tileY) {
        for (int tileX = 0; tileX < gameState().getMapWidth(); ++tileX) {
            const size_t idx = static_cast<size_t>(tileY) * static_cast<size_t>(gameState().getMapWidth()) + static_cast<size_t>(tileX);
            if (idx < _tileHasCycling.size()) _tileHasCycling[idx] = computeTileHasCycling(tileX, tileY, *terrain, phys.get()) ? 1 : 0;
        }
    }
    std::fill(_tileCycleGen.begin(), _tileCycleGen.end(), assetManager.getWaterColorCycleGeneration());

    SDL_SetRenderTarget(renderer, prevTarget);
    _mapDirty = false;
}

void MapViewportWidget::refreshVisibleCyclingTiles(SDL_Renderer* renderer, AssetManager& assetManager,
                                                   int startTileX, int startTileY, int endTileX, int endTileY) {
    if (!_masterMapTexture) {
        return;
    }

    const uint64_t curGen = assetManager.getWaterColorCycleGeneration();
    std::vector<std::pair<int, int>> staleTiles;
    const int minX = std::max(0, startTileX);
    const int minY = std::max(0, startTileY);
    const int maxX = std::min<int>(gameState().getMapWidth(), endTileX);
    const int maxY = std::min<int>(gameState().getMapHeight(), endTileY);

    const int mapW = gameState().getMapWidth();
    for (int tileY = minY; tileY < maxY; ++tileY) {
        for (int tileX = minX; tileX < maxX; ++tileX) {
            const size_t idx = static_cast<size_t>(tileY) * static_cast<size_t>(mapW) + static_cast<size_t>(tileX);
            if (idx < _tileHasCycling.size() && idx < _tileCycleGen.size() &&
                _tileHasCycling[idx] != 0 && _tileCycleGen[idx] != curGen) {
                staleTiles.emplace_back(tileX, tileY);
            }
        }
    }

    if (staleTiles.empty()) {
        return;
    }

    auto terrain = assetManager.loadSpriteSheet("TERRAIN.SS");
    auto phys = assetManager.loadSpriteSheet("PHYS0.SS");
    auto icons = assetManager.loadSpriteSheet("ICONS.SS");
    if (!terrain) {
        return;
    }

    const int humanNation = gameState().getHumanPlayerIndex();
    const uint8_t playerMask = (humanNation >= 0) ? static_cast<uint8_t>(0x10 << humanNation) : 0;
    const auto* gd = gameState().getGameData() ? gameState().getGameData() : _screen.getGameData().get();
    const auto* pal = _screen.getPalette().get();
    SDL_Texture* fowSprite = phys ? phys->getSprite(static_cast<size_t>(Colonize::PhysMisc::FogOfWar)) : nullptr;

    SDL_Texture* prevTarget = SDL_GetRenderTarget(renderer);
    const bool hadClip = (SDL_RenderIsClipEnabled(renderer) == SDL_TRUE);
    SDL_Rect prevClip{};
    if (hadClip) {
        SDL_RenderGetClipRect(renderer, &prevClip);
    }

    SDL_SetRenderTarget(renderer, _masterMapTexture);

    for (const auto& [tileX, tileY] : staleTiles) {
        const SDL_Rect tileRect{tileX * 16, tileY * 16, 16, 16};
        SDL_RenderSetClipRect(renderer, &tileRect);

        const bool shrouded = (!_showHiddenTerrain && humanNation >= 0 &&
                               (gameState().getTile(3, tileX, tileY).full & playerMask) == 0);
        if (!shrouded) {
            renderTileBaseAndFeaturesToMaster(renderer, assetManager, *terrain, phys.get(), tileX, tileY);

            if (icons) {
                const auto& tribes = gameState().getTribes();
                for (size_t vIdx = 0; vIdx < tribes.size(); ++vIdx) {
                    const auto& tr = tribes[vIdx];
                    if (std::abs(static_cast<int>(tr.x) - tileX) <= 1 &&
                        std::abs(static_cast<int>(tr.y) - tileY) <= 1) {
                        renderIndianVillageAtIndexToMaster(renderer, *icons, vIdx, humanNation, gd, pal);
                    }
                }
                for (const auto& col : gameState().getColonies()) {
                    if (std::abs(static_cast<int>(col.x) - tileX) <= 1 &&
                        std::abs(static_cast<int>(col.y) - tileY) <= 1) {
                        renderColonyToMaster(renderer, *icons, col);
                    }
                }
            }
        } else {
            renderFogOfWarTileToMaster(renderer, assetManager, fowSprite, tileX, tileY, playerMask);
        }

        const size_t idx = static_cast<size_t>(tileY) * static_cast<size_t>(mapW) + static_cast<size_t>(tileX);
        if (idx < _tileCycleGen.size()) _tileCycleGen[idx] = curGen;
    }

    SDL_RenderSetClipRect(renderer, hadClip ? &prevClip : nullptr);
    SDL_SetRenderTarget(renderer, prevTarget);
}

void MapViewportWidget::renderIndianVillageAtIndexToMaster(SDL_Renderer* renderer, const CachedSpriteSheet& iconTextures,
                                                           size_t villageIndex, int humanNation,
                                                           const Colonize::GameData* gd, const Colonize::Palette* pal) {
    const auto& tr = gameState().getTribes()[villageIndex];
    if (tr.x >= gameState().getMapWidth() || tr.y >= gameState().getMapHeight()) {
        return;
    }

    int exclamCount = 0;
    uint8_t exclamColor = PaletteIndex::SelectionGreen;
    int rivalNation = -1;
    int threatVal = -1;
    if (humanNation >= 0) {
        Colonize::GameData fallbackData;
        const auto* threatGd = gd ? gd : &fallbackData;
        exclamCount = NativeSystem::getExclamCount(gameState(), static_cast<int>(villageIndex), static_cast<uint8_t>(humanNation));
        exclamColor = NativeSystem::getExclamColor(gameState(), static_cast<int>(villageIndex), static_cast<uint8_t>(humanNation));
        rivalNation = NativeSystem::getRivalAlarmNation(gameState(), static_cast<int>(villageIndex), static_cast<uint8_t>(humanNation));
        int hatedNation = NativeSystem::calculateVillageThreat(gameState(), *threatGd, static_cast<int>(villageIndex), &threatVal);
        if (hatedNation != humanNation) {
            threatVal = 0;
        }
    }

    VillageRenderOptions opts;
    opts.zoomFactor = 1.0f;
    opts.scaleX = 1.0f;
    opts.scaleY = 1.0f;
    opts.centerOverCell = true;
    opts.palette = pal;
    opts.gameData = gd;
    opts.exclamCount = exclamCount;
    opts.exclamColor = exclamColor;
    opts.rivalNationBg = rivalNation;
    opts.exclamThreatValue = threatVal;
    SettlementRenderer::renderIndianVillage(renderer, iconTextures, tr.nation, tr.mission, tr.state.capital != 0,
                                            tr.x * 16, tr.y * 16, opts);
}

void MapViewportWidget::renderIndianVillagesToMaster(SDL_Renderer* renderer, const CachedSpriteSheet& iconTextures) {
    const int humanNation = gameState().getHumanPlayerIndex();
    const auto* gd = gameState().getGameData() ? gameState().getGameData() : _screen.getGameData().get();
    const auto* pal = _screen.getPalette().get();

    for (size_t vIdx = 0; vIdx < gameState().getTribes().size(); ++vIdx) {
        renderIndianVillageAtIndexToMaster(renderer, iconTextures, vIdx, humanNation, gd, pal);
    }
}

void MapViewportWidget::renderColonyToMaster(SDL_Renderer* renderer, const CachedSpriteSheet& iconTextures,
                                             const Colonize::ColonyData& col) {
    if (col.x >= gameState().getMapWidth() || col.y >= gameState().getMapHeight()) {
        return;
    }
    ColonyRenderOptions opts;
    opts.zoomFactor = 1.0f;
    opts.scaleX = 1.0f;
    opts.scaleY = 1.0f;
    opts.centerOverCell = true;
    SettlementRenderer::renderColony(renderer, iconTextures, col.buildings.stockade, col.nation,
                                     col.x * 16, col.y * 16, opts);
}

void MapViewportWidget::renderColoniesToMaster(SDL_Renderer* renderer, const CachedSpriteSheet& iconTextures) {
    for (const auto& col : gameState().getColonies()) {
        renderColonyToMaster(renderer, iconTextures, col);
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

    const float nativeTileSize = getNativeTileSizeFloat();
    const float zoomFactor = nativeTileSize / 16.0f;
    const float zScaleX = scaleX * zoomFactor;
    const float zScaleY = scaleY * zoomFactor;
    const float visibleTilesW = getVisibleTilesW();
    const float visibleTilesH = getVisibleTilesH();

    const float scrollX = _camera.getScrollTileX();
    const float scrollY = _camera.getScrollTileY();

    const int srcX = static_cast<int>(std::floor(scrollX * 16.0f));
    const int srcY = static_cast<int>(std::floor(scrollY * 16.0f));

    const int startTileX = std::max(0, static_cast<int>(std::floor(scrollX)) - 1);
    const int startTileY = std::max(0, static_cast<int>(std::floor(scrollY)) - 1);
    const int endTileX = std::min<int>(gameState().getMapWidth(), static_cast<int>(std::ceil(scrollX + visibleTilesW)) + 1);
    const int endTileY = std::min<int>(gameState().getMapHeight(), static_cast<int>(std::ceil(scrollY + visibleTilesH)) + 1);

    for (const auto& col : gameState().getColonies()) {
        if (col.x < startTileX || col.x >= endTileX || col.y < startTileY || col.y >= endTileY) {
            continue;
        }

        const int humanNation = gameState().getHumanPlayerIndex();
        if (!_showHiddenTerrain && humanNation >= 0 &&
            !FogOfWarSystem::isTileVisible(gameState(), humanNation, col.x, col.y)) {
            continue;
        }

        const int screenCenterX = viewportRect.x + static_cast<int>(std::lround((col.x * 16 + 8 - srcX) * zScaleX));
        const int screenCenterY = viewportRect.y + static_cast<int>(std::lround((col.y * 16 + 8 - srcY) * zScaleY));
        const int screenBottomY = viewportRect.y + static_cast<int>(std::lround(((col.y + 1) * 16 - srcY) * zScaleY));

        // 1. Draw Population number centered in the middle of the colony (pure unhinted glyph, no highlight, no shadow)
        if (tinyFont) {
            std::string popStr = std::to_string(col.population);
            const int solPct = _gameState ? Colony::getSonsOfLibertyPercent(col, *_gameState) : 0;
            const uint8_t popColorIdx = EntityRenderer::getColonyPopulationColorIndex(col, solPct);

            const auto fallbackSdl = _screen.getColor(popColorIdx);
            Colonize::RGBA numColor{fallbackSdl.r, fallbackSdl.g, fallbackSdl.b, fallbackSdl.a};
            if (const auto pal = fontManager->getPalette()) {
                const auto c = pal->getColor(popColorIdx);
                numColor = Colonize::RGBA{c.r, c.g, c.b, 255};
            }

            Colonize::TextRenderOptions popOptions;
            popOptions.textColor = numColor;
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
                            const int posX = screenCenterX - static_cast<int>(std::lround(visualCenterX * zScaleX));
                            const int posY = screenBottomY - (screenBottomY - screenCenterY) - static_cast<int>(std::lround(visualCenterY * zScaleY));
                            const int texW = static_cast<int>(std::lround(renderedPop.width * zScaleX));
                            const int texH = static_cast<int>(std::lround(renderedPop.height * zScaleY));

                            SDL_Rect popDst{posX, posY, texW, texH};
                            SDL_RenderCopy(renderer, popTex, nullptr, &popDst);

                            SDL_DestroyTexture(popTex);
                        }
                        SDL_FreeSurface(surf);
                    }
                }
            }
        }

        // 2. Draw Colony Name below tile aligned from the left side of the colony icon (1px black drop shadow)
        if (regularFont) {
            std::string nameStr(col.name);
            if (!nameStr.empty()) {
                Colonize::TextRenderOptions nameOptions;
                const auto fallbackWhite = _screen.getColor(PaletteIndex::White);
                nameOptions.textColor = Colonize::RGBA{fallbackWhite.r, fallbackWhite.g, fallbackWhite.b, fallbackWhite.a};
                if (const auto pal = fontManager->getPalette()) {
                    const auto c = pal->getColor(PaletteIndex::White);
                    nameOptions.textColor = Colonize::RGBA{c.r, c.g, c.b, 255};
                }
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
                                const int screenTileLeft = viewportRect.x + static_cast<int>(std::lround((col.x * 16 - srcX) * zScaleX));
                                const int posX = screenTileLeft + static_cast<int>(std::lround(2.0f * zScaleX));
                                const int posY = screenBottomY;
                                const int texW = static_cast<int>(std::lround(renderedName.width * zScaleX));
                                const int texH = static_cast<int>(std::lround(renderedName.height * zScaleY));
                                const int shadowOffX = std::max(1, static_cast<int>(std::lround(1.0f * zScaleX)));
                                const int shadowOffY = std::max(1, static_cast<int>(std::lround(1.0f * zScaleY)));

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
    const int humanNation = _gameState ? _gameState->getHumanPlayerIndex() : -1;
    return EntityRenderer::getUnitNationColor(unit, nullptr, nullptr, humanNation);
}

char MapViewportWidget::getUnitOrderShortcut(uint8_t order) const {
    return EntityRenderer::getUnitOrderShortcut(order);
}

void MapViewportWidget::renderUnits(SDL_Renderer* renderer, AssetManager& assetManager, FontManager* fontManager,
                                   const SDL_Rect& viewportRect, float scaleX, float scaleY,
                                   UnitRenderPass pass) {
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

    const float nativeTileSize = getNativeTileSizeFloat();
    const float visibleTilesW = getVisibleTilesW();
    const float visibleTilesH = getVisibleTilesH();

    const float scrollX = _camera.getScrollTileX();
    const float scrollY = _camera.getScrollTileY();

    const int startTileX = std::max(0, static_cast<int>(std::floor(scrollX)) - 1);
    const int startTileY = std::max(0, static_cast<int>(std::floor(scrollY)) - 1);
    const int endTileX = std::min<int>(gameState().getMapWidth(), static_cast<int>(std::ceil(scrollX + visibleTilesW)) + 1);
    const int endTileY = std::min<int>(gameState().getMapHeight(), static_cast<int>(std::ceil(scrollY + visibleTilesH)) + 1);

    if (pass != UnitRenderPass::ActiveOnly) {
        _colonyTileIndices.clear();
        for (const auto& col : gameState().getColonies()) {
            if (col.x < gameState().getMapWidth() && col.y < gameState().getMapHeight()) {
                _colonyTileIndices.insert(col.y * gameState().getMapWidth() + col.x);
            }
        }

        _tileGroups.clear();

        const auto& units = _unitRenderOverride ? *_unitRenderOverride : gameState().getUnits();
        const int activeUnitIdx = _unitRenderOverride ? -1 : gameState().getActiveUnitIndex();
        const auto* gdForCarrier = gameState().getGameData() ? gameState().getGameData() : _screen.getGameData().get();

        auto isCarriedInOverride = [&](int unitIdx) -> bool {
            const auto& cu = units[unitIdx];
            const bool isNaval = gdForCarrier
                ? MovementSystem::isNavalUnit(*gdForCarrier, cu.type)
                : (cu.type >= static_cast<uint8_t>(Colonize::UnitType::Caravel) &&
                   cu.type <= static_cast<uint8_t>(Colonize::UnitType::ManOWar));
            if (isNaval || cu.type == static_cast<uint8_t>(Colonize::UnitType::WagonTrain) ||
                cu.order == UnitActionSystem::kOrderFortify ||
                cu.order == UnitActionSystem::kOrderFortified) {
                return false;
            }
            const bool inColony = (gameState().getColonyAt(cu.x, cu.y) != nullptr);
            if (inColony && cu.order != UnitActionSystem::kOrderSentry) {
                return false;
            }
            const bool cuIsRef = UnitActionSystem::isREFUnit(gameState(), cu);
            const int count = static_cast<int>(units.size());
            if (cu.transportChain.prevUnitIdx >= 0 || cu.transportChain.nextUnitIdx >= 0) {
                std::vector<uint8_t> visited(count, 0);
                std::vector<int> stack{unitIdx};
                visited[unitIdx] = 1;
                while (!stack.empty()) {
                    const int cur = stack.back();
                    stack.pop_back();
                    const int16_t neighbors[2] = {
                        units[cur].transportChain.prevUnitIdx,
                        units[cur].transportChain.nextUnitIdx
                    };
                    for (int16_t n : neighbors) {
                        if (n < 0 || n >= count || visited[n]) continue;
                        visited[n] = 1;
                        const auto& nu = units[n];
                        if (nu.type == 0xFF || nu.isInEuropeOrTransit() ||
                            nu.owner != cu.owner ||
                            nu.x != cu.x || nu.y != cu.y ||
                            UnitActionSystem::isREFUnit(gameState(), nu) != cuIsRef) {
                            continue;
                        }
                        const bool nNaval = gdForCarrier
                            ? MovementSystem::isNavalUnit(*gdForCarrier, nu.type)
                            : (nu.type >= static_cast<uint8_t>(Colonize::UnitType::Caravel) &&
                               nu.type <= static_cast<uint8_t>(Colonize::UnitType::ManOWar));
                        if (nNaval) {
                            return true;
                        }
                        if (nu.type != static_cast<uint8_t>(Colonize::UnitType::WagonTrain)) {
                            stack.push_back(n);
                        }
                    }
                }
            }
            if (MovementSystem::isWaterTile(gameState(), cu.x, cu.y)) {
                for (int j = 0; j < count; ++j) {
                    const auto& ship = units[j];
                    if (ship.type == 0xFF || ship.owner != cu.owner ||
                        ship.isInEuropeOrTransit() ||
                        UnitActionSystem::isREFUnit(gameState(), ship) != cuIsRef) {
                        continue;
                    }
                    const bool sNaval = gdForCarrier
                        ? MovementSystem::isNavalUnit(*gdForCarrier, ship.type)
                        : (ship.type >= static_cast<uint8_t>(Colonize::UnitType::Caravel) &&
                           ship.type <= static_cast<uint8_t>(Colonize::UnitType::ManOWar));
                    if (sNaval && ship.x == cu.x && ship.y == cu.y) {
                        return true;
                    }
                }
            }
            return false;
        };

        for (int i = 0; i < static_cast<int>(units.size()); ++i) {
            const auto& u = units[i];
            if (u.type == 0xFF || u.isInEuropeOrTransit() || u.x >= gameState().getMapWidth() || u.y >= gameState().getMapHeight()) {
                continue;
            }
            if (i == _animatingUnitIdx) {
                continue; // Rendered separately below at animated float tile coordinates
            }
            if (u.x < startTileX || u.x >= endTileX || u.y < startTileY || u.y >= endTileY) {
                continue;
            }

            // Units carried inside transports are not rendered as standalone map pieces, unless active
            if (i != activeUnitIdx) {
                if (_unitRenderOverride) {
                    if (isCarriedInOverride(i)) {
                        continue;
                    }
                } else if (gdForCarrier) {
                    if (MovementSystem::getCarrierUnitIndex(gameState(), *gdForCarrier, i) >= 0) {
                        continue;
                    }
                } else {
                    if (MovementSystem::getCarrierUnitIndex(gameState(), i) >= 0) {
                        continue;
                    }
                }
            }

            const int humanNation = gameState().getHumanPlayerIndex();
            if (!_showHiddenTerrain && humanNation >= 0 && u.owner != humanNation &&
                !FogOfWarSystem::isTileVisible(gameState(), humanNation, u.x, u.y)) {
                continue;
            }

            const int tileIdx = u.y * gameState().getMapWidth() + u.x;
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
    }

    const auto& units = _unitRenderOverride ? *_unitRenderOverride : gameState().getUnits();
    const bool blinkVisible = isSelectionBlinkVisible();

    auto getScreenX = [&](float tileCoord) {
        return viewportRect.x + static_cast<int>(std::lround((tileCoord - scrollX) * nativeTileSize * scaleX));
    };
    auto getScreenY = [&](float tileCoord) {
        return viewportRect.y + static_cast<int>(std::lround((tileCoord - scrollY) * nativeTileSize * scaleY));
    };

    const float zoomFactor = nativeTileSize / 16.0f;
    const int humanNation = gameState().getHumanPlayerIndex();
    const auto* gd = gameState().getGameData() ? gameState().getGameData() : _screen.getGameData().get();

    for (const auto& [tileIdx, group] : _tileGroups) {
        if (group.topUnitIdx < 0) continue;

        if (pass == UnitRenderPass::InactiveOnly && group.hasActiveUnit) {
            continue;
        }
        if (pass == UnitRenderPass::ActiveOnly && !group.hasActiveUnit) {
            continue;
        }

        const bool hasColony = (_colonyTileIndices.find(tileIdx) != _colonyTileIndices.end());
        // Units in colonies are garrisoned and represented by the colony icon, unless active
        if (hasColony && !group.hasActiveUnit) {
            continue;
        }

        const int tileX = tileIdx % gameState().getMapWidth();
        const int tileY = tileIdx / gameState().getMapWidth();

        const int screenX0 = getScreenX(static_cast<float>(tileX));
        const int screenY0 = getScreenY(static_cast<float>(tileY));
        const int screenX1 = getScreenX(static_cast<float>(tileX + 1));
        const int screenY1 = getScreenY(static_cast<float>(tileY + 1));
        const int cellW = screenX1 - screenX0;
        const int cellH = screenY1 - screenY0;

        // Active unit blinks on and off. When a unit is active, no other units are drawn on the tile.
        if (group.hasActiveUnit && !blinkVisible) {
            continue;
        }

        const auto& unit = units[group.topUnitIdx];
        const SDL_Color nationColor = getUnitNationColor(unit);

        // Highly zoomed out: render simple nation-colored dot
        if (nativeTileSize < 7.5f) {
            SDL_Rect r{screenX0, screenY0, cellW, cellH};
            drawFilledRect(renderer, nationColor, r);
            continue;
        }

        _unitRenderer.render(renderer, *icons, tinyFont,
                             unit, screenX0, screenY0, zoomFactor, scaleX, scaleY,
                             group.unitCount > 1, assetManager.getDefaultPalette().get(),
                             gd, humanNation);
    }

    // Render smooth animating unit at floating interpolated tile coordinates
    if (pass != UnitRenderPass::InactiveOnly &&
        (_hasAnimatingSnapshot ||
         (_animatingUnitIdx >= 0 && _animatingUnitIdx < static_cast<int>(units.size())))) {
        const auto& animUnit = _hasAnimatingSnapshot ? _animatingUnitSnapshot : units[_animatingUnitIdx];
        if (animUnit.type != 0xFF) {
            const int screenX0 = getScreenX(_animatingUnitTileX);
            const int screenY0 = getScreenY(_animatingUnitTileY);
            const int screenX1 = getScreenX(_animatingUnitTileX + 1.0f);
            const int screenY1 = getScreenY(_animatingUnitTileY + 1.0f);
            const int cellW = screenX1 - screenX0;
            const int cellH = screenY1 - screenY0;

            if (nativeTileSize < 7.5f) {
                const SDL_Color nationColor = getUnitNationColor(animUnit);
                SDL_Rect r{screenX0, screenY0, cellW, cellH};
                drawFilledRect(renderer, nationColor, r);
            } else {
                _unitRenderer.render(renderer, *icons, tinyFont,
                                     animUnit, screenX0, screenY0, zoomFactor, scaleX, scaleY,
                                     false, assetManager.getDefaultPalette().get(),
                                     gd, humanNation);
            }
        }
    }
}

int MapViewportWidget::getUnitShadowOffsetX(float zoomFactor, float scaleX) const {
    return EntityRenderer::getUnitShadowOffsetX(zoomFactor, scaleX);
}

SDL_Point MapViewportWidget::getUnitBadgeNativeOffset(const Colonize::UnitData& unit, int spriteW) const {
    return EntityRenderer::getUnitBadgeNativeOffset(unit, spriteW);
}

void MapViewportWidget::render(SDL_Renderer* renderer) {
    if (!renderer) {
        renderer = _screen.getRenderer();
    }
    if (!renderer) {
        return;
    }
    AssetManager* assetManager = _screen.getAssetManager();
    if (!assetManager) {
        return;
    }
    renderImpl(renderer, *assetManager, _screen.getFontManager().get());
}

void MapViewportWidget::render(SDL_Renderer* renderer, AssetManager& assetManager, FontManager* fontManager) {
    renderImpl(renderer, assetManager, fontManager);
}

void MapViewportWidget::renderImpl(SDL_Renderer* renderer, AssetManager& assetManager, FontManager* fontManager) {
    if (_mapDirty || !_masterMapTexture ||
        _masterMapWidth != gameState().getMapWidth() ||
        _masterMapHeight != gameState().getMapHeight()) {
        buildMasterMapTexture(renderer, assetManager);
    }

    if (!_masterMapTexture) {
        return;
    }

    syncCameraViewportMetrics(renderer);
    int screenWidth = 320;
    int screenHeight = 200;
    if (_screen.getScreenManager() != nullptr || _screen.getRenderer() != nullptr) {
        _screen.getScreenSize(renderer, screenWidth, screenHeight);
    } else {
        SDL_GetRendererOutputSize(renderer, &screenWidth, &screenHeight);
    }
    const SDL_Rect viewportRect = getViewportRect(screenWidth, screenHeight);
    const float scaleX = _camera.getMapScaleX();
    const float scaleY = _camera.getMapScaleY();
    const float nativeTileSize = getNativeTileSizeFloat();

#if SDL_VERSION_ATLEAST(2, 0, 12)
    if (const auto* cfg = _screen.getClientConfig()) {
        const SDL_ScaleMode mode = (cfg->getScalingFilterMode() == ScalingFilterMode::Linear)
            ? SDL_ScaleModeLinear
            : SDL_ScaleModeNearest;
        // Repeating this call every frame crashes inside Mesa's
        // GL_SetTextureScaleMode on SDL_TEXTUREACCESS_TARGET textures (observed
        // on AMD/Mesa 26.x). Only re-apply when the mode has changed.
        if (static_cast<int>(mode) != _lastScaleMode) {
            SDL_SetTextureScaleMode(_masterMapTexture, mode);
            _lastScaleMode = static_cast<int>(mode);
        }
    }
#endif

    _camera.clampScrollFloat(getEffectiveZoom(), gameState().getMapWidth(), gameState().getMapHeight());
    const float visibleTilesW = getVisibleTilesW();
    const float visibleTilesH = getVisibleTilesH();

    const float scrollX = _camera.getScrollTileX();
    const float scrollY = _camera.getScrollTileY();

    const int visibleMinX = std::max(0, static_cast<int>(std::floor(scrollX)));
    const int visibleMinY = std::max(0, static_cast<int>(std::floor(scrollY)));
    const int visibleMaxX = std::min<int>(gameState().getMapWidth(), static_cast<int>(std::ceil(scrollX + visibleTilesW)));
    const int visibleMaxY = std::min<int>(gameState().getMapHeight(), static_cast<int>(std::ceil(scrollY + visibleTilesH)));
    refreshVisibleCyclingTiles(renderer, assetManager, visibleMinX, visibleMinY, visibleMaxX, visibleMaxY);

    SDL_Rect srcRect{
        static_cast<int>(std::floor(scrollX * 16.0f)),
        static_cast<int>(std::floor(scrollY * 16.0f)),
        static_cast<int>(std::ceil(visibleTilesW * 16.0f)),
        static_cast<int>(std::ceil(visibleTilesH * 16.0f))
    };

    if (srcRect.x < 0) srcRect.x = 0;
    if (srcRect.y < 0) srcRect.y = 0;
    if (srcRect.x + srcRect.w > gameState().getMapWidth() * 16) {
        srcRect.w = (gameState().getMapWidth() * 16) - srcRect.x;
    }
    if (srcRect.y + srcRect.h > gameState().getMapHeight() * 16) {
        srcRect.h = (gameState().getMapHeight() * 16) - srcRect.y;
    }

    SDL_Color blackColor = _screen.getColor(PaletteIndex::Black);
    if (const auto pal = assetManager.getDefaultPalette()) {
        const auto c = pal->getColor(PaletteIndex::Black);
        blackColor = SDL_Color{c.r, c.g, c.b, 255};
    }
    drawFilledRect(renderer, blackColor, viewportRect);
    SDL_RenderSetClipRect(renderer, &viewportRect);

    const SDL_Rect dstMapRect{
        viewportRect.x,
        viewportRect.y,
        std::max(1, static_cast<int>(std::lround((static_cast<float>(srcRect.w) / 16.0f) * nativeTileSize * scaleX))),
        std::max(1, static_cast<int>(std::lround((static_cast<float>(srcRect.h) / 16.0f) * nativeTileSize * scaleY)))
    };
    SDL_RenderCopy(renderer, _masterMapTexture, &srcRect, &dstMapRect);

    // Draw dynamic colony labels (population count + colony name)
    renderColonyLabels(renderer, fontManager, viewportRect, scaleX, scaleY);

    // Draw all units (inactive and active flashing units) above colony labels
    renderUnits(renderer, assetManager, fontManager, viewportRect, scaleX, scaleY, UnitRenderPass::All);

    // Draw selection frame on top
    const int startTileX = std::max(0, static_cast<int>(std::floor(scrollX)));
    const int startTileY = std::max(0, static_cast<int>(std::floor(scrollY)));
    const int endTileX = std::min<int>(gameState().getMapWidth(), static_cast<int>(std::ceil(scrollX + visibleTilesW)) + 1);
    const int endTileY = std::min<int>(gameState().getMapHeight(), static_cast<int>(std::ceil(scrollY + visibleTilesH)) + 1);

    const int activeUnitIdx = gameState().getActiveUnitIndex();
    const auto* activeUnit = gameState().getUnit(activeUnitIdx);
    const bool unitSelected = (activeUnit != nullptr && activeUnit->type != 0xFF &&
                               gameState().getHeader().viewMode == 0);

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
        SDL_Color selectionColor = _screen.getColor(PaletteIndex::White);
        if (const auto pal = assetManager.getDefaultPalette()) {
            const auto c = pal->getColor(PaletteIndex::White);
            selectionColor = SDL_Color{c.r, c.g, c.b, 255};
        }
        const int thickness = std::max(1, static_cast<int>(std::lround(std::min(scaleX, scaleY))));
        drawStrokedRect(renderer, selectionColor, thickness, selectionRect);
    }

    // Restore clip rect
    SDL_RenderSetClipRect(renderer, nullptr);
}

void MapViewportWidget::changeZoomLevel(int newZoomLevel, int anchorScreenX, int anchorScreenY) {
    const int clampedZoomLevel = std::clamp(newZoomLevel, 0, 3);
    const float prevZoom = getEffectiveZoom();
    if (clampedZoomLevel == gameState().getZoomLevel() &&
        std::abs(prevZoom - static_cast<float>(clampedZoomLevel)) < 0.001f) {
        return;
    }

    syncCameraViewportMetrics();
    int screenWidth = 320;
    int screenHeight = 200;
    if (_screen.getScreenManager() != nullptr || _screen.getRenderer() != nullptr) {
        _screen.getScreenSize(screenWidth, screenHeight);
    } else if (SDL_Window* window = getFocusedWindow()) {
        SDL_GetWindowSize(window, &screenWidth, &screenHeight);
    }

    _currentZoom = static_cast<float>(clampedZoomLevel);
    _targetZoom = _currentZoom;
    _lastSyncedDiscreteZoom = clampedZoomLevel;
    _camera.changeZoomLevelFloat(prevZoom, _currentZoom,
                                 anchorScreenX, anchorScreenY, screenWidth, screenHeight,
                                 gameState().getMapWidth(), gameState().getMapHeight());
    gameState().setZoomLevel(clampedZoomLevel);
    syncViewportState();
}

void MapViewportWidget::centerOnTile(int tileX, int tileY) {
    syncCameraViewportMetrics();
    _camera.centerOnTileFloat(tileX, tileY, getEffectiveZoom(), gameState().getMapWidth(), gameState().getMapHeight());
    syncViewportState();
}

void MapViewportWidget::centerOnSelectedTile() {
    syncCameraViewportMetrics();
    _camera.centerOnSelectedTileFloat(getEffectiveZoom(), gameState().getMapWidth(), gameState().getMapHeight());
    syncViewportState();
}

SDL_Rect MapViewportWidget::getViewportRect(int screenWidth, int screenHeight) const {
    syncCameraViewportMetrics();
    return _camera.getViewportRect(screenWidth, screenHeight);
}

void MapViewportWidget::syncCameraViewportMetrics(SDL_Renderer* renderer) const {
    int screenW = 320;
    int screenH = 200;
    float uiScaleX = 0.0f;
    float uiScaleY = 0.0f;
    if (_screen.getScreenManager() != nullptr) {
        _screen.getScreenSize(renderer, screenW, screenH);
        uiScaleX = _screen.getScaleX();
        uiScaleY = _screen.getScaleY();
    } else if (renderer) {
        SDL_GetRendererOutputSize(renderer, &screenW, &screenH);
    } else if (_screen.getRenderer()) {
        _screen.getScreenSize(screenW, screenH);
    } else if (SDL_Window* window = getFocusedWindow()) {
        SDL_GetWindowSize(window, &screenW, &screenH);
    }
    const_cast<MapCameraController&>(_camera).setViewportMetrics(screenW, screenH, uiScaleX, uiScaleY);
}

float MapViewportWidget::getEffectiveZoom() const {
    if (!_gameState) {
        return _currentZoom;
    }
    const int discreteZoom = std::clamp(gameState().getZoomLevel(), 0, 3);
    const auto* cfg = _screen.getClientConfig();
    if (!cfg || !cfg->isSmoothMouseWheelZoomEnabled()) {
        _lastSyncedDiscreteZoom = discreteZoom;
        _currentZoom = static_cast<float>(discreteZoom);
        _targetZoom = _currentZoom;
        return _currentZoom;
    }
    if (_lastSyncedDiscreteZoom != discreteZoom) {
        _lastSyncedDiscreteZoom = discreteZoom;
        _currentZoom = static_cast<float>(discreteZoom);
        _targetZoom = _currentZoom;
    }
    return _currentZoom;
}

float MapViewportWidget::getNativeTileSizeFloat() const {
    return _camera.getNativeTileSizeFloat(getEffectiveZoom());
}

float MapViewportWidget::getVisibleTilesW() const {
    syncCameraViewportMetrics();
    return _camera.getVisibleTilesWFloat(getEffectiveZoom());
}

float MapViewportWidget::getVisibleTilesH() const {
    syncCameraViewportMetrics();
    return _camera.getVisibleTilesHFloat(getEffectiveZoom());
}

int MapViewportWidget::getNativeTileSize() const {
    return _camera.getNativeTileSize(gameState().getZoomLevel());
}

void MapViewportWidget::clampScroll() {
    syncCameraViewportMetrics();
    _camera.clampScrollFloat(getEffectiveZoom(), gameState().getMapWidth(), gameState().getMapHeight());
}

void MapViewportWidget::syncViewportState() {
    const float halfVisibleTilesX = getVisibleTilesW() * 0.5f;
    const float halfVisibleTilesY = getVisibleTilesH() * 0.5f;
    const int maxX = std::max(0, static_cast<int>(gameState().getMapWidth()) - 1);
    const int maxY = std::max(0, static_cast<int>(gameState().getMapHeight()) - 1);
    const int centerTileX = std::clamp(static_cast<int>(std::round(_camera.getScrollTileX() + halfVisibleTilesX)), 0, maxX);
    const int centerTileY = std::clamp(static_cast<int>(std::round(_camera.getScrollTileY() + halfVisibleTilesY)), 0, maxY);
    gameState().setViewport(static_cast<uint16_t>(centerTileX), static_cast<uint16_t>(centerTileY));
    gameState().setActiveUnitMapPosition(static_cast<uint16_t>(_camera.getSelectedTileX()), static_cast<uint16_t>(_camera.getSelectedTileY()));
}

bool MapViewportWidget::screenPointToMapTile(int screenX, int screenY, int& tileX, int& tileY) const {
    syncCameraViewportMetrics();
    int windowWidth = 320;
    int windowHeight = 200;
    if (_screen.getScreenManager() != nullptr || _screen.getRenderer() != nullptr) {
        _screen.getScreenSize(windowWidth, windowHeight);
    } else if (SDL_Window* window = getFocusedWindow()) {
        SDL_GetWindowSize(window, &windowWidth, &windowHeight);
    }
    return _camera.screenPointToMapTileFloat(screenX, screenY, tileX, tileY,
                                             getEffectiveZoom(), windowWidth, windowHeight,
                                             gameState().getMapWidth(), gameState().getMapHeight());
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
    return TerrainBlender::getBaseTerrainType(terrainByte, tileY, gameState().getMapHeight());
}

int MapViewportWidget::getAssignedLandTileIndex(uint8_t terrainByte, int tileY) const {
    return TerrainBlender::getAssignedLandTileIndex(terrainByte, tileY, gameState().getMapHeight());
}

int MapViewportWidget::getNeighborBlendTerrainType(int fromTileX, int fromTileY, int neighborTileX, int neighborTileY, int centerType) const {
    return TerrainBlender::getNeighborBlendTerrainType(gameState(), fromTileX, fromTileY, neighborTileX, neighborTileY, centerType);
}

uint8_t MapViewportWidget::getTerrainByte(int tileX, int tileY) const {
    if (tileX < 0 || tileX >= gameState().getMapWidth() || tileY < 0 || tileY >= gameState().getMapHeight()) {
        return 0xFF;
    }
    return gameState().getTile(0, tileX, tileY).full;
}

uint8_t MapViewportWidget::getLayer1Byte(int tileX, int tileY) const {
    if (tileX < 0 || tileX >= gameState().getMapWidth() || tileY < 0 || tileY >= gameState().getMapHeight()) {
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
    return TileRenderer::getTerrainTileIndex(terrainByte, tileY, gameState().getMapHeight());
}

bool MapViewportWidget::hasFeatureAt(int tileX, int tileY, uint8_t featureMask) const {
    return TileRenderer::hasFeatureAt(gameState(), tileX, tileY, featureMask);
}

std::vector<int> MapViewportWidget::getPhysSpriteIndices(int tileX, int tileY) const {
    return TileRenderer::getPhysSpriteIndices(gameState(), tileX, tileY);
}

int MapViewportWidget::getImprovementSpriteIndex(int tileX, int tileY) const {
    return TileRenderer::getImprovementSpriteIndex(gameState(), tileX, tileY);
}

int MapViewportWidget::getResourceSpriteIndex(int tileX, int tileY) const {
    return TileRenderer::getResourceSpriteIndex(gameState(), tileX, tileY);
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

void MapViewportWidget::renderFogOfWarBlendingToMaster(SDL_Renderer* renderer, AssetManager& assetManager,
                                                       int tileX, int tileY, uint8_t playerMask) {
    _terrainBlender.renderFogOfWarBlendingToMaster(renderer, assetManager, gameState(), tileX, tileY,
                                                   playerMask, _physSpriteData.get(), _terrainSpriteData.get());
}

} // namespace Viceroy