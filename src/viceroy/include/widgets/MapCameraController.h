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
    void setSelectedTile(int tileX, int tileY, int mapWidth, int mapHeight);

    int getMouseScreenX() const { return _mouseScreenX; }
    int getMouseScreenY() const { return _mouseScreenY; }
    void setMouseScreenPos(int screenX, int screenY) {
        _mouseScreenX = screenX;
        _mouseScreenY = screenY;
    }
    bool isMouseInWindow() const { return _mouseInsideWindow; }
    void setMouseInWindow(bool inside) { _mouseInsideWindow = inside; }

    int getNativeTileSize(int zoomLevel) const;
    float getNativeTileSizeFloat(float zoomLevel) const;
    float getVisibleTilesW(int zoomLevel) const;
    float getVisibleTilesH(int zoomLevel) const;
    float getVisibleTilesWFloat(float zoomLevel) const;
    float getVisibleTilesHFloat(float zoomLevel) const;

    void setViewportMetrics(int screenWidth, int screenHeight, float scaleX = 0.0f, float scaleY = 0.0f);
    float getMapScale() const { return _mapScaleX; }
    float getMapScaleX() const { return _mapScaleX; }
    float getMapScaleY() const { return _mapScaleY; }
    SDL_Rect getViewportRect(int screenWidth, int screenHeight, float scaleX, float scaleY = 0.0f) const;
    SDL_Rect getViewportRect(int screenWidth, int screenHeight) const;
    void clampScroll(int zoomLevel, int mapWidth, int mapHeight);
    void clampScrollFloat(float zoomLevel, int mapWidth, int mapHeight);
    void nudgeScroll(int nativePixelsX, int nativePixelsY, int zoomLevel, int mapWidth, int mapHeight);
    void nudgeScrollFloat(int nativePixelsX, int nativePixelsY, float zoomLevel, int mapWidth, int mapHeight);
    void centerOnTile(int tileX, int tileY, int zoomLevel, int mapWidth, int mapHeight);
    void centerOnTileFloat(int tileX, int tileY, float zoomLevel, int mapWidth, int mapHeight);
    void centerOnSelectedTile(int zoomLevel, int mapWidth, int mapHeight);
    void centerOnSelectedTileFloat(float zoomLevel, int mapWidth, int mapHeight);
    void changeZoomLevel(int oldZoom, int newZoom, int anchorScreenX, int anchorScreenY,
                         int screenWidth, int screenHeight, int mapWidth, int mapHeight);
    void changeZoomLevelFloat(float oldZoom, float newZoom, int anchorScreenX, int anchorScreenY,
                              int screenWidth, int screenHeight, int mapWidth, int mapHeight);
    bool screenPointToMapTile(int screenX, int screenY, int& tileX, int& tileY,
                              int zoomLevel, int screenWidth, int screenHeight,
                              int mapWidth, int mapHeight) const;
    bool screenPointToMapTileFloat(int screenX, int screenY, int& tileX, int& tileY,
                                   float zoomLevel, int screenWidth, int screenHeight,
                                   int mapWidth, int mapHeight) const;

    void updateAutoScroll(float deltaTime, int zoomLevel, int screenWidth, int screenHeight,
                          int mapWidth, int mapHeight, float scrollTilesPerSecond = 6.0f);
    void updateAutoScrollFloat(float deltaTime, float zoomLevel, int screenWidth, int screenHeight,
                               int mapWidth, int mapHeight, float scrollTilesPerSecond = 6.0f);

    void resetSelectionBlink();
    uint32_t getSelectionBlinkBaseTime() const { return _selectionBlinkBaseTime; }
    bool isSelectionBlinkVisible() const;
    bool isSelectionBlinkVisible(uint32_t currentTicks) const;

private:
    int _viewportWidthPx = kViewportWidth;
    int _viewportHeightPx = kViewportHeight;
    float _mapScaleX = 1.0f;
    float _mapScaleY = 1.0f;
    float _scrollTileX = 0.0f;
    float _scrollTileY = 0.0f;
    int _selectedTileX = 0;
    int _selectedTileY = 0;
    int _mouseScreenX = 0;
    int _mouseScreenY = 0;
    bool _mouseInsideWindow = false;
    uint32_t _selectionBlinkBaseTime = 0;
};

} // namespace Viceroy
