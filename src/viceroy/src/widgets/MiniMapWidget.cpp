#include "MiniMapWidget.h"
#include "Screen.h"
#include "MapViewportWidget.h"
#include "colonize/Map.h"
#include "rendering/EntityRenderer.h"
#include "rendering/RenderUtils.h"
#include "rendering/TileRenderer.h"
#include "game/FogOfWarSystem.h"
#include "game/NativeSystem.h"

#include <algorithm>
#include <cmath>

namespace Viceroy {

namespace {

// Helper to convert SDL_Color to 32-bit RGBA integer
inline uint32_t colorToRgba32(const SDL_Color& color) {
    return static_cast<uint32_t>(color.r) |
          (static_cast<uint32_t>(color.g) << 8) |
          (static_cast<uint32_t>(color.b) << 16) |
          (static_cast<uint32_t>(color.a) << 24);
}

SDL_Rect computeMiniMapInteriorRect(int outerScreenX, int outerScreenY, float scaleX, float scaleY, int& outBorderThick) {
    const int outerW = std::max(1, static_cast<int>(std::lround(MiniMapWidget::kVirtualWidth * scaleX)));
    const int outerH = std::max(1, static_cast<int>(std::lround(MiniMapWidget::kVirtualHeight * scaleY)));
    outBorderThick = std::max(1, static_cast<int>(std::lround(std::min(scaleX, scaleY))));
    return SDL_Rect{
        outerScreenX + outBorderThick,
        outerScreenY + outBorderThick,
        std::max(1, outerW - 2 * outBorderThick),
        std::max(1, outerH - 2 * outBorderThick)
    };
}

} // namespace

MiniMapWidget& MiniMapWidget::getDefaultMiniMap() {
    static MiniMapWidget sDefaultMiniMap(Screen::getDefaultScreen(), MapViewportWidget::getDefaultViewport());
    return sDefaultMiniMap;
}

MiniMapWidget::MiniMapWidget(Screen& screen, MapViewportWidget& viewport)
    : _screen(screen),
      _viewport(viewport),
      _pixelBuffer(kInteriorWidth * kInteriorHeight, 0xFF000000) {
}

MiniMapWidget::MiniMapWidget()
    : MiniMapWidget(Screen::getDefaultScreen(), MapViewportWidget::getDefaultViewport()) {
}

MiniMapWidget::~MiniMapWidget() {
    if (_texture) {
        SDL_DestroyTexture(_texture);
        _texture = nullptr;
    }
}

void MiniMapWidget::bindGameState(GameState& gameState) {
    _gameState = &gameState;
    _miniScrollX = 0;
    _miniScrollY = 0;
    _isDragging = false;
    markDirty();
}

SDL_Color MiniMapWidget::getCellColor(int tileX, int tileY) const {
    if (!_gameState) {
        return _screen.getColor(PaletteIndex::Black);
    }

    const int mapWidth = _gameState->getMapWidth();
    const int mapHeight = _gameState->getMapHeight();

    if (tileX < 0 || tileX >= mapWidth || tileY < 0 || tileY >= mapHeight) {
        return _screen.getColor(PaletteIndex::Black);
    }

    // 1. Base terrain byte from GameState layer 0
    const uint8_t terrainByte = _gameState->getTile(0, tileX, tileY).full;

    // 2. Arctic check (map borders or Sea=0x18 with type 0)
    if (TileRenderer::isArcticTile(terrainByte, tileY, mapHeight)) {
        return _screen.getColor(PaletteIndex::MiniMapArctic);
    }

    // 3. Water check
    const bool isWater = (terrainByte & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isWater) {
        const int seaType = terrainByte & Colonize::TerrainFeature::TerrainTypeMask;
        if (seaType == 2) {
            return _screen.getColor(PaletteIndex::MiniMapSeaLane);
        }
        return _screen.getColor(PaletteIndex::MiniMapOcean);
    }

    // 4. Land features
    const bool hasMajorRiver = (terrainByte & Colonize::TerrainFeature::MajorRiver) == Colonize::TerrainFeature::MajorRiver;
    const bool hasRiver = (terrainByte & Colonize::TerrainFeature::River) != 0;
    const bool hasMountain = (terrainByte & Colonize::TerrainFeature::Mountain) != 0 && !hasMajorRiver;
    const bool hasHills = (terrainByte & Colonize::TerrainFeature::Hills) != 0;
    const bool hasForest = (terrainByte & Colonize::TerrainFeature::LightForest) != 0 ||
                           (terrainByte & Colonize::TerrainFeature::HeavyForest) != 0;

    const int baseTile = terrainByte & Colonize::TerrainFeature::TerrainTypeMask;

    if (hasMountain) {
        return _screen.getColor(PaletteIndex::MiniMapMountain);
    }
    if (hasHills) {
        return _screen.getColor(PaletteIndex::MiniMapHills);
    }
    if (hasForest && baseTile != 1) { // Exclude desert cacti
        return _screen.getColor(PaletteIndex::MiniMapForest);
    }
    if (hasMajorRiver || hasRiver) {
        return _screen.getColor(PaletteIndex::MiniMapRiver);
    }

    // 5. Base land terrain type
    switch (baseTile) {
        case 0: return _screen.getColor(PaletteIndex::MiniMapTundra);
        case 1: return _screen.getColor(PaletteIndex::MiniMapDesert);
        case 2: return _screen.getColor(PaletteIndex::MiniMapPlains);
        case 3: return _screen.getColor(PaletteIndex::MiniMapPrairie);
        case 4: return _screen.getColor(PaletteIndex::MiniMapGrassland);
        case 5: return _screen.getColor(PaletteIndex::MiniMapSavannah);
        case 6: return _screen.getColor(PaletteIndex::MiniMapMarsh);
        case 7: return _screen.getColor(PaletteIndex::MiniMapSwamp);
        default: return _screen.getColor(PaletteIndex::MiniMapGrassland);
    }
}

void MiniMapWidget::updateTexture(SDL_Renderer* renderer) {
    if (!_texture) {
        _texture = SDL_CreateTexture(
            renderer,
            SDL_PIXELFORMAT_RGBA32,
            SDL_TEXTUREACCESS_STREAMING,
            kInteriorWidth,
            kInteriorHeight
        );
    }
    if (_texture) {
        SDL_UpdateTexture(_texture, nullptr, _pixelBuffer.data(), kInteriorWidth * sizeof(uint32_t));
    }
}

bool MiniMapWidget::handleEvent(const SDL_Event& event) {
    const float sx = _screen.getScaleX();
    const float sy = _screen.getScaleY();
    if (sx <= 0.0f || sy <= 0.0f) {
        return false;
    }
    const int outerScreenX = static_cast<int>(std::lround(kVirtualX * sx));
    const int outerScreenY = static_cast<int>(std::lround(kVirtualY * sy));
    return handleEventAt(event, outerScreenX, outerScreenY, sx, sy, _viewport);
}

bool MiniMapWidget::handleEvent(const SDL_Event& event, float scaleX, float scaleY, MapViewportWidget& viewport) {
    if (scaleX <= 0.0f || scaleY <= 0.0f) {
        return false;
    }
    const int outerScreenX = static_cast<int>(std::lround(kVirtualX * scaleX));
    const int outerScreenY = static_cast<int>(std::lround(kVirtualY * scaleY));
    return handleEventAt(event, outerScreenX, outerScreenY, scaleX, scaleY, viewport);
}

bool MiniMapWidget::handleEventAt(const SDL_Event& event, int outerScreenX, int outerScreenY,
                                  float scaleX, float scaleY, MapViewportWidget& viewport) {
    if (scaleX <= 0.0f || scaleY <= 0.0f) {
        return false;
    }

    int borderThick = 1;
    const SDL_Rect interiorRect = computeMiniMapInteriorRect(outerScreenX, outerScreenY, scaleX, scaleY, borderThick);

    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        const int mx = event.button.x;
        const int my = event.button.y;

        // Check if clicked inside mini-map interior bounds
        if (mx >= interiorRect.x && mx < (interiorRect.x + interiorRect.w) &&
            my >= interiorRect.y && my < (interiorRect.y + interiorRect.h)) {

            _isDragging = true;
            const int localX = std::clamp(
                static_cast<int>(std::floor((static_cast<double>(mx - interiorRect.x) * kInteriorWidth) / static_cast<double>(interiorRect.w))),
                0, kInteriorWidth - 1);
            const int localY = std::clamp(
                static_cast<int>(std::floor((static_cast<double>(my - interiorRect.y) * kInteriorHeight) / static_cast<double>(interiorRect.h))),
                0, kInteriorHeight - 1);
            const int clickedTileX = _miniScrollX + localX;
            const int clickedTileY = _miniScrollY + localY;
            if (_gameState &&
                (clickedTileX < 0 || clickedTileX >= _gameState->getMapWidth() ||
                 clickedTileY < 0 || clickedTileY >= _gameState->getMapHeight())) {
                _isDragging = false;
                return false;
            }

            viewport.centerOnTile(clickedTileX, clickedTileY);
            return true;
        }
        return false;
    }

    if (event.type == SDL_MOUSEMOTION) {
        if (_isDragging) {
            const int rawLocalX = static_cast<int>(std::floor(
                (static_cast<double>(event.motion.x - interiorRect.x) * kInteriorWidth) / static_cast<double>(interiorRect.w)));
            const int rawLocalY = static_cast<int>(std::floor(
                (static_cast<double>(event.motion.y - interiorRect.y) * kInteriorHeight) / static_cast<double>(interiorRect.h)));

            const int localX = std::clamp(rawLocalX, 0, kInteriorWidth - 1);
            const int localY = std::clamp(rawLocalY, 0, kInteriorHeight - 1);

            int clickedTileX = _miniScrollX + localX;
            int clickedTileY = _miniScrollY + localY;
            if (_gameState) {
                clickedTileX = std::clamp(clickedTileX, 0, std::max(0, static_cast<int>(_gameState->getMapWidth()) - 1));
                clickedTileY = std::clamp(clickedTileY, 0, std::max(0, static_cast<int>(_gameState->getMapHeight()) - 1));
            }

            viewport.centerOnTile(clickedTileX, clickedTileY);
            return true;
        }
        return false;
    }

    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
        if (_isDragging) {
            _isDragging = false;
            return true;
        }
        return false;
    }

    return false;
}

void MiniMapWidget::render(SDL_Renderer* renderer) {
    if (!renderer) {
        renderer = _screen.getRenderer();
    }
    if (!renderer) {
        return;
    }
    renderAt(renderer,
             static_cast<int>(std::lround(kVirtualX * _screen.getScaleX())),
             static_cast<int>(std::lround(kVirtualY * _screen.getScaleY())),
             _screen.getScaleX(), _screen.getScaleY(), _viewport);
}

void MiniMapWidget::render(SDL_Renderer* renderer, float scaleX, float scaleY, const MapViewportWidget& viewport) {
    if (scaleX <= 0.0f || scaleY <= 0.0f) {
        return;
    }
    const int outerScreenX = static_cast<int>(std::lround(kVirtualX * scaleX));
    const int outerScreenY = static_cast<int>(std::lround(kVirtualY * scaleY));
    renderAt(renderer, outerScreenX, outerScreenY, scaleX, scaleY, viewport);
}

void MiniMapWidget::renderAt(SDL_Renderer* renderer, int outerScreenX, int outerScreenY,
                             float scaleX, float scaleY, const MapViewportWidget& viewport) {
    if (!_gameState || !renderer || scaleX <= 0.0f || scaleY <= 0.0f) {
        return;
    }

    const int mapWidth = _gameState->getMapWidth();
    const int mapHeight = _gameState->getMapHeight();

    const float scrollX = viewport.getScrollTileX();
    const float scrollY = viewport.getScrollTileY();
    const float visibleW = viewport.getVisibleTilesW();
    const float visibleH = viewport.getVisibleTilesH();

    const float centerX = scrollX + visibleW / 2.0f;
    const float centerY = scrollY + visibleH / 2.0f;

    // 1. Calculate mini-map horizontal scroll position (supports arbitrary map width)
    if (mapWidth <= kInteriorWidth) {
        _miniScrollX = 0;
    } else if (mapWidth >= kInteriorWidth + 2) {
        // Hide 1-tile ocean borders on maps >= 58 columns wide (58 collapses to column 1)
        _miniScrollX = std::clamp(
            static_cast<int>(std::round(centerX - kInteriorWidth / 2.0f)),
            1,
            mapWidth - 1 - kInteriorWidth
        );
    } else {
        _miniScrollX = std::clamp(
            static_cast<int>(std::round(centerX - kInteriorWidth / 2.0f)),
            0,
            mapWidth - kInteriorWidth
        );
    }

    // 2. Calculate mini-map vertical scroll position (supports arbitrary map height)
    if (mapHeight <= kInteriorHeight) {
        _miniScrollY = 0;
    } else {
        _miniScrollY = std::clamp(
            static_cast<int>(std::round(centerY - kInteriorHeight / 2.0f)),
            0,
            mapHeight - kInteriorHeight
        );
    }

    // 3. Pre-map visible 56x39 window entity overlays on stack (zero heap alloc per frame)
    constexpr size_t kWindowCells = static_cast<size_t>(kInteriorWidth) * static_cast<size_t>(kInteriorHeight);
    std::array<int8_t, kWindowCells> colonyGrid;
    colonyGrid.fill(-1);
    for (const auto& col : _gameState->getColonies()) {
        if (col.name[0] != '\0' && col.x < mapWidth && col.y < mapHeight) {
            const int px = static_cast<int>(col.x) - _miniScrollX;
            const int py = static_cast<int>(col.y) - _miniScrollY;
            if (px >= 0 && px < kInteriorWidth && py >= 0 && py < kInteriorHeight) {
                colonyGrid[static_cast<size_t>(py * kInteriorWidth + px)] = static_cast<int8_t>(col.nation);
            }
        }
    }

    const int humanNation = _gameState->getHumanPlayerIndex();
    std::array<int8_t, kWindowCells> villageGrid;
    villageGrid.fill(-1);
    for (const auto& tr : _gameState->getTribes()) {
        if (tr.population > 0 && tr.x < mapWidth && tr.y < mapHeight) {
            const int px = static_cast<int>(tr.x) - _miniScrollX;
            const int py = static_cast<int>(tr.y) - _miniScrollY;
            if (px >= 0 && px < kInteriorWidth && py >= 0 && py < kInteriorHeight) {
                villageGrid[static_cast<size_t>(py * kInteriorWidth + px)] =
                    static_cast<int8_t>(NativeSystem::getNormalizedNation(tr.nation));
            }
        }
    }

    constexpr int8_t kForeignPrivateerMarker = -2;
    std::array<int8_t, kWindowCells> unitGrid;
    unitGrid.fill(-1);
    for (const auto& u : _gameState->getUnits()) {
        if (u.type != 0xFF && !u.isInEuropeOrTransit() && u.x < mapWidth && u.y < mapHeight) {
            const int px = static_cast<int>(u.x) - _miniScrollX;
            const int py = static_cast<int>(u.y) - _miniScrollY;
            if (px >= 0 && px < kInteriorWidth && py >= 0 && py < kInteriorHeight) {
                const bool isForeignPrivateer =
                    (u.type == static_cast<uint8_t>(Colonize::UnitType::Privateer)) &&
                    (humanNation < 0 || static_cast<int>(u.owner) != humanNation);
                unitGrid[static_cast<size_t>(py * kInteriorWidth + px)] =
                    isForeignPrivateer ? kForeignPrivateerMarker : static_cast<int8_t>(u.owner);
            }
        }
    }

    // Nation colors from NAMES.TXT:
    // 0=England (Red), 1=France (Blue), 2=Spain (Yellow), 3=Netherlands (Orange)
    const SDL_Color nationColors[4] = {
        _screen.getColor(PaletteIndex::NationEngland),     // England (Palette index 12)
        _screen.getColor(PaletteIndex::NationFrance),      // France (Palette index 9)
        _screen.getColor(PaletteIndex::NationSpain),       // Spain (Palette index 14)
        _screen.getColor(PaletteIndex::NationNetherlands)  // Netherlands (Palette index 13)
    };

    const SDL_Color blackCol = _screen.getColor(PaletteIndex::Black);
    const SDL_Color privateerCol = _screen.getColor(PaletteIndex::BrownSelection);

    // 4. Populate pixel buffer for the 56x39 visible mini-map window
    for (int py = 0; py < kInteriorHeight; ++py) {
        const int tileY = _miniScrollY + py;
        for (int px = 0; px < kInteriorWidth; ++px) {
            const int tileX = _miniScrollX + px;

            SDL_Color color;
            if (tileX >= 0 && tileX < mapWidth && tileY >= 0 && tileY < mapHeight) {
                const bool isVisible = viewport.isShowingHiddenTerrain() ||
                                       (humanNation < 0) ||
                                       FogOfWarSystem::isTileVisible(*_gameState, humanNation, tileX, tileY);

                if (!isVisible) {
                    color = blackCol;
                } else {
                    const size_t winIdx = static_cast<size_t>(py * kInteriorWidth + px);

                    // Priority 1: European Colonies
                    if (colonyGrid[winIdx] >= 0) {
                        const int nation = colonyGrid[winIdx] & 0x03;
                        color = nationColors[nation];
                    }
                    // Priority 2: Indian Villages (tribal colors)
                    else if (villageGrid[winIdx] >= 0) {
                        const uint8_t tribeColorIdx = EntityRenderer::resolveTribeColorIndex(
                            villageGrid[winIdx], _gameState->getGameData());
                        color = _screen.getColor(tribeColorIdx);
                    }
                    // Priority 3: Active / Standing Units
                    else if (unitGrid[winIdx] != -1) {
                        if (unitGrid[winIdx] == kForeignPrivateerMarker) {
                            color = privateerCol;
                        } else if (unitGrid[winIdx] >= 4) {
                            const uint8_t tribeColorIdx = EntityRenderer::resolveTribeColorIndex(
                                (unitGrid[winIdx] - 4) & 0x07, _gameState->getGameData());
                            color = _screen.getColor(tribeColorIdx);
                        } else {
                            const int nation = unitGrid[winIdx] & 0x03;
                            color = nationColors[nation];
                        }
                    }
                    // Priority 4: Base Terrain & Features
                    else {
                        color = getCellColor(tileX, tileY);
                    }
                }
            } else {
                color = blackCol;
            }

            _pixelBuffer[py * kInteriorWidth + px] = colorToRgba32(color);
        }
    }

    // 5. Update streaming texture with latest pixels
    updateTexture(renderer);

    // 6. Destination rectangles for scaled rendering relative to (outerScreenX, outerScreenY)
    const SDL_Rect dstOuterRect{
        outerScreenX,
        outerScreenY,
        std::max(1, static_cast<int>(std::lround(kVirtualWidth * scaleX))),
        std::max(1, static_cast<int>(std::lround(kVirtualHeight * scaleY)))
    };

    int borderThick = 1;
    const SDL_Rect dstInteriorRect = computeMiniMapInteriorRect(outerScreenX, outerScreenY, scaleX, scaleY, borderThick);

    // 7. Render mini-map interior texture
    if (_texture) {
        SDL_RenderCopy(renderer, _texture, nullptr, &dstInteriorRect);
    }

    // 8. Render 1px solid border colored #aa5500 (Palette index 6)
    drawStrokedRect(renderer, _screen.getColor(PaletteIndex::MiniMapBorder), borderThick, dstOuterRect);

    // 9. Render 1px white viewport indicator rectangle matching current zoom level
    // Clip drawing strictly to the mini-map interior window
    SDL_RenderSetClipRect(renderer, &dstInteriorRect);

    const float cellScaleX = static_cast<float>(dstInteriorRect.w) / static_cast<float>(kInteriorWidth);
    const float cellScaleY = static_cast<float>(dstInteriorRect.h) / static_cast<float>(kInteriorHeight);

    const SDL_Rect vpIndicatorRect{
        dstInteriorRect.x + static_cast<int>(std::lround((scrollX - static_cast<float>(_miniScrollX)) * cellScaleX)),
        dstInteriorRect.y + static_cast<int>(std::lround((scrollY - static_cast<float>(_miniScrollY)) * cellScaleY)),
        std::max(1, static_cast<int>(std::lround(visibleW * cellScaleX))),
        std::max(1, static_cast<int>(std::lround(visibleH * cellScaleY)))
    };

    drawStrokedRect(renderer, _screen.getColor(PaletteIndex::MiniMapViewport), borderThick, vpIndicatorRect);

    // Reset clip rect
    SDL_RenderSetClipRect(renderer, nullptr);
}

} // namespace Viceroy

