#include "game/mapgen/ClassicDosMapGenerator.h"
#include "game/GameState.h"
#include "game/mapgen/MapPostProcessor.h"
#include "colonize/Map.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <queue>
#include <utility>

namespace Viceroy {

namespace {

constexpr std::array<int, 4> kDx4 = {0, 1, 0, -1};
constexpr std::array<int, 4> kDy4 = {-1, 0, 1, 0};

constexpr std::array<int, 8> kDx8 = {0, 1, 1, 1, 0, -1, -1, -1};
constexpr std::array<int, 8> kDy8 = {-1, -1, 0, 1, 1, 1, 0, -1};

constexpr std::array<int, 20> kDx20 = {
    0, 1, 0, -1, -1, 1, 1, -1, 0, 2, 0, -2, -1, 1, -1, 1, -2, -2, 2, 2
};
constexpr std::array<int, 20> kDy20 = {
    -1, 0, 1, 0, -1, -1, 1, 1, -2, 0, 2, 0, -2, -2, 2, 2, -1, 1, -1, 1
};

int randRange(std::mt19937& rng, int lo, int hi) {
    if (hi <= lo) {
        return lo;
    }
    std::uniform_int_distribution<int> dist(lo, hi);
    return dist(rng);
}

void markBlob(std::vector<uint8_t>& stamp, int w, int h, int x, int y) {
    auto setCell = [&](int cx, int cy) {
        if (cx >= 1 && cx <= w - 2 && cy >= 1 && cy <= h - 2) {
            stamp[static_cast<size_t>(cy) * static_cast<size_t>(w) + static_cast<size_t>(cx)] = 1;
        }
    };
    setCell(x, y);
    setCell(x + 1, y);
    setCell(x, y + 1);
}

int countLandContinents(const std::vector<uint8_t>& heightMap, int w, int h) {
    const size_t total = static_cast<size_t>(w) * static_cast<size_t>(h);
    std::vector<uint8_t> visited(total, 0);
    std::queue<int> q;
    int count = 0;

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            if (heightMap[idx] == 0 || visited[idx] != 0) {
                continue;
            }
            ++count;
            visited[idx] = 1;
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
                    if (heightMap[nIdx] != 0 && visited[nIdx] == 0) {
                        visited[nIdx] = 1;
                        q.push(static_cast<int>(nIdx));
                    }
                }
            }
        }
    }
    return count;
}

int normalizeRowY(int y, int h) {
    if (h == Colonize::MAP_HEIGHT) {
        return y;
    }
    return static_cast<int>(std::lround(
        static_cast<double>(y) * static_cast<double>(Colonize::MAP_HEIGHT) /
        static_cast<double>(h)));
}

} // namespace

int ClassicDosMapGenerator::effectiveLandMass(const MapGenParams& params) {
    return std::clamp(params.getExtraParam(kParamRawLandMass, static_cast<int>(params.landMass)), 0, 3);
}

int ClassicDosMapGenerator::effectiveLandForm(const MapGenParams& params) {
    return std::clamp(params.getExtraParam(kParamRawLandForm, static_cast<int>(params.landForm)), 0, 3);
}

int ClassicDosMapGenerator::effectiveTemperature(const MapGenParams& params) {
    return std::clamp(params.getExtraParam(kParamRawTemperature, static_cast<int>(params.temperature)), 0, 3);
}

int ClassicDosMapGenerator::effectiveClimate(const MapGenParams& params) {
    return std::clamp(params.getExtraParam(kParamRawClimate, static_cast<int>(params.climate)), 0, 3);
}

int ClassicDosMapGenerator::effectiveAge(const MapGenParams& params) {
    return std::clamp(params.getExtraParam(kParamAge, 1), 0, 3);
}

MapGeneratorDescriptor ClassicDosMapGenerator::getDescriptor() const {
    return {
        kId,
        "Classic Colonization",
        "Authentic 1994 MS-DOS VICEROY.EXE 11-stage procedural New World generator.",
        true,
        true
    };
}

std::string ClassicDosMapGenerator::describeParams(const MapGenParams& params) const {
    return getDescriptor().id + " " +
           std::to_string(params.width) + "x" + std::to_string(params.height) +
           " landMass=" + std::to_string(effectiveLandMass(params)) +
           " landForm=" + std::to_string(effectiveLandForm(params)) +
           " temp=" + std::to_string(effectiveTemperature(params)) +
           " climate=" + std::to_string(effectiveClimate(params)) +
           " age=" + std::to_string(effectiveAge(params));
}

MapGenParams ClassicDosMapGenerator::createRandomParams(
    int width,
    int height,
    std::optional<uint32_t> seed
) const {
    std::mt19937 rng(seed.has_value() ? *seed : std::random_device{}());

    const int lm = randRange(rng, 0, 3);
    const int lf = randRange(rng, 0, 3);
    const int temp = randRange(rng, 0, 3);
    const int clim = randRange(rng, 0, 3);
    const int ageVal = randRange(rng, 0, 3);

    MapGenParams params;
    params.width = std::clamp(width, Colonize::MIN_MAP_WIDTH, Colonize::MAX_MAP_WIDTH);
    params.height = std::clamp(height, Colonize::MIN_MAP_HEIGHT, Colonize::MAX_MAP_HEIGHT);
    params.generatorId = kId;

    params.landMass = static_cast<MapGenParams::LandMass>(std::min(lm, 2));
    params.landForm = static_cast<MapGenParams::LandForm>(std::min(lf, 2));
    params.temperature = static_cast<MapGenParams::Temperature>(std::min(temp, 2));
    params.climate = static_cast<MapGenParams::Climate>(std::min(clim, 2));

    params.setExtraParam(kParamRawLandMass, lm);
    params.setExtraParam(kParamRawLandForm, lf);
    params.setExtraParam(kParamRawTemperature, temp);
    params.setExtraParam(kParamRawClimate, clim);
    params.setExtraParam(kParamAge, ageVal);
    return params;
}

void ClassicDosMapGenerator::generate(
    GameState& state,
    const MapGenParams& params,
    std::optional<uint32_t> seed
) const {
    const int w = std::clamp(params.width, Colonize::MIN_MAP_WIDTH, Colonize::MAX_MAP_WIDTH);
    const int h = std::clamp(params.height, Colonize::MIN_MAP_HEIGHT, Colonize::MAX_MAP_HEIGHT);
    const uint32_t resolvedSeed = seed.has_value()
        ? *seed
        : (params.seed.has_value() ? *params.seed : std::random_device{}());

    state.resizeMap(w, h);

    GenerationContext ctx;
    ctx.w = w;
    ctx.h = h;
    ctx.totalTiles = static_cast<size_t>(w) * static_cast<size_t>(h);
    ctx.areaScale =
        (static_cast<double>(w) * static_cast<double>(h)) /
        (static_cast<double>(Colonize::MAP_WIDTH) * static_cast<double>(Colonize::MAP_HEIGHT));
    ctx.landMass = effectiveLandMass(params);
    ctx.landForm = effectiveLandForm(params);
    ctx.temperature = effectiveTemperature(params);
    ctx.climate = effectiveClimate(params);
    ctx.age = effectiveAge(params);
    ctx.rng.seed(resolvedSeed);
    ctx.layer0.assign(ctx.totalTiles, MapPostProcessor::kOcean);
    ctx.heightMap.assign(ctx.totalTiles, 0);
    ctx.stamp.assign(ctx.totalTiles, 0);

    ctx.minX = std::min(3, w / 4);
    ctx.maxX = std::max(ctx.minX + 1, w - 6);
    ctx.polarPassage = randRange(ctx.rng, 0, 1);
    ctx.minY = (ctx.polarPassage == 1) ? std::min(5, h / 4) : 0;
    ctx.maxY = (ctx.polarPassage == 1) ? h : std::max(1, h - 6);

    stampLandmassesAndIslands(ctx);
    smoothCoastlinePinches(ctx);
    assignLatitudeBiomesAndElevation(ctx);
    applyRainfallAndRainShadows(ctx);
    erodeTerrainAndPromotePeaks(ctx);
    placeForests(ctx);
    carveRiversAndMajorRivers(ctx);
    applyPolarPassagesAndArcticCaps(ctx);

    MapPostProcessor::finalize(state, ctx.layer0, ctx.rng);
}

void ClassicDosMapGenerator::stampLandmassesAndIslands(GenerationContext& ctx) {
    const int w = ctx.w;
    const int h = ctx.h;
    const int targetLandWeight = std::max(
        4,
        static_cast<int>(std::lround((ctx.landForm + ctx.landMass + 1) * 320.0 * ctx.areaScale))
    );

    const int minStartX = (ctx.minX + 1 <= ctx.maxX - 1) ? std::clamp(8, ctx.minX + 1, ctx.maxX - 1) : 1;
    const int maxStartX = (minStartX <= ctx.maxX - 1) ? std::clamp(w - 9, minStartX, ctx.maxX - 1) : std::max(1, w - 2);
    const int minStartY = (ctx.minY + 1 <= ctx.maxY - 1) ? std::clamp(4, ctx.minY + 1, ctx.maxY - 1) : 1;
    const int maxStartY = (minStartY <= ctx.maxY - 1) ? std::clamp(h - 5, minStartY, ctx.maxY - 1) : std::max(1, h - 2);

    int totalLandWeight = 0;

    auto walkIsland = [&](int sx, int sy) {
        int x = sx;
        int y = sy;
        const int steps = randRange(ctx.rng, 1, 16) + 2;
        for (int s = 0; s < steps; ++s) {
            if (x <= ctx.minX || x >= ctx.maxX || y <= ctx.minY || y >= ctx.maxY) {
                break;
            }
            ctx.stamp[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)] = 1;
            const int d = randRange(ctx.rng, 0, 3);
            x += kDx8[2 * d];
            y += kDy8[2 * d];
        }
    };

    auto walkLarge = [&](int sx, int sy) {
        int x = sx;
        int y = sy;
        const int steps = randRange(ctx.rng, 1, 48) + 2;
        for (int s = 0; s < steps; ++s) {
            if (x <= ctx.minX || x >= ctx.maxX || y <= ctx.minY || y >= ctx.maxY) {
                break;
            }
            markBlob(ctx.stamp, w, h, x, y);
            if (randRange(ctx.rng, 0, 3) == 0) markBlob(ctx.stamp, w, h, x + 1, y + 1);
            if (randRange(ctx.rng, 0, 3) == 0) markBlob(ctx.stamp, w, h, x - 1, y - 1);
            if (randRange(ctx.rng, 0, 3) == 0) markBlob(ctx.stamp, w, h, x + 1, y - 1);
            if (randRange(ctx.rng, 0, 3) == 0) markBlob(ctx.stamp, w, h, x - 1, y + 1);
            const int d = randRange(ctx.rng, 0, 3);
            x += kDx8[2 * d + 1];
            y += kDy8[2 * d + 1];
        }
    };

    auto walkMedium = [&](int sx, int sy) {
        int x = sx;
        int y = sy;
        const int steps = randRange(ctx.rng, 1, 64) + 2;
        for (int s = 0; s < steps; ++s) {
            if (x <= ctx.minX || x >= ctx.maxX || y <= ctx.minY || y >= ctx.maxY) {
                break;
            }
            markBlob(ctx.stamp, w, h, x, y);
            const int d = randRange(ctx.rng, 0, 3);
            x += kDx8[2 * d + 1];
            y += kDy8[2 * d + 1];
        }
    };

    auto placeLandmass = [&](bool isIsland) {
        std::fill(ctx.stamp.begin(), ctx.stamp.end(), 0);
        int sx = randRange(ctx.rng, minStartX, maxStartX);
        int sy = randRange(ctx.rng, minStartY, maxStartY);

        if (isIsland) {
            for (int retry = 0; retry < 200; ++retry) {
                if (ctx.heightMap[static_cast<size_t>(sy) * static_cast<size_t>(w) + static_cast<size_t>(sx)] == 0) {
                    break;
                }
                sx = randRange(ctx.rng, minStartX, maxStartX);
                sy = randRange(ctx.rng, minStartY, maxStartY);
            }
            const int r = randRange(ctx.rng, 1, 10);
            walkIsland(sx, sy);
            if (r >= 7) {
                walkIsland(sx, sy);
            }
            if (r >= 8) {
                walkIsland(sx, sy);
            }
        } else if (ctx.landForm >= 2) {
            walkLarge(sx, sy);
        } else {
            walkMedium(sx, sy);
        }

        for (size_t i = 0; i < ctx.totalTiles; ++i) {
            if (ctx.stamp[i] != 0) {
                if (ctx.heightMap[i] < 255) {
                    ++ctx.heightMap[i];
                }
                ++totalLandWeight;
            }
        }
    };

    for (int placement = 0; totalLandWeight < targetLandWeight && placement < 4096; ++placement) {
        placeLandmass(false);
    }

    const int continentCount = countLandContinents(ctx.heightMap, w, h);
    int extraIslands = 15 - continentCount;
    if (extraIslands > 0) {
        if (ctx.landForm > 0) {
            extraIslands -= randRange(ctx.rng, 0, extraIslands);
        }
        for (int i = 0; i < extraIslands; ++i) {
            placeLandmass(true);
        }
    }
}

void ClassicDosMapGenerator::smoothCoastlinePinches(GenerationContext& ctx) {
    const int w = ctx.w;
    const int h = ctx.h;
    const size_t maxPinchOps = ctx.totalTiles * 8;
    size_t pinchOps = 0;
    int py = 1;
    while (py < h - 1 && pinchOps < maxPinchOps) {
        int px = 1;
        while (px < w - 1 && pinchOps < maxPinchOps) {
            ++pinchOps;
            const size_t i00 = static_cast<size_t>(py) * static_cast<size_t>(w) + static_cast<size_t>(px);
            const size_t i10 = i00 + 1;
            const size_t i01 = i00 + static_cast<size_t>(w);
            const size_t i11 = i01 + 1;

            const int mask =
                ((ctx.heightMap[i00] > 0) ? 1 : 0) |
                ((ctx.heightMap[i10] > 0) ? 2 : 0) |
                ((ctx.heightMap[i01] > 0) ? 4 : 0) |
                ((ctx.heightMap[i11] > 0) ? 8 : 0);

            if (mask == 6 || mask == 9) {
                if (ctx.heightMap[i10] == 0) ctx.heightMap[i10] = 1;
                if (ctx.heightMap[i01] == 0) ctx.heightMap[i01] = 1;
                if (ctx.heightMap[i11] == 0) ctx.heightMap[i11] = 1;
                px = std::max(1, px - 1);
                py = std::max(1, py - 1);
                continue;
            }
            ++px;
        }
        ++py;
    }
}

void ClassicDosMapGenerator::assignLatitudeBiomesAndElevation(GenerationContext& ctx) {
    const int w = ctx.w;
    const int h = ctx.h;
    for (int y = 0; y < h; ++y) {
        const int yNorm = normalizeRowY(y, h);
        for (int x = 0; x < w; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            const uint8_t hv = ctx.heightMap[idx];
            if (hv == 0) {
                ctx.layer0[idx] = MapPostProcessor::kOcean;
                continue;
            }

            const int raw = 36 - randRange(ctx.rng, 1, 16) - yNorm + 8;
            const int absLat = (raw <= 0)
                                   ? std::abs(36 - randRange(ctx.rng, 1, 16) - yNorm + 8)
                                   : raw;
            const int latBand = std::max(0, absLat + (1 - ctx.temperature) * 2) >> 2;

            uint8_t base = 0; // Tundra
            switch (latBand) {
                case 0:  base = 5; break; // Savannah
                case 1:  base = 4; break; // Grassland
                case 2:  base = 1; break; // Desert
                case 3:  base = 3; break; // Prairie
                case 4:
                case 5:  base = 2; break; // Plains
                default: base = 0; break; // Tundra
            }

            uint8_t tile = base;
            if (hv >= 2) {
                tile |= Colonize::TerrainFeature::Hills;
            }
            if (hv >= 3) {
                tile |= Colonize::TerrainFeature::Mountain;
            }
            ctx.layer0[idx] = tile;
        }
    }
}

void ClassicDosMapGenerator::applyRainfallAndRainShadows(GenerationContext& ctx) {
    const int w = ctx.w;
    const int h = ctx.h;
    const int decayMax = std::max(1, 7 - 2 * ctx.climate);

    for (int y = 0; y < h; ++y) {
        const int yNorm = normalizeRowY(y, h);
        const int distNorm = std::abs(36 - yNorm);
        const int midNorm = std::abs(18 - distNorm);

        // West-to-East pass
        int rain = randRange(ctx.rng, 0, midNorm + ctx.climate * 4);
        for (int x = 0; x < w; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            uint8_t tile = ctx.layer0[idx];

            if (tile == MapPostProcessor::kOcean) {
                if (rain < midNorm + ctx.climate * 4) {
                    ++rain;
                }
            } else if ((tile & Colonize::TerrainFeature::Mountain) != 0) {
                rain -= 3;
            } else if ((tile & Colonize::TerrainFeature::Hills) != 0) {
                ctx.layer0[idx] = static_cast<uint8_t>(tile & 0x5F);
            } else {
                uint8_t base = tile & Colonize::TerrainFeature::TerrainTypeMask;
                if (rain < 0) {
                    switch (base) {
                        case 0:
                            ctx.heightMap[idx] = 2;
                            break;
                        case 2:
                            base = 0;
                            break;
                        case 3:
                            if (randRange(ctx.rng, 0, -rain) != 0) {
                                base = 1;
                            } else {
                                --rain;
                                base = 2;
                            }
                            break;
                        case 4:
                            base = 3;
                            break;
                        default:
                            break;
                    }
                } else if (rain > 0) {
                    switch (base) {
                        case 0:
                            base = 2;
                            break;
                        case 2:
                            base = 3;
                            break;
                        case 3:
                            base = 4;
                            break;
                        case 4:
                            rain -= 2;
                            if (randRange(ctx.rng, 0, 3) == 0) {
                                base = 6; // Marsh
                            }
                            break;
                        case 5:
                            rain -= 2;
                            if (randRange(ctx.rng, 0, 3) == 0) {
                                base = 7; // Swamp
                            }
                            break;
                        default:
                            break;
                    }
                }
                ctx.layer0[idx] = static_cast<uint8_t>((tile & 0xF8) | base);
            }

            if (rain > 0) {
                rain -= randRange(ctx.rng, 1, decayMax);
            } else if (rain < 0) {
                ++rain;
            }
        }

        // East-to-West pass
        rain = 0;
        for (int x = w - 1; x >= 0; --x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            uint8_t tile = ctx.layer0[idx];

            if (tile == MapPostProcessor::kOcean) {
                if (rain < distNorm / 2 + ctx.climate) {
                    ++rain;
                }
            } else if ((tile & Colonize::TerrainFeature::Mountain) != 0) {
                rain -= 3;
            } else if ((tile & Colonize::TerrainFeature::Hills) != 0) {
                ctx.layer0[idx] = static_cast<uint8_t>(tile & 0x5F);
            } else if (rain > 0) {
                uint8_t base = tile & Colonize::TerrainFeature::TerrainTypeMask;
                switch (base) {
                    case 0:
                        base = 2;
                        break;
                    case 1:
                    case 2:
                        base = 3;
                        break;
                    case 3:
                        base = 4;
                        break;
                    case 4:
                        rain -= 2;
                        if (randRange(ctx.rng, 0, 1) == 0) {
                            base = 6; // Marsh
                        }
                        break;
                    case 5:
                        rain -= 2;
                        base = 7; // Swamp
                        break;
                    default:
                        break;
                }
                ctx.layer0[idx] = static_cast<uint8_t>((tile & 0xF8) | base);
            }

            if (rain > 0) {
                rain -= randRange(ctx.rng, 1, decayMax);
            } else if (rain < 0) {
                ++rain;
            }
        }
    }
}

void ClassicDosMapGenerator::erodeTerrainAndPromotePeaks(GenerationContext& ctx) {
    const int w = ctx.w;
    const int h = ctx.h;
    if (w < 3 || h < 3) {
        return;
    }

    const int iters = std::max(1, static_cast<int>(std::lround((ctx.age + 1) * 800.0 * ctx.areaScale)));
    int ex = 1;
    int ey = 1;
    for (int i = 0; i < iters; ++i) {
        if ((i & 1) == 0) {
            ex = randRange(ctx.rng, 1, w - 2);
            ey = randRange(ctx.rng, 1, h - 2);
        } else {
            const int r = randRange(ctx.rng, 0, 7);
            ex = std::clamp(ex + kDx8[r], 1, w - 2);
            ey = std::clamp(ey + kDy8[r], 1, h - 2);
        }

        const size_t idx = static_cast<size_t>(ey) * static_cast<size_t>(w) + static_cast<size_t>(ex);
        uint8_t tile = ctx.layer0[idx];
        if (tile == MapPostProcessor::kOcean) {
            continue;
        }

        if ((tile & Colonize::TerrainFeature::Mountain) != 0) {
            // Erode interior mountain to flat land if none of the 4 diagonal neighbors is ocean
            const bool diagOcean =
                ctx.layer0[static_cast<size_t>(ey - 1) * static_cast<size_t>(w) + static_cast<size_t>(ex - 1)] == MapPostProcessor::kOcean ||
                ctx.layer0[static_cast<size_t>(ey - 1) * static_cast<size_t>(w) + static_cast<size_t>(ex + 1)] == MapPostProcessor::kOcean ||
                ctx.layer0[static_cast<size_t>(ey + 1) * static_cast<size_t>(w) + static_cast<size_t>(ex - 1)] == MapPostProcessor::kOcean ||
                ctx.layer0[static_cast<size_t>(ey + 1) * static_cast<size_t>(w) + static_cast<size_t>(ex + 1)] == MapPostProcessor::kOcean;
            if (!diagOcean) {
                ctx.layer0[idx] = static_cast<uint8_t>(tile & 0x5F);
            }
        } else if ((tile & Colonize::TerrainFeature::Hills) != 0) {
            ctx.layer0[idx] = static_cast<uint8_t>(tile | Colonize::TerrainFeature::Mountain);
            ctx.heightMap[idx] = 1;
        } else {
            uint8_t base = tile & Colonize::TerrainFeature::TerrainTypeMask;
            int hillDenom = 0;
            int mtnDenom = 0;

            switch (base) {
                case 0: // Tundra
                    hillDenom = 1;
                    mtnDenom = 0;
                    if (randRange(ctx.rng, 0, 1) == 0) base = 2;
                    break;
                case 1: // Desert
                    hillDenom = 1;
                    mtnDenom = 1;
                    if (randRange(ctx.rng, 0, 1) == 0) base = 3;
                    break;
                case 2: // Plains
                case 3: // Prairie
                    if (base == 3 && randRange(ctx.rng, 0, 2) == 0) base = 2;
                    hillDenom = 2;
                    mtnDenom = 2;
                    if (randRange(ctx.rng, 0, 1) == 0) ctx.heightMap[idx] = 2;
                    break;
                case 4: // Grassland
                    hillDenom = 3;
                    mtnDenom = 1;
                    if (randRange(ctx.rng, 0, 1) == 0) base = 6;
                    if (randRange(ctx.rng, 0, 1) == 0) ctx.heightMap[idx] = 1;
                    break;
                case 5: // Savannah
                    hillDenom = 3;
                    mtnDenom = 2;
                    if (randRange(ctx.rng, 0, 1) == 0) base = 7;
                    if (randRange(ctx.rng, 0, 1) == 0) ctx.heightMap[idx] = 1;
                    break;
                case 6: // Marsh
                    hillDenom = 5;
                    mtnDenom = 3;
                    if (randRange(ctx.rng, 0, 1) == 0) base = 4;
                    if (randRange(ctx.rng, 0, 1) == 0) ctx.heightMap[idx] = 2;
                    break;
                case 7: // Swamp
                    hillDenom = 5;
                    mtnDenom = 3;
                    if (randRange(ctx.rng, 0, 1) == 0) base = 5;
                    if (randRange(ctx.rng, 0, 1) == 0) ctx.heightMap[idx] = 2;
                    break;
                default:
                    break;
            }

            tile = static_cast<uint8_t>((tile & 0xF8) | base);
            if (hillDenom > 0 && randRange(ctx.rng, 0, hillDenom) == 0) {
                tile |= Colonize::TerrainFeature::Hills;
                if (mtnDenom > 0 && randRange(ctx.rng, 0, mtnDenom) == 0) {
                    tile |= Colonize::TerrainFeature::Mountain;
                }
            }
            ctx.layer0[idx] = tile;
        }
    }
}

void ClassicDosMapGenerator::placeForests(GenerationContext& ctx) {
    const int w = ctx.w;
    const int h = ctx.h;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            uint8_t tile = ctx.layer0[idx];
            if (tile == MapPostProcessor::kOcean) {
                continue;
            }

            bool hasShore = false;
            for (int d = 0; d < 8; ++d) {
                const int nx = x + kDx8[d];
                const int ny = y + kDy8[d];
                if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                    if (ctx.layer0[static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx)] == MapPostProcessor::kOcean) {
                        hasShore = true;
                        break;
                    }
                }
            }

            if (ctx.heightMap[idx] == 1) {
                const uint8_t forestBit = (randRange(ctx.rng, 0, 8) == 0)
                    ? Colonize::TerrainFeature::LightForest
                    : Colonize::TerrainFeature::HeavyForest;
                tile = static_cast<uint8_t>((tile & ~Colonize::TerrainFeature::ForestMask) | forestBit);
            } else if (hasShore) {
                if (randRange(ctx.rng, 0, 1) == 0) {
                    tile = static_cast<uint8_t>((tile & ~Colonize::TerrainFeature::ForestMask) | Colonize::TerrainFeature::LightForest);
                } else if (randRange(ctx.rng, 0, 4) != 0) {
                    tile = static_cast<uint8_t>((tile & ~Colonize::TerrainFeature::ForestMask) | Colonize::TerrainFeature::HeavyForest);
                }
            }
            ctx.layer0[idx] = tile;
        }
    }
}

void ClassicDosMapGenerator::carveRiversAndMajorRivers(GenerationContext& ctx) {
    const int w = ctx.w;
    const int h = ctx.h;
    if (w < 5 || h < 5) {
        return;
    }

    const int targetRivers = std::max(
        1,
        static_cast<int>(std::lround((ctx.climate + ctx.landMass + 2) * 4.0 * ctx.areaScale))
    );
    const int maxAttempts = std::max(16, static_cast<int>(std::lround(256.0 * ctx.areaScale)));
    const int maxSteps = std::max(w, h) * 2;
    int riversPlaced = 0;
    std::vector<uint8_t> snapshot;

    for (int attempt = 0; attempt < maxAttempts && riversPlaced < targetRivers; ++attempt) {
        int sx = 0;
        int sy = 0;
        bool foundStart = false;
        for (int startTry = 0; startTry < 64; ++startTry) {
            sx = randRange(ctx.rng, 2, w - 3);
            sy = randRange(ctx.rng, 2, h - 3);
            const size_t startIdx = static_cast<size_t>(sy) * static_cast<size_t>(w) + static_cast<size_t>(sx);
            const uint8_t startTile = ctx.layer0[startIdx];
            if (startTile != MapPostProcessor::kOcean &&
                (startTile & Colonize::TerrainFeature::Hills) == 0 &&
                (startTile & Colonize::TerrainFeature::River) == 0) {
                foundStart = true;
                break;
            }
        }
        if (!foundStart) {
            continue;
        }

        snapshot = ctx.layer0;
        int dir = randRange(ctx.rng, 0, 3) * 2;
        int cx = sx;
        int cy = sy;
        int prevX = -1;
        int prevY = -1;
        bool reachedEnd = false;
        bool hitExistingRiver = false;
        std::vector<std::pair<int, int>> path;

        for (int step = 0; step < maxSteps; ++step) {
            const size_t cIdx = static_cast<size_t>(cy) * static_cast<size_t>(w) + static_cast<size_t>(cx);
            ctx.layer0[cIdx] |= Colonize::TerrainFeature::River;
            path.emplace_back(cx, cy);

            for (int d = 0; d < 4; ++d) {
                const int nx = cx + kDx4[d];
                const int ny = cy + kDy4[d];
                if (nx < 0 || nx >= w || ny < 0 || ny >= h) {
                    continue;
                }
                if (nx == prevX && ny == prevY) {
                    continue;
                }
                const size_t nIdx = static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx);
                if (snapshot[nIdx] == MapPostProcessor::kOcean) {
                    reachedEnd = true;
                    break;
                }
                if ((snapshot[nIdx] & Colonize::TerrainFeature::River) != 0) {
                    hitExistingRiver = true;
                    break;
                }
            }
            if (reachedEnd || hitExistingRiver) {
                break;
            }

            const int turn = randRange(ctx.rng, 0, 3);
            if (turn == 2) {
                dir = (dir + 2) % 8;
            } else if (turn == 3) {
                dir = (dir + 6) % 8;
            }

            const int nx = cx + kDx8[dir];
            const int ny = cy + kDy8[dir];
            if (nx < 1 || nx > w - 2 || ny < 1 || ny > h - 2) {
                break;
            }
            const size_t nextIdx = static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx);
            const uint8_t snapNext = snapshot[nextIdx];
            if ((snapNext & Colonize::TerrainFeature::Hills) != 0) {
                break;
            }
            if ((snapNext & Colonize::TerrainFeature::River) != 0) {
                hitExistingRiver = true;
                break;
            }
            if ((ctx.layer0[nextIdx] & Colonize::TerrainFeature::River) != 0) {
                break;
            }

            prevX = cx;
            prevY = cy;
            cx = nx;
            cy = ny;
        }

        if ((reachedEnd || hitExistingRiver) && path.size() >= 3) {
            ++riversPlaced;
            if (reachedEnd && randRange(ctx.rng, 1, (ctx.climate + 6) * 2) > 6) {
                const int majorLen = randRange(ctx.rng, 1, ctx.climate * 2 + 3);
                const size_t count = std::min(static_cast<size_t>(majorLen), path.size());
                for (size_t k = 0; k < count; ++k) {
                    const auto& pt = path[path.size() - 1 - k];
                    ctx.layer0[static_cast<size_t>(pt.second) * static_cast<size_t>(w) + static_cast<size_t>(pt.first)] |=
                        Colonize::TerrainFeature::Mountain; // 0x40 | 0x80 = 0xC0 MajorRiver
                }
            }

            for (int k = 0; k < 20; ++k) {
                const int nx = sx + kDx20[k];
                const int ny = sy + kDy20[k];
                if (nx < 1 || nx >= w - 1 || ny < 1 || ny >= h - 1) {
                    continue;
                }
                const size_t nIdx = static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx);
                const uint8_t nt = ctx.layer0[nIdx];
                if (MapPostProcessor::isNonArcticLand(nt) &&
                    (nt & 0x1F) < 0x10 &&
                    (nt & Colonize::TerrainFeature::Hills) == 0 &&
                    randRange(ctx.rng, 0, 1) == 0) {
                    ctx.layer0[nIdx] = static_cast<uint8_t>(nt | Colonize::TerrainFeature::LightForest);
                }
            }
        } else {
            ctx.layer0 = std::move(snapshot);
        }
    }
}

void ClassicDosMapGenerator::applyPolarPassagesAndArcticCaps(GenerationContext& ctx) {
    const int w = ctx.w;
    const int h = ctx.h;

    if (ctx.polarPassage == 1) {
        const int endY = std::min(4, h);
        for (int y = 0; y < endY; ++y) {
            for (int x = 0; x < w; ++x) {
                ctx.layer0[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)] = MapPostProcessor::kOcean;
            }
        }
    } else {
        const int startY = std::max(0, h - 4);
        for (int y = startY; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                ctx.layer0[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)] = MapPostProcessor::kOcean;
            }
        }
    }

    const int westClearEnd = std::min(2, w);
    const int eastClearStart = std::max(0, w - 3);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < westClearEnd; ++x) {
            ctx.layer0[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)] = MapPostProcessor::kOcean;
        }
        for (int x = eastClearStart; x < w; ++x) {
            ctx.layer0[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)] = MapPostProcessor::kOcean;
        }
    }

    if (h >= 4 && w >= 6) {
        const int arcticScatter = std::max(
            2,
            static_cast<int>(std::lround(40.0 * static_cast<double>(w) / static_cast<double>(Colonize::MAP_WIDTH)))
        );
        for (int i = 0; i < arcticScatter; ++i) {
            const int xTop = randRange(ctx.rng, 2, w - 3);
            ctx.layer0[static_cast<size_t>(1) * static_cast<size_t>(w) + static_cast<size_t>(xTop)] = MapPostProcessor::kArctic;
            const int xBot = randRange(ctx.rng, 2, w - 3);
            ctx.layer0[static_cast<size_t>(h - 2) * static_cast<size_t>(w) + static_cast<size_t>(xBot)] = MapPostProcessor::kArctic;
        }

        auto convertPolarRow1 = [&](int rowY) {
            for (int x = 2; x <= w - 3; ++x) {
                const size_t idx = static_cast<size_t>(rowY) * static_cast<size_t>(w) + static_cast<size_t>(x);
                if (MapPostProcessor::isNonArcticLand(ctx.layer0[idx])) {
                    ctx.layer0[idx] = MapPostProcessor::kArctic;
                }
            }
        };
        convertPolarRow1(1);
        convertPolarRow1(h - 2);
    }

    if (h >= 6 && w >= 6) {
        auto convertPolarRow2 = [&](int rowY) {
            for (int x = 2; x <= w - 3; ++x) {
                const size_t idx = static_cast<size_t>(rowY) * static_cast<size_t>(w) + static_cast<size_t>(x);
                if (MapPostProcessor::isNonArcticLand(ctx.layer0[idx])) {
                    ctx.layer0[idx] = (randRange(ctx.rng, 0, 1) == 0) ? MapPostProcessor::kArctic : 0x00;
                }
            }
        };
        convertPolarRow2(2);
        convertPolarRow2(h - 3);
    }

    if (h >= 8 && w >= 6) {
        auto convertPolarRow3 = [&](int rowY) {
            for (int x = 2; x <= w - 3; ++x) {
                const size_t idx = static_cast<size_t>(rowY) * static_cast<size_t>(w) + static_cast<size_t>(x);
                if (MapPostProcessor::isNonArcticLand(ctx.layer0[idx]) && randRange(ctx.rng, 0, 1) == 0) {
                    ctx.layer0[idx] = 0x00; // Tundra
                }
            }
        };
        convertPolarRow3(3);
        convertPolarRow3(h - 4);
    }
}

} // namespace Viceroy
