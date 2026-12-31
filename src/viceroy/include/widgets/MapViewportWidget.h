#pragma once

#include "GameState.h"
#include "AssetManager.h"
#include "MapCameraController.h"
#include "RoadRenderer.h"
#include "TerrainBlender.h"
#include "rendering/UnitRenderer.h"

#include "colonize/SpriteSheet.h"

#include <SDL2/SDL.h>

#include <memory>
#include <string>
#include <vector>
#include <array>
#include <unordered_map>
#include <unordered_set>

namespace Viceroy {
class FontManager;
class Screen;

class MapViewportWidget {
public:
    static constexpr int kViewportX = MapCameraController::kViewportX;
    static constexpr int kViewportY = MapCameraController::kViewportY;
    static constexpr int kViewportWidth = MapCameraController::kViewportWidth;
    static constexpr int kViewportHeight = MapCameraController::kViewportHeight;

    static MapViewportWidget& getDefaultViewport();

    explicit MapViewportWidget(Screen& screen);
    MapViewportWidget();
    ~MapViewportWidget();

    // Non-copyable
    MapViewportWidget(const MapViewportWidget&) = delete;
    MapViewportWidget& operator=(const MapViewportWidget&) = delete;

    Screen& getScreen() const { return _screen; }

    void bindGameState(GameState& gameState) { _gameState = &gameState; markMapDirty(); }
    void setAssetsPath(std::string assetsPath) { _assetsPath = std::move(assetsPath); }

    void initialize();
    void handleMouseMotion(int screenX, int screenY);
    void handleMouseLeave();
    void handleMouseWheel(int wheelDelta);
    void handleMouseClick(int screenX, int screenY);
    void handleRightClick(int screenX, int screenY);
    void nudgeScroll(int nativePixelsX, int nativePixelsY);
    void updateAutoScroll(float deltaTime);
    void updateZoom(float deltaTime);

    void render(SDL_Renderer* renderer = nullptr);
    [[deprecated("Use render(SDL_Renderer*) instead")]]
    void render(SDL_Renderer* renderer, AssetManager& assetManager, FontManager* fontManager = nullptr);

private:
    void renderImpl(SDL_Renderer* renderer, AssetManager& assetManager, FontManager* fontManager);
public:

    void changeZoomLevel(int newZoomLevel, int anchorScreenX, int anchorScreenY);
    void centerOnTile(int tileX, int tileY);
    void centerOnSelectedTile();
    void toggleHiddenTerrain() { _showHiddenTerrain = !_showHiddenTerrain; markMapDirty(); }
    void markMapDirty() { _mapDirty = true; }

    bool isShowingHiddenTerrain() const { return _showHiddenTerrain; }
    SDL_Point getSelectedTile() const { return _camera.getSelectedTile(); }
    void setSelectedTile(int tileX, int tileY) {
        const int mapW = _gameState ? static_cast<int>(_gameState->getMapWidth()) : Colonize::MAP_WIDTH;
        const int mapH = _gameState ? static_cast<int>(_gameState->getMapHeight()) : Colonize::MAP_HEIGHT;
        _camera.setSelectedTile(tileX, tileY, mapW, mapH);
    }
    SDL_Rect getViewportRect(int screenWidth, int screenHeight) const;
    float getScrollTileX() const { return _camera.getScrollTileX(); }
    float getScrollTileY() const { return _camera.getScrollTileY(); }
    float getVisibleTilesW() const;
    float getVisibleTilesH() const;
    int getNativeTileSize() const;
    float getEffectiveZoom() const;
    float getNativeTileSizeFloat() const;
    void clearTextureCaches();

    void resetSelectionBlink() { _camera.resetSelectionBlink(); }
    uint32_t getSelectionBlinkBaseTime() const { return _camera.getSelectionBlinkBaseTime(); }
    bool isSelectionBlinkVisible() const { return _camera.isSelectionBlinkVisible(); }
    bool isSelectionBlinkVisible(uint32_t currentTicks) const { return _camera.isSelectionBlinkVisible(currentTicks); }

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

    MapCameraController& getCameraController() { return _camera; }
    const MapCameraController& getCameraController() const { return _camera; }
    TerrainBlender& getTerrainBlender() { return _terrainBlender; }
    const TerrainBlender& getTerrainBlender() const { return _terrainBlender; }
    bool screenPointToMapTile(int screenX, int screenY, int& tileX, int& tileY) const;

    void setUnitRenderOverride(const std::vector<Colonize::UnitData>* units) {
        _unitRenderOverride = units;
    }
    void setAnimatingUnit(int unitIndex, float tileX, float tileY) {
        _animatingUnitIdx = unitIndex;
        _animatingUnitTileX = tileX;
        _animatingUnitTileY = tileY;
        _hasAnimatingSnapshot = false;
    }
    void setAnimatingUnitSnapshot(const Colonize::UnitData& unit, float tileX, float tileY, int hiddenUnitIdx = -1) {
        _animatingUnitIdx = hiddenUnitIdx;
        _animatingUnitTileX = tileX;
        _animatingUnitTileY = tileY;
        _animatingUnitSnapshot = unit;
        _hasAnimatingSnapshot = true;
    }
    void clearAnimatingUnit() {
        _animatingUnitIdx = -1;
        _hasAnimatingSnapshot = false;
    }
    bool isUnitAnimating() const { return _animatingUnitIdx >= 0 || _hasAnimatingSnapshot; }
    int getAnimatingUnitIndex() const { return _animatingUnitIdx; }
    void ensureMoveVisibleInViewport(int fromX, int fromY, int toX, int toY);

private:
    GameState& gameState();
    const GameState& gameState() const;
    void clampScroll();
    void syncViewportState();
    void syncCameraViewportMetrics(SDL_Renderer* renderer = nullptr) const;
    bool ensureMapRenderAssetsLoaded(AssetManager& assetManager);
    int getBaseTerrainType(uint8_t terrainByte, int tileY = -1) const;
    int getAssignedLandTileIndex(uint8_t terrainByte, int tileY = -1) const;
    int getNeighborBlendTerrainType(int fromTileX, int fromTileY, int neighborTileX, int neighborTileY, int centerType) const;
    uint8_t getTerrainByte(int tileX, int tileY) const;
    uint8_t getLayer1Byte(int tileX, int tileY) const;
    int getTerrainTileIndex(uint8_t terrainByte, int tileY) const;

    void buildMasterMapTexture(SDL_Renderer* renderer, AssetManager& assetManager);
    void renderTileBaseAndFeaturesToMaster(SDL_Renderer* renderer, AssetManager& assetManager,
                                           const CachedSpriteSheet& terrain, const CachedSpriteSheet* phys,
                                           int tileX, int tileY);
    void renderIndianVillageAtIndexToMaster(SDL_Renderer* renderer, const CachedSpriteSheet& iconTextures,
                                            size_t villageIndex, int humanNation,
                                            const Colonize::GameData* gd, const Colonize::Palette* pal);
    void renderColonyToMaster(SDL_Renderer* renderer, const CachedSpriteSheet& iconTextures,
                              const Colonize::ColonyData& col);
    void renderFogOfWarTileToMaster(SDL_Renderer* renderer, AssetManager& assetManager,
                                    SDL_Texture* fowSprite, int tileX, int tileY, uint8_t playerMask);
    bool computeTileHasCycling(int tileX, int tileY, const CachedSpriteSheet& terrain,
                               const CachedSpriteSheet* phys) const;
    void refreshVisibleCyclingTiles(SDL_Renderer* renderer, AssetManager& assetManager,
                                    int startTileX, int startTileY, int endTileX, int endTileY);
    void renderTerrainBlendingToMaster(SDL_Renderer* renderer, AssetManager& assetManager, int tileX, int tileY);
    void renderShorelinesToMaster(SDL_Renderer* renderer, AssetManager& assetManager, int tileX, int tileY, const CachedSpriteSheet& physTextures);
    void renderFogOfWarBlendingToMaster(SDL_Renderer* renderer, AssetManager& assetManager, int tileX, int tileY, uint8_t playerMask);
    void renderIndianVillagesToMaster(SDL_Renderer* renderer, const CachedSpriteSheet& iconTextures);
    void renderColoniesToMaster(SDL_Renderer* renderer, const CachedSpriteSheet& iconTextures);
    void renderColonyLabels(SDL_Renderer* renderer, FontManager* fontManager, const SDL_Rect& viewportRect, float scaleX, float scaleY);
    enum class UnitRenderPass {
        All,
        InactiveOnly,
        ActiveOnly
    };

    void renderUnits(SDL_Renderer* renderer, AssetManager& assetManager, FontManager* fontManager,
                     const SDL_Rect& viewportRect, float scaleX, float scaleY,
                     UnitRenderPass pass = UnitRenderPass::All);

    Screen& _screen;
    GameState* _gameState = nullptr;
    std::string _assetsPath;
    MapCameraController _camera;
    TerrainBlender _terrainBlender;

    std::shared_ptr<const Colonize::SpriteSheet> _terrainSpriteData;
    std::shared_ptr<const Colonize::SpriteSheet> _physSpriteData;
    std::shared_ptr<const Colonize::SpriteSheet> _iconsSpriteData;
    bool _showHiddenTerrain = false;

    SDL_Texture* _masterMapTexture = nullptr;
    int _masterMapWidth = 0;
    int _masterMapHeight = 0;
    bool _mapDirty = true;
    // Cache last-applied scale mode so we only call SDL_SetTextureScaleMode when
    // it actually changes. On Mesa+OpenGL, repeating the call every frame on a
    // SDL_TEXTUREACCESS_TARGET texture crashes inside GL_SetTextureScaleMode.
    int _lastScaleMode = -1;
    std::vector<uint8_t> _tileHasCycling;
    std::vector<uint64_t> _tileCycleGen;
    UnitRenderer _unitRenderer;

    struct TileUnitGroup {
        int topUnitIdx = -1;
        int unitCount = 0;
        bool hasActiveUnit = false;
    };
    std::unordered_map<int, TileUnitGroup> _tileGroups;
    std::unordered_set<int> _colonyTileIndices;

    const std::vector<Colonize::UnitData>* _unitRenderOverride = nullptr;
    int _animatingUnitIdx = -1;
    float _animatingUnitTileX = 0.0f;
    float _animatingUnitTileY = 0.0f;
    Colonize::UnitData _animatingUnitSnapshot{};
    bool _hasAnimatingSnapshot = false;

    mutable float _currentZoom = 0.0f;
    mutable float _targetZoom = 0.0f;
    mutable int _lastSyncedDiscreteZoom = -1;
    int _zoomAnchorX = -1;
    int _zoomAnchorY = -1;
};

} // namespace Viceroy