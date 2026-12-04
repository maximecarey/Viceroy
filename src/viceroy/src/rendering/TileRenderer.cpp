#include "rendering/TileRenderer.h"
#include "widgets/TerrainBlender.h"
#include "widgets/RoadRenderer.h"
#include "managers/AssetManager.h"
#include "game/GameState.h"
#include "colonize/SaveGame.h"
#include "colonize/Map.h"
#include "colonize/SpriteSheet.h"
#include "colonize/PhysSprites.h"
#include <algorithm>

namespace Viceroy {

namespace {

bool checkFeature(uint8_t terrainByte, uint8_t featureMask) {
    const bool isWater = (terrainByte & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isWater && featureMask != Colonize::TerrainFeature::River) {
        return false;
    }

    if (featureMask == Colonize::TerrainFeature::Mountain) {
        return (terrainByte & 0xA0) == 0xA0; // Hills (0x20) + Prominent (0x80)
    }

    if (featureMask == Colonize::TerrainFeature::Hills) {
        return (terrainByte & 0x20) != 0 && (terrainByte & 0x80) == 0;
    }

    if (featureMask == Colonize::TerrainFeature::MajorRiver) {
        return (terrainByte & 0xC0) == 0xC0;
    }

    if (featureMask == Colonize::TerrainFeature::River) {
        return (terrainByte & 0x40) != 0;
    }

    return (terrainByte & featureMask) != 0;
}

template <typename TileLookup, typename CoordCheck>
bool hasFeatureAtGeneric(TileLookup&& getTile0, CoordCheck&& isValidCoord, int tileX, int tileY, uint8_t featureMask) {
    if (!isValidCoord(tileX, tileY)) {
        return false;
    }
    const uint8_t terrainByte = getTile0(tileX, tileY);
    return checkFeature(terrainByte, featureMask);
}

template <typename TileLookup, typename CoordCheck>
std::vector<int> getPhysSpriteIndicesGeneric(TileLookup&& getTile0, CoordCheck&& isValidCoord, int tileX, int tileY) {
    std::vector<int> indices;
    if (!isValidCoord(tileX, tileY)) {
        return indices;
    }

    const uint8_t tile = getTile0(tileX, tileY);
    const bool isWater = (tile & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isWater) {
        return indices;
    }

    const int tileType = (tile & Colonize::TerrainFeature::TerrainTypeMask);
    const uint8_t forestBits = tile & Colonize::TerrainFeature::ForestMask;
    const bool hasForest = (forestBits == Colonize::TerrainFeature::LightForest || forestBits == Colonize::TerrainFeature::HeavyForest);
    const bool isMountain = (tile & 0xA0) == 0xA0;
    const bool isHill = (tile & 0x20) != 0 && (tile & 0x80) == 0;
    const bool isMajorRiver = (tile & 0xC0) == 0xC0;
    const bool hasRiver = (tile & 0x40) != 0 && !isMajorRiver;

    auto hasFeat = [&](int x, int y, uint8_t mask) {
        return hasFeatureAtGeneric(getTile0, isValidCoord, x, y, mask);
    };

    auto getConnections = [&](int x, int y, uint8_t featureMask) {
        uint8_t connections = 0;
        if (hasFeat(x + 1, y, featureMask)) connections |= Colonize::PhysConnection::East;
        if (hasFeat(x - 1, y, featureMask)) connections |= Colonize::PhysConnection::West;
        if (hasFeat(x, y + 1, featureMask)) connections |= Colonize::PhysConnection::South;
        if (hasFeat(x, y - 1, featureMask)) connections |= Colonize::PhysConnection::North;
        return connections;
    };

    const bool isDesertWithForest = (tileType == 1) && hasForest;
    if (hasForest && !isDesertWithForest) {
        auto hasForestAt = [&](int x, int y) {
            if (!isValidCoord(x, y)) {
                return false;
            }
            const uint8_t neighbor = getTile0(x, y);
            const uint8_t nForestBits = neighbor & Colonize::TerrainFeature::ForestMask;
            const bool neighborForest = (nForestBits == Colonize::TerrainFeature::LightForest || nForestBits == Colonize::TerrainFeature::HeavyForest);
            const bool isDesertCacti = (neighbor & Colonize::TerrainFeature::TerrainTypeMask) == 1 && neighborForest;
            return neighborForest && !isDesertCacti;
        };

        uint8_t forestConnections = 0;
        if (hasForestAt(tileX + 1, tileY)) forestConnections |= Colonize::PhysConnection::East;
        if (hasForestAt(tileX - 1, tileY)) forestConnections |= Colonize::PhysConnection::West;
        if (hasForestAt(tileX, tileY + 1)) forestConnections |= Colonize::PhysConnection::South;
        if (hasForestAt(tileX, tileY - 1)) forestConnections |= Colonize::PhysConnection::North;
        indices.push_back(Colonize::PhysBase::Forest + forestConnections);
    }

    if (isMountain) {
        indices.push_back(Colonize::PhysBase::Mountain + getConnections(tileX, tileY, Colonize::TerrainFeature::Mountain));
    } else if (isHill) {
        indices.push_back(Colonize::PhysBase::Hill + getConnections(tileX, tileY, Colonize::TerrainFeature::Hills));
    }

    if (isMajorRiver) {
        indices.push_back(Colonize::PhysBase::MajorRiver + getConnections(tileX, tileY, Colonize::TerrainFeature::MajorRiver));
    } else if (hasRiver) {
        indices.push_back(Colonize::PhysBase::SmallRiver + getConnections(tileX, tileY, Colonize::TerrainFeature::River));
    }

    return indices;
}

template <typename TileLookup>
int calculateResourceSprite(TileLookup&& getTile0, int mapWidth, int mapHeight, uint8_t terrainByte, uint8_t l1, uint8_t l2, uint8_t offsetByte, int tileX, int tileY) {
    const uint8_t forestBits = terrainByte & Colonize::TerrainFeature::ForestMask;
    const bool isWater = (forestBits == Colonize::TerrainFeature::Sea);
    const bool isForest = (forestBits == Colonize::TerrainFeature::LightForest || forestBits == Colonize::TerrainFeature::HeavyForest);
    const bool isDepleted = (l1 & 0x04) != 0;

    const int prime = (offsetByte != 0) ? (offsetByte & 0x0F) : 8;
    const int lcr = (offsetByte != 0) ? ((offsetByte >> 4) & 0x0F) : 7;

    // 1. Lost City Rumours (only on land)
    if (!isWater) {
        static const int rumorPatterns[4][4] = {
            {2, 19, 96, 113},
            {36, 53, 70, 87},
            {10, 27, 104, 121},
            {44, 61, 78, 95}
        };
        const int rVal = (tileX + 64 * lcr + 68 * prime + (tileY / 4) * 12) % 128;
        const int rowMod = tileY % 4;
        bool isRumor = false;
        for (int i = 0; i < 4; ++i) {
            if (rumorPatterns[rowMod][i] == rVal) {
                isRumor = true;
                break;
            }
        }
        if (isRumor) {
            const uint8_t explorer = (l2 >> 4) & 0x0F;
            if (explorer == 0x0F) {
                return Colonize::PhysSpecial::LostCityRumour; // Sprite 103
            }
        }
    }

    // 2. Prime Resources
    static const int primePatterns[4][8] = {
        {0, 10, 17, 27, 34, 40, 51, 57},
        {4, 14, 21, 31, 38, 44, 55, 61},
        {2, 8, 19, 25, 32, 42, 49, 59},
        {6, 12, 23, 29, 36, 46, 53, 63}
    };

    const int rowMod = tileY % 4;

    if (isForest) {
        const int fVal = (tileX + 4 * prime + (tileY / 4) * 12 + 60) % 64;
        bool isPrime = false;
        for (int i = 0; i < 8; ++i) {
            if (primePatterns[rowMod][i] == fVal) {
                isPrime = true;
                break;
            }
        }
        if (isPrime && !isDepleted) {
            const int baseType = terrainByte & Colonize::TerrainFeature::TerrainTypeMask;
            switch (baseType) {
                case 0: return Colonize::PhysResource::Deer;     // Tundra / Boreal (Game)
                case 1: return Colonize::PhysResource::Oasis;    // Desert / Scrub (Oasis)
                case 2: return Colonize::PhysResource::Fur;      // Plains / Mixed (Beaver/Fur)
                case 3: return Colonize::PhysResource::Deer;     // Prairie / Broadleaf (Game)
                case 4: return Colonize::PhysResource::Pine;     // Grassland / Conifer (Timber/Pine)
                case 5: return Colonize::PhysResource::Pine;     // Savannah / Tropical (Timber/Pine)
                case 6: return Colonize::PhysResource::IronOre;  // Marsh / Wetland (Minerals)
                case 7: return Colonize::PhysResource::IronOre;  // Swamp / Rainforest (Minerals)
                default: return -1;
            }
        }
    } else {
        const int uVal = (tileX + 4 * prime + (tileY / 4) * 12) % 64;
        bool isPrime = false;
        for (int i = 0; i < 8; ++i) {
            if (primePatterns[rowMod][i] == uVal) {
                isPrime = true;
                break;
            }
        }
        if (isPrime) {
            if (isWater) {
                if (isDepleted) {
                    return -1;
                }
                bool nearLand = false;
                for (int dy = -2; dy <= 2 && !nearLand; ++dy) {
                    for (int dx = -2; dx <= 2; ++dx) {
                        int nx = tileX + dx;
                        int ny = tileY + dy;
                        if (nx >= 1 && nx < mapWidth - 1 && ny >= 1 && ny < mapHeight - 1) {
                            uint8_t nTerrain = getTile0(nx, ny);
                            if ((nTerrain & Colonize::TerrainFeature::Sea) != Colonize::TerrainFeature::Sea) {
                                nearLand = true;
                                break;
                            }
                        }
                    }
                }
                if (nearLand) {
                    return Colonize::PhysResource::Fishery; // Sprite 96
                }
                return -1;
            }

            const bool isMountain = (terrainByte & 0xA0) == 0xA0;
            const bool isHill = (terrainByte & 0x20) != 0 && (terrainByte & 0x80) == 0;
            if (isMountain) {
                return isDepleted ? Colonize::PhysResource::SmallSilver : Colonize::PhysResource::BigSilver;
            }
            if (isHill) {
                return Colonize::PhysResource::IronOre;
            }

            if (isDepleted) {
                return -1;
            }

            const int baseType = terrainByte & Colonize::TerrainFeature::TerrainTypeMask;
            switch (baseType) {
                case 0: return Colonize::PhysResource::IronOre;    // Tundra (Minerals)
                case 1: return Colonize::PhysResource::Oasis;      // Desert (Oasis)
                case 2: return Colonize::PhysResource::Wheat;      // Plains (Wheat)
                case 3: return Colonize::PhysResource::Cotton;     // Prairie (Cotton)
                case 4: return Colonize::PhysResource::Tobacco;    // Grassland (Tobacco)
                case 5: return Colonize::PhysResource::SugarCane;  // Savannah (Sugar)
                case 6: return Colonize::PhysResource::IronOre;    // Marsh (Minerals)
                case 7: return Colonize::PhysResource::IronOre;    // Swamp (Minerals)
                default: return -1;
            }
        }
    }

    return -1;
}

} // anonymous namespace

bool TileRenderer::isArcticTile(uint8_t terrainByte, int tileY, int mapHeight) {
    if (tileY == 0 || tileY == mapHeight - 1) {
        return true;
    }
    return Colonize::isArcticTile(terrainByte);
}

int TileRenderer::getTerrainTileIndex(uint8_t terrainByte, int tileY, int mapHeight) {
    if (isArcticTile(terrainByte, tileY, mapHeight)) {
        return 9; // Arctic ice border or polar cap
    }

    const bool isSea = (terrainByte & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isSea) {
        const int seaType = terrainByte & Colonize::TerrainFeature::TerrainTypeMask;
        if (seaType == 2) {
            return 11; // Sea Lane
        }
        return 10; // Ocean Water
    }

    int baseTile = terrainByte & Colonize::TerrainFeature::TerrainTypeMask;
    if (baseTile == 1) {
        const bool hasForest = (terrainByte & Colonize::TerrainFeature::LightForest) != 0 ||
                               (terrainByte & Colonize::TerrainFeature::HeavyForest) != 0;
        if (hasForest) {
            baseTile = 8;
        }
    }

    return std::clamp(baseTile, 0, 11);
}

bool TileRenderer::hasFeatureAt(const GameState& gameState, int tileX, int tileY, uint8_t featureMask) {
    return hasFeatureAtGeneric(
        [&](int x, int y) { return gameState.getTile(0, x, y).full; },
        [&](int x, int y) { return x >= 0 && x < gameState.getMapWidth() && y >= 0 && y < gameState.getMapHeight(); },
        tileX, tileY, featureMask);
}

bool TileRenderer::hasFeatureAt(const Colonize::SaveGame& saveGame, int tileX, int tileY, uint8_t featureMask) {
    return hasFeatureAtGeneric(
        [&](int x, int y) { return saveGame.getTile(0, x, y).full; },
        [&](int x, int y) { return x >= 0 && x < saveGame.getMapWidth() && y >= 0 && y < saveGame.getMapHeight(); },
        tileX, tileY, featureMask);
}

bool TileRenderer::hasFeatureAt(const Colonize::Map& map, int tileX, int tileY, uint8_t featureMask) {
    return hasFeatureAtGeneric(
        [&](int x, int y) { return map.getTile(x, y); },
        [&](int x, int y) { return map.isValidCoord(x, y); },
        tileX, tileY, featureMask);
}

std::vector<int> TileRenderer::getPhysSpriteIndices(const GameState& gameState, int tileX, int tileY) {
    return getPhysSpriteIndicesGeneric(
        [&](int x, int y) { return gameState.getTile(0, x, y).full; },
        [&](int x, int y) { return x >= 0 && x < gameState.getMapWidth() && y >= 0 && y < gameState.getMapHeight(); },
        tileX, tileY);
}

std::vector<int> TileRenderer::getPhysSpriteIndices(const Colonize::SaveGame& saveGame, int tileX, int tileY) {
    return getPhysSpriteIndicesGeneric(
        [&](int x, int y) { return saveGame.getTile(0, x, y).full; },
        [&](int x, int y) { return x >= 0 && x < saveGame.getMapWidth() && y >= 0 && y < saveGame.getMapHeight(); },
        tileX, tileY);
}

std::vector<int> TileRenderer::getPhysSpriteIndices(const Colonize::Map& map, int tileX, int tileY) {
    return getPhysSpriteIndicesGeneric(
        [&](int x, int y) { return map.getTile(x, y); },
        [&](int x, int y) { return map.isValidCoord(x, y); },
        tileX, tileY);
}

int TileRenderer::getImprovementSpriteIndex(const Colonize::SaveGame& saveGame, int tileX, int tileY) {
    if (tileX < 0 || tileX >= saveGame.getMapWidth() || tileY < 0 || tileY >= saveGame.getMapHeight()) {
        return -1;
    }
    const uint8_t l1 = saveGame.getTile(1, tileX, tileY).full;
    const uint8_t l0 = saveGame.getTile(0, tileX, tileY).full;
    const bool isWater = (l0 & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isWater) {
        return -1;
    }

    const bool isImproved = (l1 & 0x40) != 0;
    if (!isImproved) {
        return -1;
    }

    const bool isMountain = (l0 & 0xA0) == 0xA0;
    const bool isHill = (l0 & 0x20) != 0 && (l0 & 0x80) == 0;
    if (isMountain || isHill) {
        return Colonize::PhysResource::SmallSilver;
    }

    const uint8_t forestBits = l0 & Colonize::TerrainFeature::ForestMask;
    const bool isForest = (forestBits == Colonize::TerrainFeature::LightForest || forestBits == Colonize::TerrainFeature::HeavyForest);
    if (!isForest) {
        return Colonize::PhysMisc::PlowedField;
    }

    return -1;
}

int TileRenderer::getImprovementSpriteIndex(const GameState& gameState, int tileX, int tileY) {
    if (tileX < 0 || tileX >= gameState.getMapWidth() || tileY < 0 || tileY >= gameState.getMapHeight()) {
        return -1;
    }
    const uint8_t l1 = gameState.getTile(1, tileX, tileY).full;
    const uint8_t l0 = gameState.getTile(0, tileX, tileY).full;
    const bool isWater = (l0 & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isWater) {
        return -1;
    }

    const bool isImproved = (l1 & 0x40) != 0;
    if (!isImproved) {
        return -1;
    }

    const bool isMountain = (l0 & 0xA0) == 0xA0;
    const bool isHill = (l0 & 0x20) != 0 && (l0 & 0x80) == 0;
    if (isMountain || isHill) {
        return Colonize::PhysResource::SmallSilver;
    }

    const uint8_t forestBits = l0 & Colonize::TerrainFeature::ForestMask;
    const bool isForest = (forestBits == Colonize::TerrainFeature::LightForest || forestBits == Colonize::TerrainFeature::HeavyForest);
    if (!isForest) {
        return Colonize::PhysMisc::PlowedField;
    }

    return -1;
}

int TileRenderer::getResourceSpriteIndex(const GameState& gameState, int tileX, int tileY) {
    const int mapWidth = gameState.getMapWidth();
    const int mapHeight = gameState.getMapHeight();
    if (tileX < 1 || tileX >= mapWidth - 1 || tileY < 1 || tileY >= mapHeight - 1) {
        return -1;
    }

    return calculateResourceSprite(
        [&](int x, int y) { return gameState.getTile(0, x, y).full; },
        mapWidth, mapHeight,
        gameState.getTile(0, tileX, tileY).full,
        gameState.getTile(1, tileX, tileY).full,
        gameState.getTile(2, tileX, tileY).full,
        gameState.getTail().getMapFeatureSeed(),
        tileX, tileY);
}

int TileRenderer::getResourceSpriteIndex(const Colonize::SaveGame& saveGame, int tileX, int tileY) {
    const int mapWidth = saveGame.getMapWidth();
    const int mapHeight = saveGame.getMapHeight();
    if (tileX < 1 || tileX >= mapWidth - 1 || tileY < 1 || tileY >= mapHeight - 1) {
        return -1;
    }

    return calculateResourceSprite(
        [&](int x, int y) { return saveGame.getTile(0, x, y).full; },
        mapWidth, mapHeight,
        saveGame.getTile(0, tileX, tileY).full,
        saveGame.getTile(1, tileX, tileY).full,
        saveGame.getTile(2, tileX, tileY).full,
        saveGame.getTail().getMapFeatureSeed(),
        tileX, tileY);
}

SDL_Rect TileRenderer::computeResourceDestRect(const SDL_Rect& dstRect, int virtualTileSize) {
    if (virtualTileSize > 16) {
        const float factor = 16.0f / static_cast<float>(virtualTileSize);
        const int scaledW = static_cast<int>(std::lround(dstRect.w * factor));
        const int scaledH = static_cast<int>(std::lround(dstRect.h * factor));
        return SDL_Rect{
            dstRect.x + (dstRect.w - scaledW) / 2,
            dstRect.y + (dstRect.h - scaledH) / 2,
            scaledW,
            scaledH
        };
    }
    return dstRect;
}

void TileRenderer::renderTile(SDL_Renderer* renderer,
                              AssetManager& assetManager,
                              const GameState& gameState,
                              TerrainBlender& terrainBlender,
                              int tileX, int tileY,
                              const SDL_Rect& dstRect,
                              bool renderRoads,
                              bool renderImprovements,
                              bool renderResources,
                              int virtualTileSize) {
    if (tileX < 0 || tileX >= gameState.getMapWidth() || tileY < 0 || tileY >= gameState.getMapHeight()) {
        return;
    }

    auto terrainSS = assetManager.loadSpriteSheet("TERRAIN.SS");
    auto physSS = assetManager.loadSpriteSheet("PHYS0.SS");
    if (!terrainSS || !terrainSS->data) {
        return;
    }

    const uint8_t terrainByte = gameState.getTile(0, tileX, tileY).full;

    // 1. Base terrain
    int baseIndex = getTerrainTileIndex(terrainByte, tileY, gameState.getMapHeight());
    SDL_Texture* baseTex = terrainSS->getSprite(static_cast<size_t>(baseIndex));
    if (baseTex) {
        SDL_RenderCopy(renderer, baseTex, nullptr, &dstRect);
    }

    // 2. Terrain blending
    const Colonize::SpriteSheet* physData = physSS ? physSS->data.get() : nullptr;
    const Colonize::SpriteSheet* terrainData = terrainSS->data.get();
    terrainBlender.renderTerrainBlendingToMaster(renderer, assetManager, gameState, tileX, tileY,
                                                physData, terrainData, &dstRect);

    // 3. Shorelines
    if (physSS && physSS->data) {
        terrainBlender.renderShorelinesToMaster(renderer, assetManager, gameState, tileX, tileY,
                                               *physSS, physData, terrainData, &dstRect);
    }

    // 4. Physical features (hills, mountains, forests, rivers)
    if (physSS) {
        for (int physIdx : getPhysSpriteIndices(gameState, tileX, tileY)) {
            SDL_Texture* tex = physSS->getSprite(static_cast<size_t>(physIdx));
            if (tex) {
                SDL_RenderCopy(renderer, tex, nullptr, &dstRect);
            }
        }
    }

    // 5. Improvements & Prime Resources
    if (physSS) {
        if (renderImprovements) {
            int impIdx = getImprovementSpriteIndex(gameState, tileX, tileY);
            if (impIdx >= 0) {
                SDL_Texture* tex = physSS->getSprite(static_cast<size_t>(impIdx));
                if (tex) {
                    SDL_RenderCopy(renderer, tex, nullptr, &dstRect);
                }
            }
        }

        if (renderResources) {
            int resIdx = getResourceSpriteIndex(gameState, tileX, tileY);
            if (resIdx >= 0) {
                SDL_Texture* tex = physSS->getSprite(static_cast<size_t>(resIdx));
                if (tex) {
                    SDL_Rect resDst = computeResourceDestRect(dstRect, virtualTileSize);
                    SDL_RenderCopy(renderer, tex, nullptr, &resDst);
                }
            }
        }
    }

    // 6. Roads
    if (renderRoads && physSS) {
        for (int roadIdx : RoadRenderer::getRoadSpriteIndices(gameState, tileX, tileY)) {
            SDL_Texture* tex = physSS->getSprite(static_cast<size_t>(roadIdx));
            if (tex) {
                SDL_RenderCopy(renderer, tex, nullptr, &dstRect);
            }
        }
    }
}

} // namespace Viceroy
