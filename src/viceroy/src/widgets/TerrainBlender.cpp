#include "TerrainBlender.h"
#include "rendering/TileRenderer.h"

#include "GameState.h"
#include "AssetManager.h"
#include "colonize/Palette.h"
#include "colonize/PhysSprites.h"
#include "colonize/SpriteSheet.h"
#include "colonize/Map.h"

#include <algorithm>
#include <vector>
#include <utility>

namespace Viceroy {

TerrainBlender::~TerrainBlender() {
    clearCache();
}

TerrainBlender::TerrainBlender(TerrainBlender&& other) noexcept
    : _blendTextureCache(std::move(other._blendTextureCache)),
      _shorelineTextureCache(std::move(other._shorelineTextureCache)),
      _cycledBlendKeys(std::move(other._cycledBlendKeys)),
      _cycledShorelineKeys(std::move(other._cycledShorelineKeys)),
      _cachedWaterCycleGeneration(other._cachedWaterCycleGeneration) {
    other._blendTextureCache.clear();
    other._shorelineTextureCache.clear();
    other._cycledBlendKeys.clear();
    other._cycledShorelineKeys.clear();
    other._cachedWaterCycleGeneration = 0;
}

TerrainBlender& TerrainBlender::operator=(TerrainBlender&& other) noexcept {
    if (this != &other) {
        clearCache();
        _blendTextureCache = std::move(other._blendTextureCache);
        _shorelineTextureCache = std::move(other._shorelineTextureCache);
        _cycledBlendKeys = std::move(other._cycledBlendKeys);
        _cycledShorelineKeys = std::move(other._cycledShorelineKeys);
        _cachedWaterCycleGeneration = other._cachedWaterCycleGeneration;
        other._blendTextureCache.clear();
        other._shorelineTextureCache.clear();
        other._cycledBlendKeys.clear();
        other._cycledShorelineKeys.clear();
        other._cachedWaterCycleGeneration = 0;
    }
    return *this;
}

void TerrainBlender::clearCache() {
    for (auto& [key, texture] : _blendTextureCache) {
        if (texture) {
            SDL_DestroyTexture(texture);
        }
    }
    _blendTextureCache.clear();
    _cycledBlendKeys.clear();

    for (auto& [key, texture] : _shorelineTextureCache) {
        if (texture) {
            SDL_DestroyTexture(texture);
        }
    }
    _shorelineTextureCache.clear();
    _cycledShorelineKeys.clear();
    _cachedWaterCycleGeneration = 0;
}

void TerrainBlender::syncWaterColorCycle(const AssetManager& assetManager) {
    const uint64_t curGen = assetManager.getWaterColorCycleGeneration();
    if (curGen == _cachedWaterCycleGeneration) {
        return;
    }

    for (uint64_t key : _cycledBlendKeys) {
        auto it = _blendTextureCache.find(key);
        if (it != _blendTextureCache.end()) {
            if (it->second) {
                SDL_DestroyTexture(it->second);
            }
            _blendTextureCache.erase(it);
        }
    }
    _cycledBlendKeys.clear();

    for (uint64_t key : _cycledShorelineKeys) {
        auto it = _shorelineTextureCache.find(key);
        if (it != _shorelineTextureCache.end()) {
            if (it->second) {
                SDL_DestroyTexture(it->second);
            }
            _shorelineTextureCache.erase(it);
        }
    }
    _cycledShorelineKeys.clear();
    _cachedWaterCycleGeneration = curGen;
}

int TerrainBlender::getBaseTerrainType(uint8_t terrainByte, int tileY, int mapHeight) {
    if (TileRenderer::isArcticTile(terrainByte, tileY, mapHeight)) {
        return 9; // Arctic
    }
    const bool isWater = (terrainByte & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isWater) {
        return -1;
    }
    int baseTile = terrainByte & Colonize::TerrainFeature::TerrainTypeMask;
    if (baseTile == 1) {
        const bool hasForest = (terrainByte & Colonize::TerrainFeature::LightForest) != 0 ||
                               (terrainByte & Colonize::TerrainFeature::HeavyForest) != 0;
        if (hasForest) {
            baseTile = 8; // Cacti
        }
    }
    return baseTile;
}

int TerrainBlender::getAssignedLandTileIndex(uint8_t terrainByte, int tileY, int mapHeight) {
    if (tileY == 0 || tileY == mapHeight - 1) {
        return 9; // Arctic
    }
    int baseTile = terrainByte & Colonize::TerrainFeature::TerrainTypeMask;
    if (baseTile == 1) {
        const bool hasForest = (terrainByte & Colonize::TerrainFeature::LightForest) != 0 ||
                               (terrainByte & Colonize::TerrainFeature::HeavyForest) != 0;
        if (hasForest) {
            baseTile = 8; // Cacti
        }
    }
    return std::clamp(baseTile, 0, 9);
}

int TerrainBlender::getNeighborBlendTerrainType(const GameState& gameState, int /*fromTileX*/, int /*fromTileY*/,
                                               int neighborTileX, int neighborTileY, int centerType) {
    auto getTerrainByte = [&gameState](int x, int y) -> uint8_t {
        if (x < 0 || x >= gameState.getMapWidth() || y < 0 || y >= gameState.getMapHeight()) {
            return 0xFF;
        }
        return gameState.getTile(0, x, y).full;
    };

    if (neighborTileX < 0 || neighborTileX >= gameState.getMapWidth() ||
        neighborTileY < 0 || neighborTileY >= gameState.getMapHeight()) {
        if (neighborTileY < 0 || neighborTileY >= gameState.getMapHeight()) {
            return (centerType != 9) ? 9 : -1; // Arctic at top/bottom map edges
        }
        return -1;
    }

    const uint8_t neighborTerrain = getTerrainByte(neighborTileX, neighborTileY);
    const bool isNeighborArctic = TileRenderer::isArcticTile(neighborTerrain, neighborTileY, gameState.getMapHeight());
    const bool isNeighborWater = !isNeighborArctic && ((neighborTerrain & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea);

    if (isNeighborWater) {
        return -1;
    }

    // Direct land neighbor
    const int neighborType = getBaseTerrainType(neighborTerrain, neighborTileY, gameState.getMapHeight());
    return (neighborType != centerType) ? neighborType : -1;
}

void TerrainBlender::renderTerrainBlendingToMaster(SDL_Renderer* renderer, AssetManager& assetManager,
                                                   const GameState& gameState, int tileX, int tileY,
                                                   const Colonize::SpriteSheet* physSpriteData,
                                                   const Colonize::SpriteSheet* terrainSpriteData,
                                                   const SDL_Rect* customDstRect) {
    if (!physSpriteData || !terrainSpriteData) {
        return;
    }

    auto getTerrainByte = [&gameState](int x, int y) -> uint8_t {
        if (x < 0 || x >= gameState.getMapWidth() || y < 0 || y >= gameState.getMapHeight()) {
            return 0xFF;
        }
        return gameState.getTile(0, x, y).full;
    };

    const uint8_t centerTerrain = getTerrainByte(tileX, tileY);
    const bool isCenterWater = (centerTerrain & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    const bool isCenterArctic = TileRenderer::isArcticTile(centerTerrain, tileY, gameState.getMapHeight());
    // Only land tiles (and arctic) receive dithered land blending
    if (isCenterWater && !isCenterArctic) {
        return;
    }

    const int centerType = getBaseTerrainType(centerTerrain, tileY, gameState.getMapHeight());
    if (centerType < 0) {
        return;
    }

    SDL_Rect dstRect = customDstRect ? *customDstRect : SDL_Rect{tileX * 16, tileY * 16, 16, 16};

    static constexpr int dx[4] = {0, 1, 0, -1};
    static constexpr int dy[4] = {-1, 0, 1, 0};

    for (int dir = 0; dir < 4; ++dir) {
        const int neighborX = tileX + dx[dir];
        const int neighborY = tileY + dy[dir];
        const int neighborType = getNeighborBlendTerrainType(gameState, tileX, tileY, neighborX, neighborY, centerType);
        if (neighborType < 0) {
            continue;
        }

        const int neighborTileIndex = (neighborType == 9) ? 9 : neighborType;
        const int maskSpriteIndex = Colonize::PhysSpecial::BlendNorth + dir;

        SDL_Texture* texture = getBlendTexture(renderer, assetManager, neighborTileIndex, maskSpriteIndex,
                                               physSpriteData, terrainSpriteData);
        if (texture) {
            SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
        }
    }
}

SDL_Texture* TerrainBlender::getBlendTexture(SDL_Renderer* renderer, AssetManager& assetManager,
                                             int neighborTileIndex, int maskSpriteIndex,
                                             const Colonize::SpriteSheet* physSpriteData,
                                             const Colonize::SpriteSheet* terrainSpriteData) {
    if (!physSpriteData || !terrainSpriteData) {
        return nullptr;
    }
    if (neighborTileIndex < 0 || neighborTileIndex >= static_cast<int>(terrainSpriteData->getSpriteCount()) ||
        maskSpriteIndex < 0 || maskSpriteIndex >= static_cast<int>(physSpriteData->getSpriteCount())) {
        return nullptr;
    }

    syncWaterColorCycle(assetManager);

    const uint64_t key = (static_cast<uint64_t>(neighborTileIndex) << 16) |
                         static_cast<uint64_t>(maskSpriteIndex);

    auto it = _blendTextureCache.find(key);
    if (it != _blendTextureCache.end()) {
        return it->second;
    }

    const Colonize::Palette* terrainPalette = nullptr;
    if (terrainSpriteData->hasPalette()) {
        terrainPalette = &terrainSpriteData->getPalette();
    } else if (assetManager.getDefaultPalette()) {
        terrainPalette = assetManager.getDefaultPalette().get();
    }
    if (!terrainPalette) {
        return nullptr;
    }

    const Colonize::Palette effectiveTerrainPalette = assetManager.getEffectiveMapPalette(terrainPalette);
    const auto& maskSprite = physSpriteData->getSprite(static_cast<size_t>(maskSpriteIndex));
    const auto& terrainSprite = terrainSpriteData->getSprite(static_cast<size_t>(neighborTileIndex));
    const auto& maskPixels = maskSprite.getPixels();
    const auto& terrainPixels = terrainSprite.getPixels();
    const int width = maskSprite.getWidth();
    const int height = maskSprite.getHeight();
    bool usedCycledColor = false;

    SDL_Surface* surface = SDL_CreateRGBSurface(0, width, height, 32,
        0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
    if (surface) {
        uint8_t* surfaceBytes = static_cast<uint8_t*>(surface->pixels);
        const int pitch = surface->pitch;
        for (int py = 0; py < height; ++py) {
            uint32_t* row = reinterpret_cast<uint32_t*>(surfaceBytes + py * pitch);
            for (int px = 0; px < width; ++px) {
                const size_t index = static_cast<size_t>(py * width + px);
                if (index >= maskPixels.size() || index >= terrainPixels.size()) {
                    break;
                }
                const uint8_t alpha = (maskPixels[index] == 0) ? 255 : 0;
                const uint8_t palIdx = terrainPixels[index];
                if (alpha > 0 && assetManager.isWaterCycleIndex(palIdx)) {
                    usedCycledColor = true;
                }
                const auto color = effectiveTerrainPalette.getColor(palIdx);
                row[px] = color.r | (color.g << 8) | (color.b << 16) | (static_cast<uint32_t>(alpha) << 24);
            }
        }

        SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
        SDL_FreeSurface(surface);
        if (texture) {
            SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
            _blendTextureCache[key] = texture;
            if (usedCycledColor) {
                _cycledBlendKeys.insert(key);
            }
            return texture;
        }
    }
    return nullptr;
}

void TerrainBlender::renderFogOfWarBlendingToMaster(SDL_Renderer* renderer, AssetManager& assetManager,
                                                    const GameState& gameState, int tileX, int tileY,
                                                    uint8_t playerMask,
                                                    const Colonize::SpriteSheet* physSpriteData,
                                                    const Colonize::SpriteSheet* terrainSpriteData,
                                                    const SDL_Rect* customDstRect) {
    if (!physSpriteData || !terrainSpriteData) {
        return;
    }

    SDL_Rect dstRect = customDstRect ? *customDstRect : SDL_Rect{tileX * 16, tileY * 16, 16, 16};

    static constexpr int dx[4] = {0, 1, 0, -1};
    static constexpr int dy[4] = {-1, 0, 1, 0};

    for (int dir = 0; dir < 4; ++dir) {
        const int neighborX = tileX + dx[dir];
        const int neighborY = tileY + dy[dir];
        if (neighborX < 0 || neighborX >= gameState.getMapWidth() ||
            neighborY < 0 || neighborY >= gameState.getMapHeight()) {
            continue;
        }

        const uint8_t neighborVis = gameState.getTile(3, neighborX, neighborY).full;
        if ((neighborVis & playerMask) == 0) {
            continue; // Neighbor is in Fog of War: do not blend
        }

        // Neighbor is visible: blend neighbor's terrain onto this Fog of War edge
        const uint8_t neighborTerrain = gameState.getTile(0, neighborX, neighborY).full;
        const int neighborTileIndex = TileRenderer::getTerrainTileIndex(neighborTerrain, neighborY, gameState.getMapHeight());
        const int maskSpriteIndex = Colonize::PhysSpecial::BlendNorth + dir;

        SDL_Texture* texture = getBlendTexture(renderer, assetManager, neighborTileIndex, maskSpriteIndex,
                                               physSpriteData, terrainSpriteData);
        if (texture) {
            SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
        }
    }
}

void TerrainBlender::renderShorelinesToMaster(SDL_Renderer* renderer, AssetManager& assetManager,
                                              const GameState& gameState, int tileX, int tileY,
                                              const CachedSpriteSheet& physTextures,
                                              const Colonize::SpriteSheet* physSpriteData,
                                              const Colonize::SpriteSheet* terrainSpriteData,
                                              const SDL_Rect* customDstRect) {
    if (!physSpriteData || !terrainSpriteData) {
        return;
    }

    syncWaterColorCycle(assetManager);

    auto getTerrainByte = [&gameState](int x, int y) -> uint8_t {
        if (x < 0 || x >= gameState.getMapWidth() || y < 0 || y >= gameState.getMapHeight()) {
            return 0xFF;
        }
        return gameState.getTile(0, x, y).full;
    };

    const uint8_t tile = getTerrainByte(tileX, tileY);
    const bool isWater = (tile & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    const bool isArctic = TileRenderer::isArcticTile(tile, tileY, gameState.getMapHeight());
    if (!isWater || isArctic) {
        return;
    }

    const Colonize::Palette* terrainPalette = nullptr;
    const Colonize::Palette* physPalette = nullptr;
    if (terrainSpriteData->hasPalette()) {
        terrainPalette = &terrainSpriteData->getPalette();
    } else if (assetManager.getDefaultPalette()) {
        terrainPalette = assetManager.getDefaultPalette().get();
    }
    if (physSpriteData->hasPalette()) {
        physPalette = &physSpriteData->getPalette();
    } else if (assetManager.getDefaultPalette()) {
        physPalette = assetManager.getDefaultPalette().get();
    }
    if (!terrainPalette || !physPalette) {
        return;
    }

    const Colonize::Palette effectiveTerrainPalette = assetManager.getEffectiveMapPalette(terrainPalette);
    const Colonize::Palette effectivePhysPalette = assetManager.getEffectiveMapPalette(physPalette);

    const bool hasRiver = (tile & Colonize::TerrainFeature::River) != 0;
    const bool hasMajorRiver = (tile & Colonize::TerrainFeature::MajorRiver) == Colonize::TerrainFeature::MajorRiver;

    auto hasRiverAt = [&getTerrainByte](int x, int y) {
        const uint8_t riverTile = getTerrainByte(x, y);
        const bool isLand = (riverTile & Colonize::TerrainFeature::Sea) != Colonize::TerrainFeature::Sea;
        const bool hasAnyRiver = (riverTile & Colonize::TerrainFeature::River) != 0 ||
                                 (riverTile & Colonize::TerrainFeature::MajorRiver) == Colonize::TerrainFeature::MajorRiver;
        return isLand && hasAnyRiver;
    };

    auto getLandTerrain = [&getTerrainByte, &gameState](int x, int y) -> std::pair<bool, uint8_t> {
        if (y < 0 || y >= gameState.getMapHeight()) {
            return {true, 0};
        }
        if (x < 0 || x >= gameState.getMapWidth()) {
            return {false, 0};
        }

        const uint8_t landTile = getTerrainByte(x, y);
        const bool isArcticTile = TileRenderer::isArcticTile(landTile, y, gameState.getMapHeight());
        const bool isLand = isArcticTile || ((landTile & Colonize::TerrainFeature::Sea) != Colonize::TerrainFeature::Sea);
        return {isLand, landTile};
    };

    const auto [landN, terrainN] = getLandTerrain(tileX, tileY - 1);
    const auto [landS, terrainS] = getLandTerrain(tileX, tileY + 1);
    const auto [landE, terrainE] = getLandTerrain(tileX + 1, tileY);
    const auto [landW, terrainW] = getLandTerrain(tileX - 1, tileY);
    const auto [landNE, terrainNE] = getLandTerrain(tileX + 1, tileY - 1);
    const auto [landNW, terrainNW] = getLandTerrain(tileX - 1, tileY - 1);
    const auto [landSE, terrainSE] = getLandTerrain(tileX + 1, tileY + 1);
    const auto [landSW, terrainSW] = getLandTerrain(tileX - 1, tileY + 1);
    if (!landN && !landS && !landE && !landW && !landNE && !landNW && !landSE && !landSW) {
        return;
    }

    const int screenX = customDstRect ? customDstRect->x : tileX * 16;
    const int screenY = customDstRect ? customDstRect->y : tileY * 16;
    const int tileScreenWidth = customDstRect ? customDstRect->w : 16;
    const int tileScreenHeight = customDstRect ? customDstRect->h : 16;
    const int halfWidth = tileScreenWidth / 2;
    const int halfHeight = tileScreenHeight / 2;

    int riverMouthSprite = -1;
    if (hasRiver || hasMajorRiver) {
        if (landN && hasRiverAt(tileX, tileY - 1)) {
            riverMouthSprite = hasMajorRiver ? Colonize::PhysRiverMouth::BigNorth : Colonize::PhysRiverMouth::SmallNorth;
        } else if (landS && hasRiverAt(tileX, tileY + 1)) {
            riverMouthSprite = hasMajorRiver ? Colonize::PhysRiverMouth::BigSouth : Colonize::PhysRiverMouth::SmallSouth;
        } else if (landE && hasRiverAt(tileX + 1, tileY)) {
            riverMouthSprite = hasMajorRiver ? Colonize::PhysRiverMouth::BigEast : Colonize::PhysRiverMouth::SmallEast;
        } else if (landW && hasRiverAt(tileX - 1, tileY)) {
            riverMouthSprite = hasMajorRiver ? Colonize::PhysRiverMouth::BigWest : Colonize::PhysRiverMouth::SmallWest;
        }
    }

    auto renderCoveWithMask = [&](int spriteIndex, uint8_t landTerrain, int landTerrainY,
                                  uint8_t blendTerrain, int blendTerrainY, int blendDirection) {
        if (spriteIndex < 0 || spriteIndex >= static_cast<int>(physSpriteData->getSpriteCount())) {
            return false;
        }
        const int mapH = gameState.getMapHeight();
        const int landTileIndex = getAssignedLandTileIndex(landTerrain, landTerrainY, mapH);
        if (landTileIndex < 0 || landTileIndex >= static_cast<int>(terrainSpriteData->getSpriteCount())) {
            return false;
        }

        const int landType = getBaseTerrainType(landTerrain, landTerrainY, mapH);
        const int blendType = getBaseTerrainType(blendTerrain, blendTerrainY, mapH);
        bool needsBlend = (landType >= 0 && blendType >= 0 && landType != blendType);
        int blendTileIndex = -1;
        int maskSpriteIndex = -1;
        if (needsBlend) {
            blendTileIndex = getAssignedLandTileIndex(blendTerrain, blendTerrainY, mapH);
            maskSpriteIndex = Colonize::PhysSpecial::BlendNorth + blendDirection;
        }

        const uint64_t key = (static_cast<uint64_t>(spriteIndex) << 32) |
                             (static_cast<uint64_t>(landTileIndex) << 16) |
                             (needsBlend ? ((1ULL << 15) | (static_cast<uint64_t>(blendTileIndex) << 8) | static_cast<uint64_t>(blendDirection)) : 0ULL);

        SDL_Texture* texture = nullptr;
        auto it = _shorelineTextureCache.find(key);
        if (it != _shorelineTextureCache.end()) {
            texture = it->second;
        } else {
            const auto& coveSprite = physSpriteData->getSprite(static_cast<size_t>(spriteIndex));
            const auto& covePixels = coveSprite.getPixels();
            const auto& landSprite = terrainSpriteData->getSprite(static_cast<size_t>(landTileIndex));
            const auto& landPixels = landSprite.getPixels();
            const int spriteWidth = coveSprite.getWidth();
            const int spriteHeight = coveSprite.getHeight();

            const std::vector<uint8_t>* blendTerrainPixels = nullptr;
            const std::vector<uint8_t>* blendMaskPixels = nullptr;
            if (needsBlend && blendTileIndex >= 0 && blendTileIndex < static_cast<int>(terrainSpriteData->getSpriteCount()) &&
                maskSpriteIndex >= 0 && maskSpriteIndex < static_cast<int>(physSpriteData->getSpriteCount())) {
                blendTerrainPixels = &terrainSpriteData->getSprite(static_cast<size_t>(blendTileIndex)).getPixels();
                blendMaskPixels = &physSpriteData->getSprite(static_cast<size_t>(maskSpriteIndex)).getPixels();
            } else {
                needsBlend = false;
            }

            SDL_Surface* surface = SDL_CreateRGBSurface(0, spriteWidth, spriteHeight, 32,
                0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
            if (surface) {
                bool usedCycledColor = false;
                uint8_t* surfaceBytes = static_cast<uint8_t*>(surface->pixels);
                const int pitch = surface->pitch;
                for (int py = 0; py < spriteHeight; ++py) {
                    uint32_t* row = reinterpret_cast<uint32_t*>(surfaceBytes + py * pitch);
                    for (int px = 0; px < spriteWidth; ++px) {
                        const size_t pixelIndex = static_cast<size_t>(py * spriteWidth + px);
                        const uint8_t paletteIndex = covePixels[pixelIndex];
                        if (paletteIndex == 255) {
                            const int sampleX = std::min(px, landSprite.getWidth() - 1);
                            const int sampleY = std::min(py, landSprite.getHeight() - 1);
                            const size_t sampleIndex = static_cast<size_t>(sampleY * landSprite.getWidth() + sampleX);
                            uint8_t chosenIdx = landPixels[sampleIndex];
                            if (needsBlend && sampleIndex < blendTerrainPixels->size() && sampleIndex < blendMaskPixels->size() &&
                                (*blendMaskPixels)[sampleIndex] == 0) {
                                chosenIdx = (*blendTerrainPixels)[sampleIndex];
                            }
                            if (assetManager.isWaterCycleIndex(chosenIdx)) {
                                usedCycledColor = true;
                            }
                            const auto color = effectiveTerrainPalette.getColor(chosenIdx);
                            row[px] = color.r | (color.g << 8) | (color.b << 16) | (0xFFu << 24);
                        } else {
                            if (assetManager.isWaterCycleIndex(paletteIndex)) {
                                usedCycledColor = true;
                            }
                            const auto color = effectivePhysPalette.getColor(paletteIndex);
                            row[px] = color.r | (color.g << 8) | (color.b << 16) | (0xFFu << 24);
                        }
                    }
                }

                texture = SDL_CreateTextureFromSurface(renderer, surface);
                SDL_FreeSurface(surface);
                if (texture) {
                    _shorelineTextureCache[key] = texture;
                    if (usedCycledColor) {
                        _cycledShorelineKeys.insert(key);
                    }
                }
            }
        }

        if (!texture) {
            return false;
        }

        SDL_Rect dstRect{screenX, screenY, tileScreenWidth, tileScreenHeight};
        SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
        return true;
    };

    bool renderedCove = false;
    if (landN && landNW && landW && !landS && !landE) {
        renderedCove = renderCoveWithMask(Colonize::PhysMisc::CoveSE, terrainW, tileY, terrainN, tileY - 1, 0);
    } else if (landN && landNE && landE && !landS && !landW) {
        renderedCove = renderCoveWithMask(Colonize::PhysMisc::CoveSW, terrainE, tileY, terrainN, tileY - 1, 0);
    } else if (landS && landSW && landW && !landN && !landE) {
        renderedCove = renderCoveWithMask(Colonize::PhysMisc::CoveNE, terrainW, tileY, terrainS, tileY + 1, 2);
    } else if (landS && landSE && landE && !landN && !landW) {
        renderedCove = renderCoveWithMask(Colonize::PhysMisc::CoveNW, terrainE, tileY, terrainS, tileY + 1, 2);
    }

    if (renderedCove) {
        if (riverMouthSprite >= 0) {
            SDL_Texture* texture = physTextures.getSprite(static_cast<size_t>(riverMouthSprite));
            if (texture) {
                SDL_Rect dstRect{screenX, screenY, tileScreenWidth, tileScreenHeight};
                SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
            }
        }
        return;
    }

    auto renderCornerWithMask = [&](int spriteIndex, int cornerX, int cornerY, int cornerWidth, int cornerHeight,
                                    uint8_t landTerrain, int landTerrainY, int sampleOffsetX, int sampleOffsetY) {
        if (spriteIndex < 0 || spriteIndex >= static_cast<int>(physSpriteData->getSpriteCount())) {
            return;
        }
        const int landTileIndex = getAssignedLandTileIndex(landTerrain, landTerrainY, gameState.getMapHeight());
        if (landTileIndex < 0 || landTileIndex >= static_cast<int>(terrainSpriteData->getSpriteCount())) {
            SDL_Texture* texture = physTextures.getSprite(static_cast<size_t>(spriteIndex));
            if (texture) {
                SDL_Rect dstRect{screenX + cornerX, screenY + cornerY, cornerWidth, cornerHeight};
                SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
            }
            return;
        }

        const uint64_t key = (static_cast<uint64_t>(spriteIndex) << 48) |
                             (static_cast<uint64_t>(landTileIndex) << 32) |
                             (static_cast<uint64_t>(sampleOffsetX) << 16) |
                             static_cast<uint64_t>(sampleOffsetY);

        SDL_Texture* texture = nullptr;
        auto it = _shorelineTextureCache.find(key);
        if (it != _shorelineTextureCache.end()) {
            texture = it->second;
        } else {
            const auto& shorelineSprite = physSpriteData->getSprite(static_cast<size_t>(spriteIndex));
            const auto& shorelinePixels = shorelineSprite.getPixels();
            const auto& landSprite = terrainSpriteData->getSprite(static_cast<size_t>(landTileIndex));
            const auto& landPixels = landSprite.getPixels();
            const int spriteWidth = shorelineSprite.getWidth();
            const int spriteHeight = shorelineSprite.getHeight();

            SDL_Surface* surface = SDL_CreateRGBSurface(0, spriteWidth, spriteHeight, 32,
                0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000);
            if (surface) {
                bool usedCycledColor = false;
                uint8_t* surfaceBytes = static_cast<uint8_t*>(surface->pixels);
                const int pitch = surface->pitch;
                for (int py = 0; py < spriteHeight; ++py) {
                    uint32_t* row = reinterpret_cast<uint32_t*>(surfaceBytes + py * pitch);
                    for (int px = 0; px < spriteWidth; ++px) {
                        const uint8_t paletteIndex = shorelinePixels[py * spriteWidth + px];
                        if (paletteIndex == 0) {
                            row[px] = 0; // Transparent - show water beneath
                        } else if (paletteIndex == 255) {
                            const int sampleX = std::clamp(sampleOffsetX + px, 0, landSprite.getWidth() - 1);
                            const int sampleY = std::clamp(sampleOffsetY + py, 0, landSprite.getHeight() - 1);
                            const uint8_t landPalIdx = landPixels[sampleY * landSprite.getWidth() + sampleX];
                            if (assetManager.isWaterCycleIndex(landPalIdx)) {
                                usedCycledColor = true;
                            }
                            const auto color = effectiveTerrainPalette.getColor(landPalIdx);
                            row[px] = color.r | (color.g << 8) | (color.b << 16) | (0xFFu << 24);
                        } else {
                            if (assetManager.isWaterCycleIndex(paletteIndex)) {
                                usedCycledColor = true;
                            }
                            const auto color = effectivePhysPalette.getColor(paletteIndex);
                            row[px] = color.r | (color.g << 8) | (color.b << 16) | (0xFFu << 24);
                        }
                    }
                }

                texture = SDL_CreateTextureFromSurface(renderer, surface);
                SDL_FreeSurface(surface);
                if (texture) {
                    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
                    _shorelineTextureCache[key] = texture;
                    if (usedCycledColor) {
                        _cycledShorelineKeys.insert(key);
                    }
                }
            }
        }

        if (texture) {
            SDL_Rect dstRect{screenX + cornerX, screenY + cornerY, cornerWidth, cornerHeight};
            SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
        }
    };

    // NW Quadrant (0, 0)
    {
        int spriteIndex = -1;
        uint8_t landTerrain = 0;
        int landTerrainY = tileY;
        int sampleOffX = 0, sampleOffY = 0;
        if (landN && landW) {
            spriteIndex = landNW ? Colonize::PhysShoreline::Corner2SE : Colonize::PhysShoreline::InnerSE;
            landTerrain = landNW ? terrainW : terrainN;
            landTerrainY = landNW ? tileY : tileY - 1;
            sampleOffX = 0;
            sampleOffY = landNW ? 0 : 8;
        } else if (landN) {
            spriteIndex = landNW ? Colonize::PhysShoreline::EW_SeaSouth : Colonize::PhysShoreline::ExtendSouth;
            landTerrain = terrainN;
            landTerrainY = tileY - 1;
            sampleOffX = 0;
            sampleOffY = 8;
        } else if (landW) {
            spriteIndex = landNW ? Colonize::PhysShoreline::NS_SeaEast : Colonize::PhysShoreline::ExtendEast;
            landTerrain = terrainW;
            sampleOffX = 0;
            sampleOffY = 0;
        } else if (landNW) {
            spriteIndex = Colonize::PhysShoreline::CornerSE;
            landTerrain = terrainNW;
            landTerrainY = tileY - 1;
            sampleOffX = 8;
            sampleOffY = 8;
        }
        if (spriteIndex >= 0) {
            renderCornerWithMask(spriteIndex, 0, 0, halfWidth, halfHeight, landTerrain, landTerrainY, sampleOffX, sampleOffY);
        }
    }

    // NE Quadrant (8, 0)
    {
        int spriteIndex = -1;
        uint8_t landTerrain = 0;
        int landTerrainY = tileY;
        int sampleOffX = 0, sampleOffY = 0;
        if (landN && landE) {
            spriteIndex = landNE ? Colonize::PhysShoreline::Corner2SW : Colonize::PhysShoreline::InnerSW;
            landTerrain = landNE ? terrainE : terrainN;
            landTerrainY = landNE ? tileY : tileY - 1;
            sampleOffX = 8;
            sampleOffY = 0;
        } else if (landN) {
            spriteIndex = landNE ? Colonize::PhysShoreline::EW_SeaSouth3 : Colonize::PhysShoreline::EW_SeaSouth2;
            landTerrain = terrainN;
            landTerrainY = tileY - 1;
            sampleOffX = 8;
            sampleOffY = 8;
        } else if (landE) {
            spriteIndex = landNE ? Colonize::PhysShoreline::NS_SeaWestBend : Colonize::PhysShoreline::NS_SeaWest2;
            landTerrain = terrainE;
            sampleOffX = 8;
            sampleOffY = 0;
        } else if (landNE) {
            spriteIndex = Colonize::PhysShoreline::CornerSW;
            landTerrain = terrainNE;
            landTerrainY = tileY - 1;
            sampleOffX = 0;
            sampleOffY = 8;
        }
        if (spriteIndex >= 0) {
            renderCornerWithMask(spriteIndex, halfWidth, 0, tileScreenWidth - halfWidth, halfHeight, landTerrain, landTerrainY, sampleOffX, sampleOffY);
        }
    }

    // SW Quadrant (0, 8)
    {
        int spriteIndex = -1;
        uint8_t landTerrain = 0;
        int landTerrainY = tileY;
        int sampleOffX = 0, sampleOffY = 0;
        if (landS && landW) {
            spriteIndex = landSW ? Colonize::PhysShoreline::Corner2NE : Colonize::PhysShoreline::InnerNE;
            landTerrain = landSW ? terrainW : terrainS;
            landTerrainY = landSW ? tileY : tileY + 1;
            sampleOffX = 0;
            sampleOffY = landSW ? 8 : 0;
        } else if (landS) {
            spriteIndex = landSW ? Colonize::PhysShoreline::EW_SeaNorth : Colonize::PhysShoreline::ExtendNorth;
            landTerrain = terrainS;
            landTerrainY = tileY + 1;
            sampleOffX = 0;
            sampleOffY = 0;
        } else if (landW) {
            spriteIndex = landSW ? Colonize::PhysShoreline::NS_SeaEast2 : Colonize::PhysShoreline::ExtendEast;
            landTerrain = terrainW;
            sampleOffX = 0;
            sampleOffY = 8;
        } else if (landSW) {
            spriteIndex = Colonize::PhysShoreline::CornerNE;
            landTerrain = terrainSW;
            landTerrainY = tileY + 1;
            sampleOffX = 8;
            sampleOffY = 0;
        }
        if (spriteIndex >= 0) {
            renderCornerWithMask(spriteIndex, 0, halfHeight, halfWidth, tileScreenHeight - halfHeight, landTerrain, landTerrainY, sampleOffX, sampleOffY);
        }
    }

    // SE Quadrant (8, 8)
    {
        int spriteIndex = -1;
        uint8_t landTerrain = 0;
        int landTerrainY = tileY;
        int sampleOffX = 0, sampleOffY = 0;
        if (landS && landE) {
            spriteIndex = landSE ? Colonize::PhysShoreline::Corner2NW : Colonize::PhysShoreline::InnerNW;
            landTerrain = landSE ? terrainE : terrainS;
            landTerrainY = landSE ? tileY : tileY + 1;
            sampleOffX = 8;
            sampleOffY = 8;
        } else if (landS) {
            spriteIndex = landSE ? Colonize::PhysShoreline::EW_SeaNorth3 : Colonize::PhysShoreline::EW_SeaNorth2;
            landTerrain = terrainS;
            landTerrainY = tileY + 1;
            sampleOffX = 8;
            sampleOffY = 0;
        } else if (landE) {
            spriteIndex = landSE ? Colonize::PhysShoreline::NS_SeaWest2 : Colonize::PhysShoreline::ExtendWest;
            landTerrain = terrainE;
            sampleOffX = 8;
            sampleOffY = 8;
        } else if (landSE) {
            spriteIndex = Colonize::PhysShoreline::CornerNW;
            landTerrain = terrainSE;
            landTerrainY = tileY + 1;
            sampleOffX = 0;
            sampleOffY = 0;
        }
        if (spriteIndex >= 0) {
            renderCornerWithMask(spriteIndex, halfWidth, halfHeight, tileScreenWidth - halfWidth, tileScreenHeight - halfHeight, landTerrain, landTerrainY, sampleOffX, sampleOffY);
        }
    }

    if (riverMouthSprite >= 0) {
        SDL_Texture* texture = physTextures.getSprite(static_cast<size_t>(riverMouthSprite));
        if (texture) {
            SDL_Rect dstRect{screenX, screenY, tileScreenWidth, tileScreenHeight};
            SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
        }
    }
}

} // namespace Viceroy
