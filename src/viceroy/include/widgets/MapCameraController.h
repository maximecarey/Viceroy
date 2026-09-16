#pragma once

#include <SDL2/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace Viceroy {

class MapCameraController {
public:
    static constexpr int kViewportX = 0;
    static constexpr int kViewportY = 7;
    static constexpr int kViewportWidth = 240;
    static constexpr int kViewportHeight = 193;

    MapCameraController() = default;

    float getScrollTileX() const { return _scrollTileX; }
    float getScrollTileY() const { return _scrollTileY; }
    void setScrollTileX(float x) { _scrollTileX = x; }
    void setScrollTileY(float y) { _scrollTileY = y; }

    int getSelectedTileX() const { return _selectedTileX; }
    int getSelectedTileY() const { return _selectedTileY; }
    SDL_Point getSelectedTile() const { return SDL_Point{_selectedTileX, _selectedTileY}; }
    void setSelectedTile(int tileX, int tileY);

    int getMouseScreenX() const { return _mouseScreenX; }
    int getMouseScreenY() const { return _mouseScreenY; }
    void setMouseScreenPos(int screenX, int screenY) {
        _mouseScreenX = screenX;
        _mouseScreenY = screenY;
    }

    int getNativeTileSize(int zoomLevel) const;
    float getVisibleTilesW(int zoomLevel) const;
    float getVisibleTilesH(int zoomLevel) const;

    SDL_Rect getViewportRect(int screenWidth, int screenHeight) const;
    void clampScroll(int zoomLevel, int mapWidth = 58, int mapHeight = 72);
    void nudgeScroll(int nativePixelsX, int nativePixelsY, int zoomLevel, int mapWidth = 58, int mapHeight = 72);
    void centerOnTile(int tileX, int tileY, int zoomLevel, int mapWidth = 58, int mapHeight = 72);
    void centerOnSelectedTile(int zoomLevel, int mapWidth = 58, int mapHeight = 72);
    void changeZoomLevel(int oldZoom, int newZoom, int anchorScreenX, int anchorScreenY,
                         int screenWidth, int screenHeight, int mapWidth = 58, int mapHeight = 72);
    bool screenPointToMapTile(int screenX, int screenY, int& tileX, int& tileY,
                              int zoomLevel, int screenWidth, int screenHeight,
                              int mapWidth = 58, int mapHeight = 72) const;

    void updateAutoScroll(float deltaTime, int zoomLevel, int screenWidth, int screenHeight,
                          int mapWidth = 58, int mapHeight = 72);

    void resetSelectionBlink();
    uint32_t getSelectionBlinkBaseTime() const { return _selectionBlinkBaseTime; }
    bool isSelectionBlinkVisible() const;
    bool isSelectionBlinkVisible(uint32_t currentTicks) const;

private:
    float _scrollTileX = 0.0f;
    float _scrollTileY = 0.0f;
    int _selectedTileX = 0;
    int _selectedTileY = 0;
    int _mouseScreenX = 0;
    int _mouseScreenY = 0;
    uint32_t _selectionBlinkBaseTime = 0;
};

} // namespace Viceroy
