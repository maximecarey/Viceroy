#pragma once

#include "GameState.h"
#include "AssetManager.h"

#include "colonize/SpriteSheet.h"

#include <SDL2/SDL.h>

#include <memory>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>

namespace Viceroy {
class FontManager;

class MapViewportWidget {
public:
    static constexpr int kViewportX = 0;
    static constexpr int kViewportY = 7;
    static constexpr int kViewportWidth = 240;
    static constexpr int kViewportHeight = 193;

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
    void handleRightClick(int screenX, int screenY);
    void nudgeScroll(int nativePixelsX, int nativePixelsY);
    void updateAutoScroll(float deltaTime);
    void render(SDL_Renderer* renderer, AssetManager& assetManager, FontManager* fontManager = nullptr);

    void changeZoomLevel(int newZoomLevel, int anchorScreenX, int anchorScreenY);
    void centerOnTile(int tileX, int tileY);
    void centerOnSelectedTile();
    void toggleHiddenTerrain() { _showHiddenTerrain = !_showHiddenTerrain; markMapDirty(); }
    void markMapDirty() { _mapDirty = true; }

    bool isShowingHiddenTerrain() const { return _showHiddenTerrain; }
    SDL_Point getSelectedTile() const { return SDL_Point{_selectedTileX, _selectedTileY}; }
    void setSelectedTile(int tileX, int tileY) {
        _selectedTileX = std::clamp(tileX, 0, Colonize::MAP_WIDTH - 1);
        _selectedTileY = std::clamp(tileY, 0, Colonize::MAP_HEIGHT - 1);
        resetSelectionBlink();
    }
    SDL_Rect getViewportRect(int screenWidth, int screenHeight) const;
    float getScrollTileX() const { return _scrollTileX; }
    float getScrollTileY() const { return _scrollTileY; }
    float getVisibleTilesW() const { return static_cast<float>(kViewportWidth) / static_cast<float>(getNativeTileSize()); }
    float getVisibleTilesH() const { return static_cast<float>(kViewportHeight) / static_cast<float>(getNativeTileSize()); }
    int getNativeTileSize() const;
    void clearTextureCaches();

    void resetSelectionBlink();
    uint32_t getSelectionBlinkBaseTime() const { return _selectionBlinkBaseTime; }
    bool isSelectionBlinkVisible() const;
    bool isSelectionBlinkVisible(uint32_t currentTicks) const;

    // Unit rendering queries
    int getUnitSpriteIndex(const Colonize::UnitData& unit) const;
    SDL_Color getUnitNationColor(const Colonize::UnitData& unit) const;
    char getUnitOrderShortcut(uint8_t order) const;
    int getUnitShadowOffsetX(float zoomFactor = 1.0f, float scaleX = 1.0f) const;
    SDL_Point getUnitBadgeNativeOffset(const Colonize::UnitData& unit, int spriteW = 16) const;

    // Feature and improvement queries
    bool hasFeatureAt(int tileX, int tileY, uint8_t featureMask) const;
    bool isRoadAt(int tileX, int tileY) const;
    bool isRoadOrColonyAt(int tileX, int tileY) const;
    std::vector<int> getRoadSpriteIndices(int tileX, int tileY) const;
    int getImprovementSpriteIndex(int tileX, int tileY) const;
    std::vector<int> getPhysSpriteIndices(int tileX, int tileY) const;
    int getResourceSpriteIndex(int tileX, int tileY) const;
    int getIndianVillageSpriteIndex(uint8_t nation) const;
    int getColonySpriteIndex(uint8_t stockadeLevel) const;

private:
    GameState& gameState();
    const GameState& gameState() const;
    void clampScroll();
    void syncViewportState();
    bool screenPointToMapTile(int screenX, int screenY, int& tileX, int& tileY) const;
    bool ensureMapRenderAssetsLoaded(AssetManager& assetManager);
    int getBaseTerrainType(uint8_t terrainByte, int tileY = -1) const;
    int getAssignedLandTileIndex(uint8_t terrainByte, int tileY = -1) const;
    int getNeighborBlendTerrainType(int fromTileX, int fromTileY, int neighborTileX, int neighborTileY, int centerType) const;
    uint8_t getTerrainByte(int tileX, int tileY) const;
    uint8_t getLayer1Byte(int tileX, int tileY) const;
    int getTerrainTileIndex(uint8_t terrainByte, int tileY) const;

    void buildMasterMapTexture(SDL_Renderer* renderer, AssetManager& assetManager);
    void renderTerrainBlendingToMaster(SDL_Renderer* renderer, AssetManager& assetManager, int tileX, int tileY);
    void renderShorelinesToMaster(SDL_Renderer* renderer, AssetManager& assetManager, int tileX, int tileY, const CachedSpriteSheet& physTextures);
    void renderIndianVillagesToMaster(SDL_Renderer* renderer, const CachedSpriteSheet& iconTextures);
    void renderColoniesToMaster(SDL_Renderer* renderer, const CachedSpriteSheet& iconTextures);
    void renderColonyLabels(SDL_Renderer* renderer, FontManager* fontManager, const SDL_Rect& viewportRect, float scaleX, float scaleY);
    void renderUnits(SDL_Renderer* renderer, AssetManager& assetManager, FontManager* fontManager,
                     const SDL_Rect& viewportRect, float scaleX, float scaleY);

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
    std::shared_ptr<const Colonize::SpriteSheet> _iconsSpriteData;
    bool _showHiddenTerrain = false;
    uint32_t _selectionBlinkBaseTime = 0;

    SDL_Texture* _masterMapTexture = nullptr;
    bool _mapDirty = true;
    std::unordered_map<uint64_t, SDL_Texture*> _blendTextureCache;
    std::unordered_map<uint64_t, SDL_Texture*> _shorelineTextureCache;
    std::unordered_map<uint32_t, SDL_Texture*> _orderGlyphCache;

    struct TileUnitGroup {
        int topUnitIdx = -1;
        int unitCount = 0;
        bool hasActiveUnit = false;
    };
    std::unordered_map<int, TileUnitGroup> _tileGroups;
    std::unordered_set<int> _colonyTileIndices;
};

} // namespace Viceroy