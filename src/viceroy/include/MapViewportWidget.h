#pragma once

#include "GameState.h"
#include "AssetManager.h"

#include "colonize/SpriteSheet.h"

#include <SDL2/SDL.h>

#include <memory>
#include <string>
#include <vector>

namespace Viceroy {

class MapViewportWidget {
public:
    static constexpr int kViewportX = 0;
    static constexpr int kViewportY = 9;
    static constexpr int kViewportWidth = 240;
    static constexpr int kViewportHeight = 191;

    void bindGameState(GameState& gameState) { _gameState = &gameState; }
    void setAssetsPath(std::string assetsPath) { _assetsPath = std::move(assetsPath); }

    void initialize();
    void handleMouseMotion(int screenX, int screenY);
    void handleMouseWheel(int wheelDelta);
    void handleMouseClick(int screenX, int screenY);
    void nudgeScroll(int nativePixelsX, int nativePixelsY);
    void updateAutoScroll(float deltaTime);
    void render(SDL_Renderer* renderer, AssetManager& assetManager);

    void changeZoomLevel(int newZoomLevel, int anchorScreenX, int anchorScreenY);
    void centerOnTile(int tileX, int tileY);
    void centerOnSelectedTile();
    void toggleHiddenTerrain() { _showHiddenTerrain = !_showHiddenTerrain; }

    bool isShowingHiddenTerrain() const { return _showHiddenTerrain; }
    SDL_Point getSelectedTile() const { return SDL_Point{_selectedTileX, _selectedTileY}; }
    SDL_Rect getViewportRect(int screenWidth, int screenHeight) const;

private:
    GameState& gameState();
    const GameState& gameState() const;
    int getNativeTileSize() const;
    void clampScroll();
    void syncViewportState();
    bool screenPointToMapTile(int screenX, int screenY, int& tileX, int& tileY) const;
    bool ensureMapRenderAssetsLoaded(AssetManager& assetManager);
    int getBaseTerrainType(uint8_t terrainByte) const;
    uint8_t getTerrainAt(int tileX, int tileY) const;
    uint8_t getTerrainByte(int tileX, int tileY) const;
    int getTerrainTileIndex(uint8_t terrainByte, int tileY) const;
    bool hasFeatureAt(int tileX, int tileY, uint8_t featureMask) const;
    std::vector<int> getPhysSpriteIndices(int tileX, int tileY) const;
    int getResourceSpriteIndex(int tileX, int tileY) const;
    void renderTerrainBlending(SDL_Renderer* renderer, AssetManager& assetManager,
                               int tileX, int tileY, const SDL_Rect& viewportRect,
                               float scaleX, float scaleY, int nativeTileSize);
    void renderShorelines(SDL_Renderer* renderer, AssetManager& assetManager,
                          int tileX, int tileY, const SDL_Rect& viewportRect,
                          float scaleX, float scaleY, int nativeTileSize,
                          const CachedSpriteSheet& physTextures);

    GameState* _gameState = nullptr;
    std::string _assetsPath;
    int _selectedTileX = 0;
    int _selectedTileY = 0;
    float _scrollTileX = 0.0f;
    float _scrollTileY = 0.0f;
    int _mouseScreenX = 0;
    int _mouseScreenY = 0;
    std::unique_ptr<Colonize::SpriteSheet> _terrainSpriteData;
    std::unique_ptr<Colonize::SpriteSheet> _physSpriteData;
    bool _showHiddenTerrain = false;
};

} // namespace Viceroy