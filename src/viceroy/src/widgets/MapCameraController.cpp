#include "MapCameraController.h"

namespace Viceroy {

void MapCameraController::setSelectedTile(int tileX, int tileY, int mapWidth, int mapHeight) {
    _selectedTileX = std::clamp(tileX, 0, std::max(0, mapWidth - 1));
    _selectedTileY = std::clamp(tileY, 0, std::max(0, mapHeight - 1));
    resetSelectionBlink();
}

int MapCameraController::getNativeTileSize(int zoomLevel) const {
    return 16 >> std::clamp(zoomLevel, 0, 3);
}

float MapCameraController::getNativeTileSizeFloat(float zoomLevel) const {
    const float clamped = std::clamp(zoomLevel, 0.0f, 3.0f);
    return 16.0f / std::pow(2.0f, clamped);
}

float MapCameraController::getVisibleTilesW(int zoomLevel) const {
    return getVisibleTilesWFloat(static_cast<float>(std::clamp(zoomLevel, 0, 3)));
}

float MapCameraController::getVisibleTilesH(int zoomLevel) const {
    return getVisibleTilesHFloat(static_cast<float>(std::clamp(zoomLevel, 0, 3)));
}

float MapCameraController::getVisibleTilesWFloat(float zoomLevel) const {
    const float tileScreenPx =
        getNativeTileSizeFloat(zoomLevel) * std::max(_mapScaleX, 0.001f);
    return static_cast<float>(_viewportWidthPx) / tileScreenPx;
}

float MapCameraController::getVisibleTilesHFloat(float zoomLevel) const {
    const float tileScreenPx =
        getNativeTileSizeFloat(zoomLevel) * std::max(_mapScaleY, 0.001f);
    return static_cast<float>(_viewportHeightPx) / tileScreenPx;
}

void MapCameraController::setViewportMetrics(int screenWidth, int screenHeight, float scaleX, float scaleY) {
    if (screenWidth <= 0 || screenHeight <= 0) {
        return;
    }
    const float fitScale = std::max(0.5f, std::min(static_cast<float>(screenWidth) / 320.0f,
                                                   static_cast<float>(screenHeight) / 200.0f));
    const float safeScaleX = (scaleX > 0.0f) ? scaleX : fitScale;
    const float safeScaleY = (scaleY > 0.0f) ? scaleY : safeScaleX;
    const SDL_Rect vp = getViewportRect(screenWidth, screenHeight, safeScaleX, safeScaleY);
    _viewportWidthPx = vp.w;
    _viewportHeightPx = vp.h;
    _mapScaleX = safeScaleX;
    _mapScaleY = safeScaleY;
}

SDL_Rect MapCameraController::getViewportRect(int screenWidth, int screenHeight, float scaleX, float scaleY) const {
    const float fitScale = std::max(0.5f, std::min(static_cast<float>(screenWidth) / 320.0f,
                                                   static_cast<float>(screenHeight) / 200.0f));
    const float safeScaleX = (scaleX > 0.0f) ? scaleX : fitScale;
    const float safeScaleY = (scaleY > 0.0f) ? scaleY : safeScaleX;
    const int menuBarH = static_cast<int>(std::lround(static_cast<float>(kViewportY) * safeScaleY));
    const int sidePanelW = static_cast<int>(std::lround(80.0f * safeScaleX));
    const int vpW = std::max(1, screenWidth - sidePanelW);
    const int vpH = std::max(1, screenHeight - menuBarH);
    return SDL_Rect{0, menuBarH, vpW, vpH};
}

SDL_Rect MapCameraController::getViewportRect(int screenWidth, int screenHeight) const {
    return getViewportRect(screenWidth, screenHeight,
                           _mapScaleX > 0.0f ? _mapScaleX : 0.0f,
                           _mapScaleY > 0.0f ? _mapScaleY : 0.0f);
}

void MapCameraController::clampScroll(int zoomLevel, int mapWidth, int mapHeight) {
    clampScrollFloat(static_cast<float>(std::clamp(zoomLevel, 0, 3)), mapWidth, mapHeight);
}

void MapCameraController::clampScrollFloat(float zoomLevel, int mapWidth, int mapHeight) {
    const float visibleTilesX = getVisibleTilesWFloat(zoomLevel);
    const float visibleTilesY = getVisibleTilesHFloat(zoomLevel);
    const float maxScrollX = std::max(0.0f, static_cast<float>(mapWidth) - visibleTilesX);
    const float maxScrollY = std::max(0.0f, static_cast<float>(mapHeight) - visibleTilesY);

    _scrollTileX = std::clamp(_scrollTileX, 0.0f, maxScrollX);
    _scrollTileY = std::clamp(_scrollTileY, 0.0f, maxScrollY);
}

void MapCameraController::nudgeScroll(int nativePixelsX, int nativePixelsY, int zoomLevel, int mapWidth, int mapHeight) {
    nudgeScrollFloat(nativePixelsX, nativePixelsY, static_cast<float>(std::clamp(zoomLevel, 0, 3)), mapWidth, mapHeight);
}

void MapCameraController::nudgeScrollFloat(int nativePixelsX, int nativePixelsY, float zoomLevel, int mapWidth, int mapHeight) {
    const float tileSize = getNativeTileSizeFloat(zoomLevel);
    _scrollTileX += static_cast<float>(nativePixelsX) / tileSize;
    _scrollTileY += static_cast<float>(nativePixelsY) / tileSize;
    clampScrollFloat(zoomLevel, mapWidth, mapHeight);
}

void MapCameraController::centerOnTile(int tileX, int tileY, int zoomLevel, int mapWidth, int mapHeight) {
    centerOnTileFloat(tileX, tileY, static_cast<float>(std::clamp(zoomLevel, 0, 3)), mapWidth, mapHeight);
}

void MapCameraController::centerOnTileFloat(int tileX, int tileY, float zoomLevel, int mapWidth, int mapHeight) {
    const float halfVisibleTilesX = getVisibleTilesWFloat(zoomLevel) * 0.5f;
    const float halfVisibleTilesY = getVisibleTilesHFloat(zoomLevel) * 0.5f;
    _scrollTileX = static_cast<float>(tileX) - halfVisibleTilesX;
    _scrollTileY = static_cast<float>(tileY) - halfVisibleTilesY;
    clampScrollFloat(zoomLevel, mapWidth, mapHeight);
}

void MapCameraController::centerOnSelectedTile(int zoomLevel, int mapWidth, int mapHeight) {
    centerOnTile(_selectedTileX, _selectedTileY, zoomLevel, mapWidth, mapHeight);
}

void MapCameraController::centerOnSelectedTileFloat(float zoomLevel, int mapWidth, int mapHeight) {
    centerOnTileFloat(_selectedTileX, _selectedTileY, zoomLevel, mapWidth, mapHeight);
}

void MapCameraController::changeZoomLevel(int oldZoom, int newZoom, int anchorScreenX, int anchorScreenY,
                                          int screenWidth, int screenHeight, int mapWidth, int mapHeight) {
    changeZoomLevelFloat(static_cast<float>(std::clamp(oldZoom, 0, 3)),
                         static_cast<float>(std::clamp(newZoom, 0, 3)),
                         anchorScreenX, anchorScreenY,
                         screenWidth, screenHeight, mapWidth, mapHeight);
}

void MapCameraController::changeZoomLevelFloat(float oldZoom, float newZoom, int anchorScreenX, int anchorScreenY,
                                               int screenWidth, int screenHeight, int mapWidth, int mapHeight) {
    const float clampedZoomLevel = std::clamp(newZoom, 0.0f, 3.0f);
    setViewportMetrics(screenWidth, screenHeight, _mapScaleX, _mapScaleY);
    const SDL_Rect viewportRect = getViewportRect(screenWidth, screenHeight, _mapScaleX, _mapScaleY);

    int anchorX = anchorScreenX;
    int anchorY = anchorScreenY;
    if (anchorX < viewportRect.x || anchorX >= viewportRect.x + viewportRect.w ||
        anchorY < viewportRect.y || anchorY >= viewportRect.y + viewportRect.h) {
        anchorX = viewportRect.x + (viewportRect.w / 2);
        anchorY = viewportRect.y + (viewportRect.h / 2);
    }

    const float scaleX = std::max(_mapScaleX, 0.001f);
    const float scaleY = std::max(_mapScaleY, 0.001f);
    const float oldTileSize = getNativeTileSizeFloat(oldZoom);
    const float nativeAnchorX = static_cast<float>(anchorX - viewportRect.x) / scaleX;
    const float nativeAnchorY = static_cast<float>(anchorY - viewportRect.y) / scaleY;
    const float anchorWorldTileX = _scrollTileX + (nativeAnchorX / oldTileSize);
    const float anchorWorldTileY = _scrollTileY + (nativeAnchorY / oldTileSize);

    const float newTileSize = getNativeTileSizeFloat(clampedZoomLevel);
    _scrollTileX = anchorWorldTileX - (nativeAnchorX / newTileSize);
    _scrollTileY = anchorWorldTileY - (nativeAnchorY / newTileSize);
    clampScrollFloat(clampedZoomLevel, mapWidth, mapHeight);
}

bool MapCameraController::screenPointToMapTile(int screenX, int screenY, int& tileX, int& tileY,
                                               int zoomLevel, int screenWidth, int screenHeight,
                                               int mapWidth, int mapHeight) const {
    return screenPointToMapTileFloat(screenX, screenY, tileX, tileY,
                                     static_cast<float>(std::clamp(zoomLevel, 0, 3)),
                                     screenWidth, screenHeight, mapWidth, mapHeight);
}

bool MapCameraController::screenPointToMapTileFloat(int screenX, int screenY, int& tileX, int& tileY,
                                                    float zoomLevel, int screenWidth, int screenHeight,
                                                    int mapWidth, int mapHeight) const {
    const SDL_Rect viewportRect = getViewportRect(screenWidth, screenHeight, _mapScaleX, _mapScaleY);
    if (screenX < viewportRect.x || screenX >= viewportRect.x + viewportRect.w ||
        screenY < viewportRect.y || screenY >= viewportRect.y + viewportRect.h) {
        return false;
    }

    const float scaleX = std::max(_mapScaleX, 0.001f);
    const float scaleY = std::max(_mapScaleY, 0.001f);
    const float tileSize = getNativeTileSizeFloat(zoomLevel);
    const float localNativeX = static_cast<float>(screenX - viewportRect.x) / scaleX;
    const float localNativeY = static_cast<float>(screenY - viewportRect.y) / scaleY;
    const float tileXFloat = _scrollTileX + (localNativeX / tileSize);
    const float tileYFloat = _scrollTileY + (localNativeY / tileSize);

    tileX = std::clamp(static_cast<int>(std::floor(tileXFloat)), 0, std::max(0, mapWidth - 1));
    tileY = std::clamp(static_cast<int>(std::floor(tileYFloat)), 0, std::max(0, mapHeight - 1));
    return true;
}

void MapCameraController::updateAutoScroll(float deltaTime, int zoomLevel, int screenWidth, int screenHeight,
                                           int mapWidth, int mapHeight, float scrollTilesPerSecond) {
    updateAutoScrollFloat(deltaTime, static_cast<float>(std::clamp(zoomLevel, 0, 3)),
                          screenWidth, screenHeight, mapWidth, mapHeight, scrollTilesPerSecond);
}

void MapCameraController::updateAutoScrollFloat(float deltaTime, float zoomLevel, int screenWidth, int screenHeight,
                                                int mapWidth, int mapHeight, float scrollTilesPerSecond) {
    if (!_mouseInsideWindow || screenWidth <= 0 || screenHeight <= 0 ||
        _mouseScreenX < 0 || _mouseScreenX >= screenWidth ||
        _mouseScreenY < 0 || _mouseScreenY >= screenHeight) {
        return;
    }

    setViewportMetrics(screenWidth, screenHeight, _mapScaleX, _mapScaleY);
    const int edgeThreshold = std::max(4, static_cast<int>(std::lround(1.0f * std::max(_mapScaleX, 1.0f))));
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
        const float zoomFactor = 16.0f / getNativeTileSizeFloat(zoomLevel);
        const float tileDelta = scrollTilesPerSecond * zoomFactor * deltaTime;
        _scrollTileX += deltaX * tileDelta;
        _scrollTileY += deltaY * tileDelta;
        clampScrollFloat(zoomLevel, mapWidth, mapHeight);
    }
}

void MapCameraController::resetSelectionBlink() {
    _selectionBlinkBaseTime = SDL_GetTicks();
}

bool MapCameraController::isSelectionBlinkVisible(uint32_t currentTicks) const {
    return ((currentTicks - _selectionBlinkBaseTime) % 1000) < 500;
}

bool MapCameraController::isSelectionBlinkVisible() const {
    return isSelectionBlinkVisible(SDL_GetTicks());
}

} // namespace Viceroy
