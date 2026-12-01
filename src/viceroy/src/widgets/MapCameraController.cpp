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

float MapCameraController::getVisibleTilesW(int zoomLevel) const {
    return static_cast<float>(kViewportWidth) / static_cast<float>(getNativeTileSize(zoomLevel));
}

float MapCameraController::getVisibleTilesH(int zoomLevel) const {
    return static_cast<float>(kViewportHeight) / static_cast<float>(getNativeTileSize(zoomLevel));
}

SDL_Rect MapCameraController::getViewportRect(int screenWidth, int screenHeight) const {
    const float scaleX = static_cast<float>(screenWidth) / 320.0f;
    const float scaleY = static_cast<float>(screenHeight) / 200.0f;
    return SDL_Rect{
        static_cast<int>(std::lround(kViewportX * scaleX)),
        static_cast<int>(std::lround(kViewportY * scaleY)),
        static_cast<int>(std::lround(kViewportWidth * scaleX)),
        static_cast<int>(std::lround(kViewportHeight * scaleY))
    };
}

void MapCameraController::clampScroll(int zoomLevel, int mapWidth, int mapHeight) {
    const float visibleTilesX = static_cast<float>(kViewportWidth) / static_cast<float>(getNativeTileSize(zoomLevel));
    const float visibleTilesY = static_cast<float>(kViewportHeight) / static_cast<float>(getNativeTileSize(zoomLevel));
    const float maxScrollX = std::max(0.0f, static_cast<float>(mapWidth) - visibleTilesX);
    const float maxScrollY = std::max(0.0f, static_cast<float>(mapHeight) - visibleTilesY);

    _scrollTileX = std::clamp(_scrollTileX, 0.0f, maxScrollX);
    _scrollTileY = std::clamp(_scrollTileY, 0.0f, maxScrollY);
}

void MapCameraController::nudgeScroll(int nativePixelsX, int nativePixelsY, int zoomLevel, int mapWidth, int mapHeight) {
    _scrollTileX += static_cast<float>(nativePixelsX) / static_cast<float>(getNativeTileSize(zoomLevel));
    _scrollTileY += static_cast<float>(nativePixelsY) / static_cast<float>(getNativeTileSize(zoomLevel));
    clampScroll(zoomLevel, mapWidth, mapHeight);
}

void MapCameraController::centerOnTile(int tileX, int tileY, int zoomLevel, int mapWidth, int mapHeight) {
    const float halfVisibleTilesX = (static_cast<float>(kViewportWidth) / static_cast<float>(getNativeTileSize(zoomLevel))) * 0.5f;
    const float halfVisibleTilesY = (static_cast<float>(kViewportHeight) / static_cast<float>(getNativeTileSize(zoomLevel))) * 0.5f;
    _scrollTileX = static_cast<float>(tileX) - halfVisibleTilesX;
    _scrollTileY = static_cast<float>(tileY) - halfVisibleTilesY;
    clampScroll(zoomLevel, mapWidth, mapHeight);
}

void MapCameraController::centerOnSelectedTile(int zoomLevel, int mapWidth, int mapHeight) {
    centerOnTile(_selectedTileX, _selectedTileY, zoomLevel, mapWidth, mapHeight);
}

void MapCameraController::changeZoomLevel(int oldZoom, int newZoom, int anchorScreenX, int anchorScreenY,
                                          int screenWidth, int screenHeight, int mapWidth, int mapHeight) {
    const int clampedZoomLevel = std::clamp(newZoom, 0, 3);
    const SDL_Rect viewportRect = getViewportRect(screenWidth, screenHeight);

    int anchorX = anchorScreenX;
    int anchorY = anchorScreenY;
    if (anchorX < viewportRect.x || anchorX >= viewportRect.x + viewportRect.w ||
        anchorY < viewportRect.y || anchorY >= viewportRect.y + viewportRect.h) {
        anchorX = viewportRect.x + (viewportRect.w / 2);
        anchorY = viewportRect.y + (viewportRect.h / 2);
    }

    const float scaleX = static_cast<float>(screenWidth) / 320.0f;
    const float scaleY = static_cast<float>(screenHeight) / 200.0f;
    const float oldTileSize = static_cast<float>(getNativeTileSize(oldZoom));
    const float nativeAnchorX = static_cast<float>(anchorX - viewportRect.x) / std::max(scaleX, 0.001f);
    const float nativeAnchorY = static_cast<float>(anchorY - viewportRect.y) / std::max(scaleY, 0.001f);
    const float anchorWorldTileX = _scrollTileX + (nativeAnchorX / oldTileSize);
    const float anchorWorldTileY = _scrollTileY + (nativeAnchorY / oldTileSize);

    const float newTileSize = static_cast<float>(getNativeTileSize(clampedZoomLevel));
    _scrollTileX = anchorWorldTileX - (nativeAnchorX / newTileSize);
    _scrollTileY = anchorWorldTileY - (nativeAnchorY / newTileSize);
    clampScroll(clampedZoomLevel, mapWidth, mapHeight);
}

bool MapCameraController::screenPointToMapTile(int screenX, int screenY, int& tileX, int& tileY,
                                               int zoomLevel, int screenWidth, int screenHeight,
                                               int mapWidth, int mapHeight) const {
    const SDL_Rect viewportRect = getViewportRect(screenWidth, screenHeight);
    if (screenX < viewportRect.x || screenX >= viewportRect.x + viewportRect.w ||
        screenY < viewportRect.y || screenY >= viewportRect.y + viewportRect.h) {
        return false;
    }

    const float scaleX = static_cast<float>(screenWidth) / 320.0f;
    const float scaleY = static_cast<float>(screenHeight) / 200.0f;
    const float localNativeX = static_cast<float>(screenX - viewportRect.x) / std::max(scaleX, 0.001f);
    const float localNativeY = static_cast<float>(screenY - viewportRect.y) / std::max(scaleY, 0.001f);
    const float tileXFloat = _scrollTileX + (localNativeX / static_cast<float>(getNativeTileSize(zoomLevel)));
    const float tileYFloat = _scrollTileY + (localNativeY / static_cast<float>(getNativeTileSize(zoomLevel)));

    tileX = std::clamp(static_cast<int>(std::floor(tileXFloat)), 0, std::max(0, mapWidth - 1));
    tileY = std::clamp(static_cast<int>(std::floor(tileYFloat)), 0, std::max(0, mapHeight - 1));
    return true;
}

void MapCameraController::updateAutoScroll(float deltaTime, int zoomLevel, int screenWidth, int screenHeight,
                                           int mapWidth, int mapHeight) {
    const int edgeThreshold = std::max(4, static_cast<int>(1.0f * (static_cast<float>(screenWidth) / 320.0f)));
    const int nativeTileSize = getNativeTileSize(zoomLevel);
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
        clampScroll(zoomLevel, mapWidth, mapHeight);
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
