#pragma once

#include "GameState.h"
#include "AssetManager.h"

#include "colonize/SpriteSheet.h"

#include <SDL2/SDL.h>

#include <memory>
#include <string>
#include <vector>
#include <unordered_map>

namespace Viceroy {

class MapViewportWidget {
public:
    static constexpr int kViewportX = 0;
    static constexpr int kViewportY = 9;
    static constexpr int kViewportWidth = 240;
    static constexpr int kViewportHeight = 191;

    MapViewportWidget() = default;
    ~MapViewportWidget();

    // Non-copyable, movable
    MapViewportWidget(const MapViewportWidget&) = delete;
    MapViewportWidget& operator=(const MapViewportWidget&) = delete;
    MapViewportWidget(MapViewportWidget&&) noexcept;
    MapViewportWidget& operator=(MapViewportWidget&&) noexcept;

    void bindGameState(GameState& gameState) { _gameState = &gameState; markMapDirty(); }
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
    void toggleHiddenTerrain() { _showHiddenTerrain = !_showHiddenTerrain; markMapDirty(); }
    void markMapDirty() { _mapDirty = true; }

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

    void clearTextureCaches();
    void buildMasterMapTexture(SDL_Renderer* renderer, AssetManager& assetManager);
    void renderTerrainBlendingToMaster(SDL_Renderer* renderer, AssetManager& assetManager, int tileX, int tileY);
    void renderShorelinesToMaster(SDL_Renderer* renderer, AssetManager& assetManager, int tileX, int tileY, const CachedSpriteSheet& physTextures);

    GameState* _gameState = nullptr;
    std::string _assetsPath;
    int _selectedTileX = 0;
    int _selectedTileY = 0;
    float _scrollTileX = 0.0f;
    float _scrollTileY = 0.0f;
    int _mouseScreenX = 0;
    int _mouseScreenY = 0;
    std::shared_ptr<const Colonize::SpriteSheet> _terrainSpriteData;
    std::shared_ptr<const Colonize::SpriteSheet> _physSpriteData;
    bool _showHiddenTerrain = false;

    SDL_Texture* _masterMapTexture = nullptr;
    bool _mapDirty = true;
    std::unordered_map<uint64_t, SDL_Texture*> _blendTextureCache;
    std::unordered_map<uint64_t, SDL_Texture*> _shorelineTextureCache;
};

} // namespace Viceroy