#include "MiniMapWidget.h"
#include "MapViewportWidget.h"
#include "colonize/Map.h"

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

} // namespace

MiniMapWidget::MiniMapWidget()
    : _pixelBuffer(kInteriorWidth * kInteriorHeight, 0xFF000000) {
}

MiniMapWidget::~MiniMapWidget() {
    if (_texture) {
        SDL_DestroyTexture(_texture);
        _texture = nullptr;
    }
}

MiniMapWidget::MiniMapWidget(MiniMapWidget&& other) noexcept
    : _gameState(other._gameState),
      _texture(other._texture),
      _dirty(other._dirty),
      _miniScrollX(other._miniScrollX),
      _miniScrollY(other._miniScrollY),
      _pixelBuffer(std::move(other._pixelBuffer)) {
    other._texture = nullptr;
    other._gameState = nullptr;
}

MiniMapWidget& MiniMapWidget::operator=(MiniMapWidget&& other) noexcept {
    if (this != &other) {
        if (_texture) {
            SDL_DestroyTexture(_texture);
        }
        _gameState = other._gameState;
        _texture = other._texture;
        _dirty = other._dirty;
        _miniScrollX = other._miniScrollX;
        _miniScrollY = other._miniScrollY;
        _pixelBuffer = std::move(other._pixelBuffer);

        other._texture = nullptr;
        other._gameState = nullptr;
    }
    return *this;
}

void MiniMapWidget::bindGameState(GameState& gameState) {
    _gameState = &gameState;
    markDirty();
}

SDL_Color MiniMapWidget::getCellColor(int tileX, int tileY) const {
    if (!_gameState) {
        return SDL_Color{0, 0, 0, 255};
    }

    const int mapWidth = Colonize::MAP_WIDTH;
    const int mapHeight = Colonize::MAP_HEIGHT;

    if (tileX < 0 || tileX >= mapWidth || tileY < 0 || tileY >= mapHeight) {
        return SDL_Color{0, 0, 0, 255};
    }

    // 1. Arctic row check (always pale white/ice on rows 0 and mapHeight - 1)
    if (tileY == 0 || tileY == mapHeight - 1) {
        return SDL_Color{234, 234, 234, 255}; // Palette index 18
    }

    // 2. Base terrain byte from GameState layer 0
    const uint8_t terrainByte = _gameState->getTile(0, tileX, tileY).full;

    // 3. Water check
    const bool isWater = (terrainByte & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isWater) {
        const int seaType = terrainByte & Colonize::TerrainFeature::TerrainTypeMask;
        if (seaType == 2) {
            return SDL_Color{40, 56, 145, 255}; // Sea Lane Blue (Palette index 59)
        }
        return SDL_Color{52, 72, 157, 255}; // Ocean Deep Blue (Palette index 58)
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
        return SDL_Color{170, 145, 109, 255}; // Mountain Brown/Gray (Palette index 90)
    }
    if (hasHills) {
        return SDL_Color{153, 129, 93, 255}; // Hill Tan (Palette index 91)
    }
    if (hasForest && baseTile != 1) { // Exclude desert cacti
        return SDL_Color{4, 93, 4, 255}; // Forest Dark Green (Palette index 71)
    }
    if (hasMajorRiver || hasRiver) {
        return SDL_Color{76, 101, 174, 255}; // River Blue (Palette index 56)
    }

    // 5. Base land terrain type
    switch (baseTile) {
        case 0: return SDL_Color{210, 210, 210, 255}; // Tundra Pale Gray (Palette index 21)
        case 1: return SDL_Color{194, 174, 133, 255}; // Desert Sand (Palette index 111)
        case 2: return SDL_Color{153, 157, 64, 255};  // Plains Olive Earth (Palette index 74)
        case 3: return SDL_Color{186, 186, 64, 255};  // Prairie Yellow-Green (Palette index 72)
        case 4: return SDL_Color{28, 109, 16, 255};   // Grassland Rich Green (Palette index 70)
        case 5: return SDL_Color{52, 129, 32, 255};   // Savannah Medium Green (Palette index 69)
        case 6: return SDL_Color{80, 89, 48, 255};    // Marsh Murky Green (Palette index 79)
        case 7: return SDL_Color{28, 109, 16, 255};   // Swamp Murky Dark Green (Palette index 70)
        default: return SDL_Color{28, 109, 16, 255};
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

bool MiniMapWidget::handleEvent(const SDL_Event& event, float scaleX, float scaleY, MapViewportWidget& viewport) {
    if (scaleX <= 0.0f || scaleY <= 0.0f) {
        return false;
    }

    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        const float vMouseX = event.button.x / scaleX;
        const float vMouseY = event.button.y / scaleY;

        // Check if clicked inside mini-map interior bounds
        if (vMouseX >= kInteriorX && vMouseX < (kInteriorX + kInteriorWidth) &&
            vMouseY >= kInteriorY && vMouseY < (kInteriorY + kInteriorHeight)) {

            _isDragging = true;
            const int clickedTileX = _miniScrollX + static_cast<int>(vMouseX - kInteriorX);
            const int clickedTileY = _miniScrollY + static_cast<int>(vMouseY - kInteriorY);

            viewport.centerOnTile(clickedTileX, clickedTileY);
            return true;
        }
        return false;
    }

    if (event.type == SDL_MOUSEMOTION) {
        if (_isDragging) {
            const float vMouseX = event.motion.x / scaleX;
            const float vMouseY = event.motion.y / scaleY;

            const float clampedX = std::clamp(vMouseX, static_cast<float>(kInteriorX), static_cast<float>(kInteriorX + kInteriorWidth - 1));
            const float clampedY = std::clamp(vMouseY, static_cast<float>(kInteriorY), static_cast<float>(kInteriorY + kInteriorHeight - 1));

            const int clickedTileX = _miniScrollX + static_cast<int>(clampedX - kInteriorX);
            const int clickedTileY = _miniScrollY + static_cast<int>(clampedY - kInteriorY);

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

void MiniMapWidget::render(SDL_Renderer* renderer, float scaleX, float scaleY, const MapViewportWidget& viewport) {
    if (!_gameState) {
        return;
    }

    const int mapWidth = Colonize::MAP_WIDTH;
    const int mapHeight = Colonize::MAP_HEIGHT;

    const float scrollX = viewport.getScrollTileX();
    const float scrollY = viewport.getScrollTileY();
    const float visibleW = viewport.getVisibleTilesW();
    const float visibleH = viewport.getVisibleTilesH();

    const float centerX = scrollX + visibleW / 2.0f;
    const float centerY = scrollY + visibleH / 2.0f;

    // 1. Calculate mini-map horizontal scroll position (supports arbitrary map width)
    if (mapWidth <= kInteriorWidth) {
        _miniScrollX = 0;
    } else if (mapWidth == 58) {
        // For classic 58-column map, playable columns are 1..56 (interior width = 56)
        _miniScrollX = 1;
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

    // 3. Pre-map entity positions for fast lookup
    // Colony overlay lookup: map tile -> nation
    std::vector<int8_t> colonyGrid(mapWidth * mapHeight, -1);
    for (const auto& col : _gameState->getColonies()) {
        if (col.name[0] != '\0' && col.x >= 0 && col.x < mapWidth && col.y >= 0 && col.y < mapHeight) {
            colonyGrid[col.y * mapWidth + col.x] = static_cast<int8_t>(col.nation);
        }
    }

    // Indian village overlay lookup: map tile -> present
    std::vector<bool> villageGrid(mapWidth * mapHeight, false);
    for (const auto& tr : _gameState->getTribes()) {
        if (tr.x >= 0 && tr.x < mapWidth && tr.y >= 0 && tr.y < mapHeight) {
            villageGrid[tr.y * mapWidth + tr.x] = true;
        }
    }

    // Unit overlay lookup: map tile -> nation
    std::vector<int8_t> unitGrid(mapWidth * mapHeight, -1);
    for (const auto& u : _gameState->getUnits()) {
        if (u.type != 0xFF && u.x >= 0 && u.x < mapWidth && u.y >= 0 && u.y < mapHeight) {
            unitGrid[u.y * mapWidth + u.x] = static_cast<int8_t>(u.owner);
        }
    }

    // Nation colors from NAMES.TXT:
    // 0=England (Red), 1=France (Blue), 2=Spain (Yellow), 3=Netherlands (Orange)
    static const SDL_Color nationColors[4] = {
        {255, 0, 0, 255},     // England (Palette index 12)
        {85, 85, 255, 255},   // France (Palette index 9)
        {255, 255, 85, 255},  // Spain (Palette index 14)
        {255, 113, 0, 255}    // Netherlands (Palette index 13)
    };

    // 4. Populate pixel buffer for the 56x39 visible mini-map window
    for (int py = 0; py < kInteriorHeight; ++py) {
        const int tileY = _miniScrollY + py;
        for (int px = 0; px < kInteriorWidth; ++px) {
            const int tileX = _miniScrollX + px;

            SDL_Color color;
            if (tileX >= 0 && tileX < mapWidth && tileY >= 0 && tileY < mapHeight) {
                const int tileIdx = tileY * mapWidth + tileX;

                // Priority 1: European Colonies
                if (colonyGrid[tileIdx] >= 0) {
                    const int nation = colonyGrid[tileIdx] & 0x03;
                    color = nationColors[nation];
                }
                // Priority 2: Indian Villages
                else if (villageGrid[tileIdx]) {
                    color = SDL_Color{255, 255, 255, 255}; // White village dot (Palette index 15)
                }
                // Priority 3: Active / Standing Units
                else if (unitGrid[tileIdx] >= 0) {
                    const int nation = unitGrid[tileIdx] & 0x03;
                    color = nationColors[nation];
                }
                // Priority 4: Base Terrain & Features
                else {
                    color = getCellColor(tileX, tileY);
                }
            } else {
                color = SDL_Color{0, 0, 0, 255};
            }

            _pixelBuffer[py * kInteriorWidth + px] = colorToRgba32(color);
        }
    }

    // 5. Update streaming texture with latest pixels
    updateTexture(renderer);

    // 6. Destination rectangles for scaled rendering
    const SDL_Rect dstOuterRect{
        static_cast<int>(std::lround(kVirtualX * scaleX)),
        static_cast<int>(std::lround(kVirtualY * scaleY)),
        static_cast<int>(std::lround(kVirtualWidth * scaleX)),
        static_cast<int>(std::lround(kVirtualHeight * scaleY))
    };

    const SDL_Rect dstInteriorRect{
        static_cast<int>(std::lround(kInteriorX * scaleX)),
        static_cast<int>(std::lround(kInteriorY * scaleY)),
        static_cast<int>(std::lround(kInteriorWidth * scaleX)),
        static_cast<int>(std::lround(kInteriorHeight * scaleY))
    };

    // 7. Render mini-map interior texture
    if (_texture) {
        SDL_RenderCopy(renderer, _texture, nullptr, &dstInteriorRect);
    }

    // 8. Render 1px solid border colored #aa5500 (Palette index 6)
    const int borderThickX = std::max(1, static_cast<int>(std::lround(scaleX)));
    const int borderThickY = std::max(1, static_cast<int>(std::lround(scaleY)));

    SDL_SetRenderDrawColor(renderer, 170, 85, 0, 255); // #aa5500
    // Top border
    SDL_Rect topBorder{dstOuterRect.x, dstOuterRect.y, dstOuterRect.w, borderThickY};
    SDL_RenderFillRect(renderer, &topBorder);
    // Bottom border
    SDL_Rect bottomBorder{dstOuterRect.x, dstOuterRect.y + dstOuterRect.h - borderThickY, dstOuterRect.w, borderThickY};
    SDL_RenderFillRect(renderer, &bottomBorder);
    // Left border
    SDL_Rect leftBorder{dstOuterRect.x, dstOuterRect.y, borderThickX, dstOuterRect.h};
    SDL_RenderFillRect(renderer, &leftBorder);
    // Right border
    SDL_Rect rightBorder{dstOuterRect.x + dstOuterRect.w - borderThickX, dstOuterRect.y, borderThickX, dstOuterRect.h};
    SDL_RenderFillRect(renderer, &rightBorder);

    // 9. Render 1px white viewport indicator rectangle matching current zoom level
    // Clip drawing strictly to the mini-map interior window
    SDL_RenderSetClipRect(renderer, &dstInteriorRect);

    const float vRectX = kInteriorX + (scrollX - static_cast<float>(_miniScrollX));
    const float vRectY = kInteriorY + (scrollY - static_cast<float>(_miniScrollY));
    const float vRectW = visibleW;
    const float vRectH = visibleH;

    const SDL_Rect vpIndicatorRect{
        static_cast<int>(std::lround(vRectX * scaleX)),
        static_cast<int>(std::lround(vRectY * scaleY)),
        std::max(1, static_cast<int>(std::lround(vRectW * scaleX))),
        std::max(1, static_cast<int>(std::lround(vRectH * scaleY)))
    };

    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255); // White (Palette index 15)

    // Top edge
    SDL_Rect vpTop{vpIndicatorRect.x, vpIndicatorRect.y, vpIndicatorRect.w, borderThickY};
    SDL_RenderFillRect(renderer, &vpTop);
    // Bottom edge
    SDL_Rect vpBottom{vpIndicatorRect.x, vpIndicatorRect.y + vpIndicatorRect.h - borderThickY, vpIndicatorRect.w, borderThickY};
    SDL_RenderFillRect(renderer, &vpBottom);
    // Left edge
    SDL_Rect vpLeft{vpIndicatorRect.x, vpIndicatorRect.y, borderThickX, vpIndicatorRect.h};
    SDL_RenderFillRect(renderer, &vpLeft);
    // Right edge
    SDL_Rect vpRight{vpIndicatorRect.x + vpIndicatorRect.w - borderThickX, vpIndicatorRect.y, borderThickX, vpIndicatorRect.h};
    SDL_RenderFillRect(renderer, &vpRight);

    // Reset clip rect
    SDL_RenderSetClipRect(renderer, nullptr);
}

} // namespace Viceroy

