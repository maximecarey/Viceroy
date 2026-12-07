#include "game/mapgen/MapPostProcessor.h"
#include "game/GameState.h"

#include <algorithm>
#include <array>
#include <queue>

namespace Viceroy {

namespace {

constexpr std::array<int, 8> kDx8 = {0, 1, 1, 1, 0, -1, -1, -1};
constexpr std::array<int, 8> kDy8 = {-1, -1, 0, 1, 1, 1, 0, -1};

constexpr std::array<int, 20> kDx20 = {
    0, 1, 0, -1, -1, 1, 1, -1, 0, 2, 0, -2, -1, 1, -1, 1, -2, -2, 2, 2
};
constexpr std::array<int, 20> kDy20 = {
    -1, 0, 1, 0, -1, -1, 1, 1, -2, 0, 2, 0, -2, -2, 2, 2, -1, 1, -1, 1
};

} // namespace

bool MapPostProcessor::isOpenWater(uint8_t terrainByte) {
    return Colonize::isWaterTile(terrainByte);
}

bool MapPostProcessor::isNonArcticLand(uint8_t terrainByte) {
    return (terrainByte & Colonize::TerrainFeature::Sea) != Colonize::TerrainFeature::Sea;
}

void MapPostProcessor::generateEasternSeaLanes(std::vector<uint8_t>& layer0, int w, int h) {
    if (w < 3 || h < 3) {
        return;
    }

    for (int y = 1; y <= h - 2; ++y) {
        for (int x = w - 1; x >= w / 2; --x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            if (!isOpenWater(layer0[idx])) {
                break;
            }
            layer0[idx] = static_cast<uint8_t>((layer0[idx] & 0xE0) | kSeaLane);
        }
    }

    // 3-tile coastal Ocean buffer + cleanup of isolated Sea Lane pockets
    if (w >= 6) {
        for (int y = 1; y <= h - 2; ++y) {
            int eastLandX = -1;
            for (int x = w - 3; x >= 2; --x) {
                if (!isOpenWater(layer0[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)])) {
                    eastLandX = x;
                    break;
                }
            }
            if (eastLandX >= 0) {
                for (int dy = -3; dy <= 3; ++dy) {
                    const int ny = std::clamp(y + dy, 1, h - 2);
                    for (int dx = 0; dx <= 3; ++dx) {
                        const int nx = eastLandX + dx;
                        if (nx >= 2 && nx < w - 2) {
                            const size_t nIdx = static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx);
                            if (isOpenWater(layer0[nIdx])) {
                                layer0[nIdx] = static_cast<uint8_t>((layer0[nIdx] & 0xE0) | kOcean);
                            }
                        }
                    }
                }
                const int sweepEnd = std::min(w - 3, eastLandX + 3);
                for (int x = 2; x <= sweepEnd; ++x) {
                    const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
                    if ((layer0[idx] & 0x1F) == kSeaLane) {
                        layer0[idx] = kOcean;
                    }
                }
            }
        }
    }

    // Flood-fill Sea Lanes from eastern border (x = w - 1 / w - 2) so no isolated
    // kSeaLane pockets remain trapped west of coastal kOcean buffers.
    std::vector<uint8_t> reachableSeaLane(static_cast<size_t>(w) * static_cast<size_t>(h), 0);
    std::queue<int> slQueue;
    for (int y = 1; y <= h - 2; ++y) {
        for (int x = std::max(0, w - 2); x < w; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            if ((layer0[idx] & 0x1F) == kSeaLane && !reachableSeaLane[idx]) {
                reachableSeaLane[idx] = 1;
                slQueue.push(static_cast<int>(idx));
            }
        }
    }
    while (!slQueue.empty()) {
        const int cur = slQueue.front();
        slQueue.pop();
        const int cx = cur % w;
        const int cy = cur / w;
        for (int d = 0; d < 8; ++d) {
            const int nx = cx + kDx8[d];
            const int ny = cy + kDy8[d];
            if (nx < 0 || nx >= w || ny < 1 || ny > h - 2) continue;
            const size_t nIdx = static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx);
            if (!reachableSeaLane[nIdx] && (layer0[nIdx] & 0x1F) == kSeaLane) {
                reachableSeaLane[nIdx] = 1;
                slQueue.push(static_cast<int>(nIdx));
            }
        }
    }
    for (int y = 1; y <= h - 2; ++y) {
        for (int x = 2; x <= w - 3; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            if ((layer0[idx] & 0x1F) == kSeaLane && !reachableSeaLane[idx]) {
                layer0[idx] = static_cast<uint8_t>((layer0[idx] & 0xE0) | kOcean);
            }
        }
    }
}

void MapPostProcessor::enforceBorders(
    std::vector<uint8_t>& layer0, int w, int h,
    bool polarBorders, bool edgeSeaLanes
) {
    if (w <= 0 || h <= 0) {
        return;
    }

    if (edgeSeaLanes && h >= 3) {
        for (int y = 1; y <= h - 2; ++y) {
            const size_t rowBase = static_cast<size_t>(y) * static_cast<size_t>(w);
            layer0[rowBase + 0] = kSeaLane;
            if (w > 1) layer0[rowBase + 1] = kSeaLane;
            if (w > 2) layer0[rowBase + static_cast<size_t>(w - 2)] = kSeaLane;
            layer0[rowBase + static_cast<size_t>(w - 1)] = kSeaLane;
        }
    }

    if (polarBorders) {
        for (int x = 0; x < w; ++x) {
            layer0[static_cast<size_t>(x)] = kArctic;
            layer0[static_cast<size_t>(h - 1) * static_cast<size_t>(w) + static_cast<size_t>(x)] = kArctic;
        }
    }
}

void MapPostProcessor::normalizeTerrainFeatures(std::vector<uint8_t>& layer0) {
    for (uint8_t& t : layer0) {
        if (!isNonArcticLand(t)) {
            continue;
        }
        if ((t & Colonize::TerrainFeature::Hills) != 0) {
            t = static_cast<uint8_t>((t & 0xE0) | (t & 0x07));
        } else if ((t & Colonize::TerrainFeature::ForestMask) == Colonize::TerrainFeature::HeavyForest) {
            t = static_cast<uint8_t>((t & 0xE7) | Colonize::TerrainFeature::LightForest);
        }
    }
}

void MapPostProcessor::labelContiguousRegions(
    const std::vector<uint8_t>& layer0,
    std::vector<uint8_t>& layer2,
    int w, int h
) {
    const size_t totalTiles = static_cast<size_t>(w) * static_cast<size_t>(h);
    auto labelPass = [&](bool matchLand) {
        std::vector<uint8_t> visited(totalTiles, 0);
        std::queue<int> q;
        int nextComp = 0;

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
                if (visited[idx] != 0) {
                    continue;
                }
                const uint8_t t = layer0[idx];
                const bool matches = matchLand ? isNonArcticLand(t) : isOpenWater(t);
                if (!matches) {
                    continue;
                }
                const uint8_t regionId = static_cast<uint8_t>((nextComp % 15) + 1);
                ++nextComp;
                visited[idx] = 1;
                layer2[idx] = static_cast<uint8_t>(0xF0 | regionId);
                q.push(static_cast<int>(idx));

                while (!q.empty()) {
                    const int cur = q.front();
                    q.pop();
                    const int cx = cur % w;
                    const int cy = cur / w;
                    for (int d = 0; d < 8; ++d) {
                        const int nx = cx + kDx8[d];
                        const int ny = cy + kDy8[d];
                        if (nx < 0 || nx >= w || ny < 0 || ny >= h) {
                            continue;
                        }
                        const size_t nIdx = static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx);
                        if (visited[nIdx] != 0) {
                            continue;
                        }
                        const uint8_t nt = layer0[nIdx];
                        const bool nMatches = matchLand ? isNonArcticLand(nt) : isOpenWater(nt);
                        if (!nMatches) {
                            continue;
                        }
                        visited[nIdx] = 1;
                        layer2[nIdx] = static_cast<uint8_t>(0xF0 | regionId);
                        q.push(static_cast<int>(nIdx));
                    }
                }
            }
        }
    };

    labelPass(true);
    labelPass(false);
}

void MapPostProcessor::markPacificOcean(
    const std::vector<uint8_t>& layer0,
    std::vector<uint8_t>& layer1,
    int w, int h
) {
    if (w < 3 || h < 3) {
        return;
    }

    const int pacificMaxX = std::max(1, w - 4);
    for (int y = 1; y <= h - 2; ++y) {
        bool rowHasLand = false;
        for (int x = 0; x < w; ++x) {
            if (!isOpenWater(layer0[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)])) {
                rowHasLand = true;
                break;
            }
        }
        const int rowLimit = rowHasLand ? pacificMaxX : (w / 2);
        for (int x = 0; x < rowLimit; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            const uint8_t tile = layer0[idx];
            if (!isOpenWater(tile) || (x >= w / 2 && (tile & 0x1F) == kSeaLane)) {
                break;
            }
            layer1[idx] |= 0x20;
        }
    }
}

void MapPostProcessor::suppressOpenOceanFisheries(
    const std::vector<uint8_t>& layer0,
    std::vector<uint8_t>& layer1,
    int w, int h
) {
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            if (!isOpenWater(layer0[idx])) {
                continue;
            }
            bool nearLand = false;
            for (int k = 0; k < 20; ++k) {
                const int nx = x + kDx20[k];
                const int ny = y + kDy20[k];
                if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                    if (isNonArcticLand(layer0[static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx)])) {
                        nearLand = true;
                        break;
                    }
                }
            }
            if (!nearLand) {
                layer1[idx] |= 0x04;
            }
        }
    }
}

void MapPostProcessor::finalize(
    GameState& state,
    std::vector<uint8_t>& layer0,
    std::mt19937& rng,
    const MapFinalizeOptions& options
) {
    const int w = std::max(1, static_cast<int>(state.getMapWidth()));
    const int h = std::max(1, static_cast<int>(state.getMapHeight()));
    const size_t totalTiles = static_cast<size_t>(w) * static_cast<size_t>(h);
    if (layer0.size() != totalTiles) {
        layer0.resize(totalTiles, kOcean);
    }

    if (options.generateEasternSeaLanes) {
        generateEasternSeaLanes(layer0, w, h);
    }
    if (options.enforcePolarBorders || options.enforceEdgeSeaLanes) {
        enforceBorders(layer0, w, h, options.enforcePolarBorders, options.enforceEdgeSeaLanes);
    }
    if (options.normalizeTerrainFeatures) {
        normalizeTerrainFeatures(layer0);
    }

    std::vector<uint8_t> layer1(totalTiles, 0x00);
    std::vector<uint8_t> layer2(totalTiles, 0xF0);

    if (options.labelContiguousRegions) {
        labelContiguousRegions(layer0, layer2, w, h);
    }
    if (options.markPacificOcean) {
        markPacificOcean(layer0, layer1, w, h);
    }
    if (options.suppressOpenOceanFisheries) {
        suppressOpenOceanFisheries(layer0, layer1, w, h);
    }

    auto& mapData = state.getMapData();
    for (size_t i = 0; i < totalTiles; ++i) {
        mapData.layer[0][i].full = layer0[i];
        mapData.layer[1][i].full = layer1[i];
        mapData.layer[2][i].full = layer2[i];
        mapData.layer[3][i].full = 0;
    }

    state.getHeader().isRandomMap = 1;

    if (options.populateTailSeeds) {
        std::uniform_int_distribution<int> featureDist(1, 0x7FFF);
        int featureSeed = featureDist(rng);
        if ((featureSeed & 0xFF) == 0) {
            featureSeed |= 0x78;
        }
        state.getTail().mapFeatureSeed = static_cast<uint16_t>(featureSeed);

        uint32_t prng = rng();
        if (prng == 0) {
            prng = 0x9E3779B9u;
        }
        uint32_t colSeed = rng();
        if (colSeed == 0) {
            colSeed = 0x12345678u;
        }
        state.getTail().prngState = prng;
        state.getTail().colonyLayoutSeed = colSeed;
    }

    state.recomputeTailConnectivity();
}

} // namespace Viceroy
