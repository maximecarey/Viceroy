#pragma once

#include "GameState.h"
#include "PaletteConstants.h"

#include <SDL2/SDL.h>
#include <cstdint>
#include <vector>

namespace Viceroy {

class Screen;
class MapViewportWidget;

/**
 * Mini-map widget located on the right sidebar (virtual 251,8 to 308,48 in 320x200 space).
 * Displays a 1-pixel-per-cell representation of the map with:
 * - 1px solid border colored #aa5500 (palette index 6)
 * - 1px white rectangle indicating the camera viewport (scaled to current zoom level)
 * - Dynamic scrolling (horizontal & vertical) following the camera center
 * - Click-to-center navigation on the map viewport
 */
class MiniMapWidget {
public:
    // Panel-relative offsets (relative to SidePanelWidget origin)
    static constexpr int kPanelOffsetX = 11;
    static constexpr int kPanelOffsetY = 1;
    static constexpr int kBorderThickness = 1;

    // Virtual 320x200 reference layout coordinates
    static constexpr int kVirtualX = 251;
    static constexpr int kVirtualY = 8;
    static constexpr int kVirtualWidth = 58;
    static constexpr int kVirtualHeight = 41;

    // Interior display window (56x39 pixels)
    static constexpr int kInteriorX = 252;
    static constexpr int kInteriorY = 9;
    static constexpr int kInteriorWidth = 56;
    static constexpr int kInteriorHeight = 39;

    static MiniMapWidget& getDefaultMiniMap();

    MiniMapWidget(Screen& screen, MapViewportWidget& viewport);
    MiniMapWidget();
    ~MiniMapWidget();

    // Non-copyable
    MiniMapWidget(const MiniMapWidget&) = delete;
    MiniMapWidget& operator=(const MiniMapWidget&) = delete;

    Screen& getScreen() const { return _screen; }
    MapViewportWidget& getViewport() const { return _viewport; }

    void bindGameState(GameState& gameState);
    void markDirty() { _dirty = true; }

    bool handleEvent(const SDL_Event& event);
    bool handleEventAt(const SDL_Event& event, int outerScreenX, int outerScreenY,
                       float scaleX, float scaleY, MapViewportWidget& viewport);
    void render(SDL_Renderer* renderer = nullptr);
    void renderAt(SDL_Renderer* renderer, int outerScreenX, int outerScreenY,
                  float scaleX, float scaleY, const MapViewportWidget& viewport);

    // Compatibility overloads
    [[deprecated("Use handleEvent(const SDL_Event&) instead")]]
    bool handleEvent(const SDL_Event& event, float scaleX, float scaleY, MapViewportWidget& viewport);

    [[deprecated("Use render(SDL_Renderer*) instead")]]
    void render(SDL_Renderer* renderer, float scaleX, float scaleY, const MapViewportWidget& viewport);

    int getMiniScrollX() const { return _miniScrollX; }
    int getMiniScrollY() const { return _miniScrollY; }
    bool isDragging() const { return _isDragging; }
    void cancelDrag() { _isDragging = false; }

private:
    SDL_Color getCellColor(int tileX, int tileY) const;
    void updateTexture(SDL_Renderer* renderer);

    Screen& _screen;
    MapViewportWidget& _viewport;
    GameState* _gameState = nullptr;
    SDL_Texture* _texture = nullptr;
    bool _dirty = true;
    bool _isDragging = false;
    int _miniScrollX = 0;
    int _miniScrollY = 0;

    std::vector<uint32_t> _pixelBuffer;
};

} // namespace Viceroy

