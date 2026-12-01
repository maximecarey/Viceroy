#pragma once

#include <SDL2/SDL.h>
#include <unordered_map>
#include <unordered_set>
#include <cstdint>
#include <memory>

namespace Colonize {
class SpriteSheet;
}

namespace Viceroy {
class GameState;
class AssetManager;
struct CachedSpriteSheet;

class TerrainBlender {
public:
    TerrainBlender() = default;
    ~TerrainBlender();

    // Non-copyable, movable
    TerrainBlender(const TerrainBlender&) = delete;
    TerrainBlender& operator=(const TerrainBlender&) = delete;
    TerrainBlender(TerrainBlender&&) noexcept;
    TerrainBlender& operator=(TerrainBlender&&) noexcept;

    void clearCache();

    static int getBaseTerrainType(uint8_t terrainByte, int tileY, int mapHeight);
    static int getAssignedLandTileIndex(uint8_t terrainByte, int tileY, int mapHeight);
    static int getNeighborBlendTerrainType(const GameState& gameState, int fromTileX, int fromTileY,
                                           int neighborTileX, int neighborTileY, int centerType);

    void renderTerrainBlendingToMaster(SDL_Renderer* renderer, AssetManager& assetManager,
                                       const GameState& gameState, int tileX, int tileY,
                                       const Colonize::SpriteSheet* physSpriteData,
                                       const Colonize::SpriteSheet* terrainSpriteData,
                                       const SDL_Rect* customDstRect = nullptr);

    void renderShorelinesToMaster(SDL_Renderer* renderer, AssetManager& assetManager,
                                  const GameState& gameState, int tileX, int tileY,
                                  const CachedSpriteSheet& physTextures,
                                  const Colonize::SpriteSheet* physSpriteData,
                                  const Colonize::SpriteSheet* terrainSpriteData,
                                  const SDL_Rect* customDstRect = nullptr);

    void renderFogOfWarBlendingToMaster(SDL_Renderer* renderer, AssetManager& assetManager,
                                        const GameState& gameState, int tileX, int tileY,
                                        uint8_t playerMask,
                                        const Colonize::SpriteSheet* physSpriteData,
                                        const Colonize::SpriteSheet* terrainSpriteData,
                                        const SDL_Rect* customDstRect = nullptr);

    SDL_Texture* getBlendTexture(SDL_Renderer* renderer, AssetManager& assetManager,
                                 int neighborTileIndex, int maskSpriteIndex,
                                 const Colonize::SpriteSheet* physSpriteData,
                                 const Colonize::SpriteSheet* terrainSpriteData);

private:
    void syncWaterColorCycle(const AssetManager& assetManager);

    std::unordered_map<uint64_t, SDL_Texture*> _blendTextureCache;
    std::unordered_map<uint64_t, SDL_Texture*> _shorelineTextureCache;
    std::unordered_set<uint64_t> _cycledBlendKeys;
    std::unordered_set<uint64_t> _cycledShorelineKeys;
    uint64_t _cachedWaterCycleGeneration = 0;
};

} // namespace Viceroy
