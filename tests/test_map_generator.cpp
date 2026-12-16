#include <algorithm>
#include <array>
#include <cassert>
#include <filesystem>
#include <iostream>
#include <queue>
#include <random>
#include <set>
#include <tuple>
#include <vector>

#include "colonize/GameData.h"
#include "colonize/Map.h"
#include "colonize/SaveGame.h"
#include "game/CombatSystem.h"
#include "game/FogOfWarSystem.h"
#include "game/GameState.h"
#include "game/MovementSystem.h"
#include "game/NativeSystem.h"
#include "game/NewGameSetupSystem.h"
#include "game/UnitActionSystem.h"
#include "game/mapgen/ClassicDosMapGenerator.h"
#include "game/mapgen/IMapGenerator.h"
#include "game/mapgen/MapGeneratorRegistry.h"
#include "game/mapgen/MapPostProcessor.h"
#include "game/mapgen/TribePlacementSystem.h"
#include "models/Colony.h"
#include "rendering/TileRenderer.h"
#include "TestFixturePaths.h"

namespace {

constexpr uint8_t kArctic = Colonize::TerrainFeature::Sea | 0x00;  // 0x18
constexpr uint8_t kSeaLane = Colonize::TerrainFeature::Sea | 0x02; // 0x1A

bool isOpenWater(uint8_t l0) {
    return (l0 & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea &&
           (l0 & Colonize::TerrainFeature::TerrainTypeMask) != 0;
}

bool isLandTile(uint8_t l0) {
    return (l0 & Colonize::TerrainFeature::Sea) != Colonize::TerrainFeature::Sea;
}

struct MapStats {
    int landTiles = 0;
    int waterTiles = 0;
    int arcticTiles = 0;
    int seaLaneTiles = 0;
    int forestTiles = 0;
    int hillTiles = 0;
    int mountainTiles = 0;
    int riverTiles = 0;
    int majorRiverTiles = 0;
    int marshOrSwampTiles = 0;
    std::array<int, 8> biomeCounts{};
    int continents = 0;
    double meanContinentSize = 0.0;
};

MapStats collectStats(const Viceroy::GameState& state) {
    MapStats stats;
    const int w = state.getMapWidth();
    const int h = state.getMapHeight();

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const uint8_t l0 = state.getTile(0, x, y).full;
            if ((l0 & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea) {
                const uint8_t seaType = l0 & Colonize::TerrainFeature::TerrainTypeMask;
                if (seaType == 0) {
                    ++stats.arcticTiles;
                } else {
                    ++stats.waterTiles;
                    if (seaType == 2) {
                        ++stats.seaLaneTiles;
                    }
                }
                continue;
            }

            ++stats.landTiles;
            const int base = l0 & Colonize::TerrainFeature::TerrainTypeMask;
            ++stats.biomeCounts[base];
            if (base == 6 || base == 7) {
                ++stats.marshOrSwampTiles;
            }
            if ((l0 & Colonize::TerrainFeature::ForestMask) == Colonize::TerrainFeature::LightForest) {
                ++stats.forestTiles;
            }
            const bool hasMtn = (l0 & 0xA0) == 0xA0;
            const bool hasHill = (l0 & Colonize::TerrainFeature::Hills) != 0 &&
                                 (l0 & Colonize::TerrainFeature::Mountain) == 0;
            if (hasMtn) {
                ++stats.mountainTiles;
            } else if (hasHill) {
                ++stats.hillTiles;
            }
            if ((l0 & Colonize::TerrainFeature::MajorRiver) == Colonize::TerrainFeature::MajorRiver) {
                ++stats.majorRiverTiles;
                ++stats.riverTiles;
            } else if ((l0 & Colonize::TerrainFeature::River) != 0) {
                ++stats.riverTiles;
            }
        }
    }

    // Count 8-connected continents of non-arctic land
    static constexpr int kDx8[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    static constexpr int kDy8[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    std::vector<uint8_t> visited(static_cast<size_t>(w) * static_cast<size_t>(h), 0);
    std::queue<int> q;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
            if (visited[idx] || !isLandTile(state.getTile(0, x, y).full)) {
                continue;
            }
            ++stats.continents;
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
                    if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
                    const size_t nIdx = static_cast<size_t>(ny) * static_cast<size_t>(w) + static_cast<size_t>(nx);
                    if (!visited[nIdx] && isLandTile(state.getTile(0, nx, ny).full)) {
                        visited[nIdx] = 1;
                        q.push(static_cast<int>(nIdx));
                    }
                }
            }
        }
    }
    stats.meanContinentSize = (stats.continents > 0)
        ? (static_cast<double>(stats.landTiles) / static_cast<double>(stats.continents))
        : 0.0;
    return stats;
}

void verifyWorldInvariants(const Viceroy::GameState& state, int expectedWidth, int expectedHeight) {
    assert(state.getMapWidth() == expectedWidth);
    assert(state.getMapHeight() == expectedHeight);
    assert(state.getHeader().isRandomMap == 1);
    assert(state.getTail().mapFeatureSeed != 0);
    assert(state.getTail().prngState != 0);
    assert(state.getTail().colonyLayoutSeed != 0);

    // Top and bottom border rows must be 100% Arctic (0x18)
    for (int x = 0; x < expectedWidth; ++x) {
        assert(state.getTile(0, x, 0).full == kArctic);
        assert(state.getTile(0, x, expectedHeight - 1).full == kArctic);
    }

    // West and East border columns (1..h-2) must be 100% Sea Lane (0x1A)
    for (int y = 1; y <= expectedHeight - 2; ++y) {
        assert(state.getTile(0, 0, y).full == kSeaLane);
        assert(state.getTile(0, 1, y).full == kSeaLane);
        assert(state.getTile(0, expectedWidth - 2, y).full == kSeaLane);
        assert(state.getTile(0, expectedWidth - 1, y).full == kSeaLane);
    }

    static constexpr int kDx20[20] = {
        0, 1, 0, -1, -1, 1, 1, -1, 0, 2, 0, -2, -1, 1, -1, 1, -2, -2, 2, 2
    };
    static constexpr int kDy20[20] = {
        -1, 0, 1, 0, -1, -1, 1, 1, -2, 0, 2, 0, -2, -2, 2, 2, -1, 1, -1, 1
    };

    std::array<int, 16> expectedContinentTiles{};
    int pacificTiles = 0;
    int suppressedFisheryTiles = 0;

    for (int y = 0; y < expectedHeight; ++y) {
        for (int x = 0; x < expectedWidth; ++x) {
            const uint8_t l0 = state.getTile(0, x, y).full;
            const uint8_t l1 = state.getTile(1, x, y).full;
            const uint8_t l2 = state.getTile(2, x, y).full;

            // Unexplored nibble 0xF0 across the whole map
            assert((l2 & 0xF0) == 0xF0);

            if (isLandTile(l0)) {
                // Zero un-normalized HeavyForest (0x10)
                assert((l0 & Colonize::TerrainFeature::ForestMask) != Colonize::TerrainFeature::HeavyForest);

                // Zero Hills or Mountains carrying forest bits
                const bool isHillOrMtn = (l0 & Colonize::TerrainFeature::Hills) != 0;
                if (isHillOrMtn) {
                    assert((l0 & Colonize::TerrainFeature::ForestMask) == 0);
                }

                // Non-zero continent ID 1..15 in Layer 2
                const uint8_t cid = l2 & 0x0F;
                assert(cid >= 1 && cid <= 15);
                if (expectedContinentTiles[cid] < 65535) {
                    ++expectedContinentTiles[cid];
                }
            } else if (isOpenWater(l0)) {
                if ((l1 & 0x20) != 0) {
                    ++pacificTiles;
                }
                bool nearLand = false;
                for (int k = 0; k < 20; ++k) {
                    const int nx = x + kDx20[k];
                    const int ny = y + kDy20[k];
                    if (nx >= 0 && nx < expectedWidth && ny >= 0 && ny < expectedHeight) {
                        if (isLandTile(state.getTile(0, nx, ny).full)) {
                            nearLand = true;
                            break;
                        }
                    }
                }
                if (nearLand) {
                    // Tiles close to land must never have open-ocean fishery suppression (0x04)
                    assert((l1 & 0x04) == 0);
                } else {
                    assert((l1 & 0x04) != 0);
                    ++suppressedFisheryTiles;
                }
            } else {
                // Arctic tile
                assert(l0 == kArctic);
            }
        }
    }

    assert(pacificTiles > 0);
    assert(suppressedFisheryTiles > 0);

    for (int cid = 1; cid <= 15; ++cid) {
        assert(state.getTail().continentTotalTiles[cid] == expectedContinentTiles[cid]);
    }
}

void testDeterministicGeneration() {
    Viceroy::ClassicDosMapGenerator generator;
    Viceroy::MapGenParams params;
    auto s1 = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Explorer, Colonize::Nation::English, "Alpha");
    auto s2 = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Explorer, Colonize::Nation::English, "Alpha");
    auto s3 = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Explorer, Colonize::Nation::English, "Alpha");

    generator.generate(*s1, params, 12345u);
    generator.generate(*s2, params, 12345u);
    generator.generate(*s3, params, 67890u);

    assert(s1->getTail().mapFeatureSeed == s2->getTail().mapFeatureSeed);
    assert(s1->getTail().prngState == s2->getTail().prngState);
    assert(s1->getTail().colonyLayoutSeed == s2->getTail().colonyLayoutSeed);

    bool diffFromSeed3 = false;
    for (int layer = 0; layer < 4; ++layer) {
        const auto& a = s1->getMapData().layer[layer];
        const auto& b = s2->getMapData().layer[layer];
        const auto& c = s3->getMapData().layer[layer];
        assert(a.size() == b.size());
        for (size_t i = 0; i < a.size(); ++i) {
            assert(a[i].full == b[i].full);
            if (a[i].full != c[i].full) {
                diffFromSeed3 = true;
            }
        }
    }
    assert(diffFromSeed3);
    std::cout << "[PASS] testDeterministicGeneration" << std::endl;
}

void testDefaultWorldInvariants() {
    Viceroy::ClassicDosMapGenerator generator;
    Viceroy::MapGenParams params;
    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::Spanish, "Columbus");
    generator.generate(*state, params, 777u);

    verifyWorldInvariants(*state, Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT);

    const MapStats stats = collectStats(*state);
    const int total = Colonize::MAP_WIDTH * Colonize::MAP_HEIGHT;
    const double landRatio = static_cast<double>(stats.landTiles) / static_cast<double>(total);
    assert(landRatio >= 0.15 && landRatio <= 0.65);

    int distinctBiomes = 0;
    for (int c : stats.biomeCounts) {
        if (c > 0) ++distinctBiomes;
    }
    assert(distinctBiomes >= 4);
    assert(stats.forestTiles > 0);
    assert(stats.hillTiles > 0);
    assert(stats.mountainTiles > 0);
    assert(stats.riverTiles > 0);

    std::cout << "[PASS] testDefaultWorldInvariants (land=" << stats.landTiles
              << ", biomes=" << distinctBiomes
              << ", rivers=" << stats.riverTiles << ")" << std::endl;
}

void testCustomizationParameters() {
    Viceroy::ClassicDosMapGenerator generator;
    constexpr std::array<uint32_t, 6> kSeeds = {101u, 202u, 303u, 404u, 505u, 606u};

    // 1. LandMass: Large > Small
    long smallLand = 0;
    long largeLand = 0;
    for (uint32_t seed : kSeeds) {
        Viceroy::MapGenParams pSmall;
        pSmall.landMass = Viceroy::MapGenParams::LandMass::Small;
        auto sSmall = Viceroy::GameState::createNewGame(
            Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Small");
        generator.generate(*sSmall, pSmall, seed);
        smallLand += collectStats(*sSmall).landTiles;

        Viceroy::MapGenParams pLarge;
        pLarge.landMass = Viceroy::MapGenParams::LandMass::Large;
        auto sLarge = Viceroy::GameState::createNewGame(
            Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Large");
        generator.generate(*sLarge, pLarge, seed);
        largeLand += collectStats(*sLarge).landTiles;
    }
    assert(largeLand > smallLand);

    // 2. Temperature: Cold has more Tundra (0); Warm has more Savannah (5) + Desert (1)
    long coldTundra = 0;
    long warmTundra = 0;
    long coldWarmBiomes = 0;
    long warmWarmBiomes = 0;
    for (uint32_t seed : kSeeds) {
        Viceroy::MapGenParams pCold;
        pCold.temperature = Viceroy::MapGenParams::Temperature::Cold;
        auto sCold = Viceroy::GameState::createNewGame(
            Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Cold");
        generator.generate(*sCold, pCold, seed);
        const auto stCold = collectStats(*sCold);
        coldTundra += stCold.biomeCounts[0];
        coldWarmBiomes += stCold.biomeCounts[1] + stCold.biomeCounts[5];

        Viceroy::MapGenParams pWarm;
        pWarm.temperature = Viceroy::MapGenParams::Temperature::Warm;
        auto sWarm = Viceroy::GameState::createNewGame(
            Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Warm");
        generator.generate(*sWarm, pWarm, seed);
        const auto stWarm = collectStats(*sWarm);
        warmTundra += stWarm.biomeCounts[0];
        warmWarmBiomes += stWarm.biomeCounts[1] + stWarm.biomeCounts[5];
    }
    assert(coldTundra > warmTundra);
    assert(warmWarmBiomes > coldWarmBiomes);

    // 3. Climate: Wet produces more moisture (marsh/swamp/rivers) than Arid
    long aridWetCount = 0;
    long wetWetCount = 0;
    long aridRivers = 0, wetRivers = 0;
    long aridMajorRivers = 0, wetMajorRivers = 0;
    long aridMarshSwamp = 0, wetMarshSwamp = 0;
    for (uint32_t i = 0; i < 20; ++i) {
        const uint32_t seed = 101u + i * 101u;
        Viceroy::MapGenParams pArid;
        pArid.climate = Viceroy::MapGenParams::Climate::Arid;
        auto sArid = Viceroy::GameState::createNewGame(
            Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Arid");
        generator.generate(*sArid, pArid, seed);
        const auto stArid = collectStats(*sArid);
        aridRivers += stArid.riverTiles;
        aridMajorRivers += stArid.majorRiverTiles;
        aridMarshSwamp += stArid.marshOrSwampTiles;
        aridWetCount += stArid.riverTiles + stArid.marshOrSwampTiles;

        Viceroy::MapGenParams pWet;
        pWet.climate = Viceroy::MapGenParams::Climate::Wet;
        auto sWet = Viceroy::GameState::createNewGame(
            Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Wet");
        generator.generate(*sWet, pWet, seed);
        const auto stWet = collectStats(*sWet);
        wetRivers += stWet.riverTiles;
        wetMajorRivers += stWet.majorRiverTiles;
        wetMarshSwamp += stWet.marshOrSwampTiles;
        wetWetCount += stWet.riverTiles + stWet.marshOrSwampTiles;
    }
    assert(wetMarshSwamp > aridMarshSwamp);
    assert(wetRivers > aridRivers);
    assert(wetMajorRivers > aridMajorRivers);
    assert(wetWetCount > aridWetCount);

    // 4. LandForm: Continents > Archipelago in total land / mean continent size
    long archLand = 0;
    long contLand = 0;
    double archMeanSize = 0.0;
    double contMeanSize = 0.0;
    for (uint32_t seed : kSeeds) {
        Viceroy::MapGenParams pArch;
        pArch.landForm = Viceroy::MapGenParams::LandForm::Archipelago;
        auto sArch = Viceroy::GameState::createNewGame(
            Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Arch");
        generator.generate(*sArch, pArch, seed);
        verifyWorldInvariants(*sArch, Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT);
        const auto stArch = collectStats(*sArch);
        archLand += stArch.landTiles;
        archMeanSize += stArch.meanContinentSize;

        Viceroy::MapGenParams pCont;
        pCont.landForm = Viceroy::MapGenParams::LandForm::Continents;
        auto sCont = Viceroy::GameState::createNewGame(
            Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Cont");
        generator.generate(*sCont, pCont, seed);
        verifyWorldInvariants(*sCont, Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT);
        const auto stCont = collectStats(*sCont);
        contLand += stCont.landTiles;
        contMeanSize += stCont.meanContinentSize;
    }
    assert(contLand > archLand);
    assert(contMeanSize > archMeanSize);

    std::cout << "[PASS] testCustomizationParameters" << std::endl;
}

void testNewWorldRandomParams() {
    Viceroy::ClassicDosMapGenerator generator;
    bool sawValue3 = false;
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        const auto params = generator.createRandomParams(
            Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT, seed);
        assert(params.width == Colonize::MAP_WIDTH);
        assert(params.height == Colonize::MAP_HEIGHT);
        assert(params.generatorId == Viceroy::ClassicDosMapGenerator::kId);
        const int lm = Viceroy::ClassicDosMapGenerator::effectiveLandMass(params);
        const int lf = Viceroy::ClassicDosMapGenerator::effectiveLandForm(params);
        const int temp = Viceroy::ClassicDosMapGenerator::effectiveTemperature(params);
        const int clim = Viceroy::ClassicDosMapGenerator::effectiveClimate(params);
        const int ageVal = Viceroy::ClassicDosMapGenerator::effectiveAge(params);
        assert(lm >= 0 && lm <= 3);
        assert(lf >= 0 && lf <= 3);
        assert(temp >= 0 && temp <= 3);
        assert(clim >= 0 && clim <= 3);
        assert(ageVal >= 0 && ageVal <= 3);

        if (lm == 3 || lf == 3 || temp == 3 || clim == 3 || ageVal == 3) {
            sawValue3 = true;
        }
    }
    assert(sawValue3);

    // Explicitly verify all-3 MS-DOS edge parameters generate a valid world
    Viceroy::MapGenParams maxParams;
    maxParams.setExtraParam(Viceroy::ClassicDosMapGenerator::kParamRawLandMass, 3);
    maxParams.setExtraParam(Viceroy::ClassicDosMapGenerator::kParamRawLandForm, 3);
    maxParams.setExtraParam(Viceroy::ClassicDosMapGenerator::kParamRawTemperature, 3);
    maxParams.setExtraParam(Viceroy::ClassicDosMapGenerator::kParamRawClimate, 3);
    maxParams.setExtraParam(Viceroy::ClassicDosMapGenerator::kParamAge, 3);
    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Viceroy, Colonize::Nation::French, "Cartier");
    generator.generate(*state, maxParams, 999u);
    verifyWorldInvariants(*state, Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT);

    std::cout << "[PASS] testNewWorldRandomParams" << std::endl;
}

void testCustomWorldDimensions() {
    Viceroy::ClassicDosMapGenerator generator;
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    struct DimCase {
        int w;
        int h;
        uint32_t seed;
    };
    const std::array<DimCase, 2> cases = {{{36, 44, 5150u}, {100, 120, 8181u}}};

    for (const auto& c : cases) {
        Viceroy::MapGenParams params;
        params.width = c.w;
        params.height = c.h;

        auto state = Viceroy::GameState::createNewGame(
            Colonize::Difficulty::Explorer, Colonize::Nation::Dutch, "De Ruyter", c.w, c.h);
        state->setGameData(&gameData);
        generator.generate(*state, params, c.seed);

        verifyWorldInvariants(*state, c.w, c.h);
        const MapStats stats = collectStats(*state);
        const double landRatio = static_cast<double>(stats.landTiles) / static_cast<double>(c.w * c.h);
        assert(landRatio >= 0.12 && landRatio <= 0.70);

        // SaveGame serialization round-trip preserves custom dimensions & tiles
        const std::filesystem::path tmpSav =
            std::filesystem::temp_directory_path() / ("viceroy_mapgen_test_" + std::to_string(c.w) + ".sav");
        assert(state->toSaveGame().save(tmpSav.string()));

        Colonize::SaveGame loadedSav;
        assert(loadedSav.load(tmpSav.string()));
        std::filesystem::remove(tmpSav);

        assert(loadedSav.getMapWidth() == c.w);
        assert(loadedSav.getMapHeight() == c.h);
        for (int y = 0; y < c.h; ++y) {
            for (int x = 0; x < c.w; ++x) {
                assert(loadedSav.getTile(0, x, y).full == state->getTile(0, x, y).full);
                assert(loadedSav.getTile(1, x, y).full == state->getTile(1, x, y).full);
                assert(loadedSav.getTile(2, x, y).full == state->getTile(2, x, y).full);
            }
        }

        // NewGameSetupSystem spawns starting expedition cleanly on generated custom-size world
        const int shipIdx = Viceroy::NewGameSetupSystem::initializeStartingExpeditions(
            *state, gameData, false, c.seed);
        assert(shipIdx >= 0);
        const auto* ship = state->getUnit(shipIdx);
        assert(ship != nullptr);
        assert(ship->type == static_cast<uint8_t>(Colonize::UnitType::Merchantman));
        assert(!ship->isInEuropeOrTransit());
        assert(ship->x >= 0 && ship->x < c.w);
        assert(ship->y >= 0 && ship->y < c.h);
        assert(Viceroy::MovementSystem::isSeaLane(*state, ship->x, ship->y));
        assert(Viceroy::FogOfWarSystem::isTileVisible(*state, static_cast<int>(ship->owner), ship->x, ship->y));
    }

    std::cout << "[PASS] testCustomWorldDimensions" << std::endl;
}

class SingleIslandTestGenerator final : public Viceroy::IMapGenerator {
public:
    static constexpr const char* kId = "test_single_island";

    Viceroy::MapGeneratorDescriptor getDescriptor() const override {
        return {
            kId,
            "Test Single Island",
            "Synthetic custom IMapGenerator verifying MapPostProcessor contracts.",
            true,
            false
        };
    }

    Viceroy::MapGenParams createRandomParams(
        int width,
        int height,
        std::optional<uint32_t> seed
    ) const override {
        Viceroy::MapGenParams params;
        params.width = std::clamp(width, Colonize::MIN_MAP_WIDTH, Colonize::MAX_MAP_WIDTH);
        params.height = std::clamp(height, Colonize::MIN_MAP_HEIGHT, Colonize::MAX_MAP_HEIGHT);
        params.generatorId = kId;
        params.seed = seed;
        return params;
    }

    void generate(
        Viceroy::GameState& state,
        const Viceroy::MapGenParams& params,
        std::optional<uint32_t> seed
    ) const override {
        const int w = std::clamp(params.width, Colonize::MIN_MAP_WIDTH, Colonize::MAX_MAP_WIDTH);
        const int h = std::clamp(params.height, Colonize::MIN_MAP_HEIGHT, Colonize::MAX_MAP_HEIGHT);
        state.resizeMap(w, h);

        std::vector<uint8_t> layer0(
            static_cast<size_t>(w) * static_cast<size_t>(h),
            Viceroy::MapPostProcessor::kOcean
        );

        const int cx = w / 2;
        const int cy = h / 2;
        for (int dy = -6; dy <= 6; ++dy) {
            for (int dx = -5; dx <= 5; ++dx) {
                const int x = std::clamp(cx + dx, 4, w - 5);
                const int y = std::clamp(cy + dy, 4, h - 5);
                const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
                // Mix Grassland, Forest, and Hills (including HeavyForest+Hills to test normalization)
                layer0[idx] = (dx == 0 && dy == 0)
                    ? static_cast<uint8_t>(4 | Colonize::TerrainFeature::Hills | Colonize::TerrainFeature::HeavyForest)
                    : static_cast<uint8_t>(4 | Colonize::TerrainFeature::HeavyForest);
            }
        }

        const uint32_t resolvedSeed = seed.has_value()
            ? *seed
            : (params.seed.has_value() ? *params.seed : 4242u);
        std::mt19937 rng(resolvedSeed);
        Viceroy::MapPostProcessor::finalize(state, layer0, rng);
    }
};

void testRegistryAndCustomGeneratorPlugin() {
    auto registry = Viceroy::MapGeneratorRegistry::createDefault();
    assert(registry.hasGenerator(Viceroy::ClassicDosMapGenerator::kId));
    assert(!registry.hasGenerator("unknown_id"));

    auto fallback = registry.createOrDefault("unknown_id");
    assert(fallback != nullptr);
    assert(fallback->getDescriptor().id == Viceroy::ClassicDosMapGenerator::kId);

    registry.registerGenerator(
        SingleIslandTestGenerator::kId,
        []() { return std::make_unique<SingleIslandTestGenerator>(); }
    );
    assert(registry.hasGenerator(SingleIslandTestGenerator::kId));

    const auto descriptors = registry.listDescriptors();
    assert(descriptors.size() == 2);

    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    // Run shared engine-contract invariant suite across EVERY registered generator
    for (const auto& desc : descriptors) {
        auto gen = registry.create(desc.id);
        assert(gen != nullptr);
        const auto params = gen->createRandomParams(Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT, 31337u);
        auto state = Viceroy::GameState::createNewGame(
            Colonize::Difficulty::Explorer, Colonize::Nation::English, "Tester",
            params.width, params.height);
        state->setGameData(&gameData);
        gen->generate(*state, params, 31337u);

        verifyWorldInvariants(*state, params.width, params.height);

        const int shipIdx = Viceroy::NewGameSetupSystem::initializeStartingExpeditions(
            *state, gameData, false, 31337u);
        assert(shipIdx >= 0);
        const auto* ship = state->getUnit(shipIdx);
        assert(ship != nullptr);
        assert(Viceroy::MovementSystem::isSeaLane(*state, ship->x, ship->y));
    }

    std::cout << "[PASS] testRegistryAndCustomGeneratorPlugin" << std::endl;
}

void testArcticTileHelper() {
    assert(Viceroy::TileRenderer::isArcticTile(Viceroy::MapPostProcessor::kOcean, 0, 72));
    assert(Viceroy::TileRenderer::isArcticTile(Viceroy::MapPostProcessor::kOcean, 71, 72));
    assert(Viceroy::TileRenderer::isArcticTile(Viceroy::MapPostProcessor::kArctic, 1, 72));
    assert(!Viceroy::TileRenderer::isArcticTile(Viceroy::MapPostProcessor::kOcean, 10, 72));
    assert(!Viceroy::TileRenderer::isArcticTile(Viceroy::MapPostProcessor::kSeaLane, 10, 72));
    assert(!Viceroy::TileRenderer::isArcticTile(0x00, 10, 72)); // Tundra on non-border row is not Arctic
    assert(Viceroy::TileRenderer::getTerrainTileIndex(Viceroy::MapPostProcessor::kArctic, 1, 72) == 9);
    std::cout << "[PASS] testArcticTileHelper" << std::endl;
}

void verifyTribePlacementInvariants(
    const Viceroy::GameState& state,
    const Colonize::GameData& gameData,
    const Viceroy::TribePlacementResult& res
) {
    const int w = state.getMapWidth();
    const int h = state.getMapHeight();
    const auto& tribes = state.getTribes();
    assert(static_cast<int>(tribes.size()) == res.villagesPlaced);
    assert(res.capitalsPlaced >= 6);
    assert(res.villagesPlaced >= res.capitalsPlaced);
    assert(res.bravesSpawned == res.villagesPlaced);
    assert(res.tilesClaimed > res.villagesPlaced);

    // Check IndianRelationsData initialization
    for (int t = 0; t < Colonize::NUM_INDIAN_NATIONS; ++t) {
        const auto& rel = state.getIndianRelations()[t];
        assert(rel.level == gameData.getTribes()[t].techLevel);
        for (int n = 0; n < Colonize::NUM_NATIONS; ++n) {
            assert(rel.aggr[n].aggr <= 30);
        }
    }

    // Check each village's terrain, flags, population, ownership, and starting Brave
    for (size_t vi = 0; vi < tribes.size(); ++vi) {
        const auto& v = tribes[vi];
        assert(v.x >= 1 && v.x < w - 1);
        assert(v.y >= 1 && v.y < h - 1);
        assert(v.nation >= 4 && v.nation <= 11);
        const int tIdx = Viceroy::NativeSystem::getNormalizedNation(v.nation);
        const int expectedPop = 3 + 2 * gameData.getTribes()[tIdx].techLevel;
        assert(v.population == expectedPop);
        assert(v.mission == -1);

        const uint8_t l0 = state.getTile(0, v.x, v.y).full;
        const uint8_t l1 = state.getTile(1, v.x, v.y).full;
        const uint8_t l2 = state.getTile(2, v.x, v.y).full;
        assert(Viceroy::MapPostProcessor::isNonArcticLand(l0));
        assert((l0 & Colonize::TerrainFeature::Hills) == 0);
        const uint8_t base = l0 & Colonize::TerrainFeature::TerrainTypeMask;
        assert(base == 0 || (base >= 2 && base <= 6));
        assert((l1 & 0x02) != 0);
        assert(((l2 >> 4) & 0x0F) == v.nation);
    }

    int ownedLandTiles = 0;
    int unownedLandTiles = 0;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const uint8_t l0 = state.getTile(0, x, y).full;
            const uint8_t owner = (state.getTile(2, x, y).full >> 4) & 0x0F;
            if (!Viceroy::MapPostProcessor::isNonArcticLand(l0)) {
                assert(owner == 0x0F);
                continue;
            }
            if (owner >= 4 && owner <= 11) {
                ++ownedLandTiles;
                // Every initial owned land tile must be in the vicinity of a village of that tribe
                bool nearOwnVillage = false;
                for (const auto& v : tribes) {
                    if (v.nation == owner &&
                        std::max(std::abs(static_cast<int>(v.x) - x),
                                 std::abs(static_cast<int>(v.y) - y)) <= 2) {
                        nearOwnVillage = true;
                        break;
                    }
                }
                assert(nearOwnVillage);
            } else {
                assert(owner == 0x0F);
                ++unownedLandTiles;
            }
        }
    }
    assert(ownedLandTiles > res.villagesPlaced);
    assert(unownedLandTiles > 0);

    int braveCount = 0;
    for (const auto& u : state.getUnits()) {
        if (u.type == static_cast<uint8_t>(Colonize::UnitType::Brave)) {
            ++braveCount;
            assert(u.owner >= 4 && u.owner <= 11);
            assert(u.homeSettlementIdx >= 0 && u.homeSettlementIdx < static_cast<int>(tribes.size()));
            assert(u.owner == tribes[u.homeSettlementIdx].nation);
            assert((state.getTile(1, u.x, u.y).full & 0x01) != 0);
            assert(Viceroy::MapPostProcessor::isNonArcticLand(state.getTile(0, u.x, u.y).full));
        }
    }
    assert(braveCount == res.villagesPlaced);
}

void testTribePlacementRandomWorld() {
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    Viceroy::ClassicDosMapGenerator generator;
    Viceroy::MapGenParams params;
    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Conquistador, Colonize::Nation::English, "Raleigh",
        params.width, params.height, false);
    state->setGameData(&gameData);
    generator.generate(*state, params, 777u);

    const auto res = Viceroy::TribePlacementSystem::populateTribes(*state, gameData, false, 777u);
    verifyTribePlacementInvariants(*state, gameData, res);

    // Check Colony founding sees Indian land claim on a claimed tile adjacent to a village
    const auto& v0 = state->getTribes().front();
    int claimedX = -1, claimedY = -1;
    for (int dy = -1; dy <= 1 && claimedX < 0; ++dy) {
        for (int dx = -1; dx <= 1 && claimedX < 0; ++dx) {
            if (dx == 0 && dy == 0) continue;
            const int tx = static_cast<int>(v0.x) + dx;
            const int ty = static_cast<int>(v0.y) + dy;
            if (((state->getTile(2, tx, ty).full >> 4) & 0x0F) == v0.nation &&
                (state->getTile(0, tx, ty).full & 0xA0) != 0xA0) {
                claimedX = tx;
                claimedY = ty;
            }
        }
    }
    assert(claimedX >= 0);

    Colonize::UnitData founder{};
    founder.x = static_cast<uint8_t>(claimedX);
    founder.y = static_cast<uint8_t>(claimedY);
    founder.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    founder.owner = static_cast<uint8_t>(Colonize::Nation::English);
    founder.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    founder.transportChain.prevUnitIdx = -1;
    founder.transportChain.nextUnitIdx = -1;
    const int founderIdx = state->addUnit(founder);
    const auto check = Viceroy::UnitActionSystem::checkColonyFoundingEligibility(*state, founderIdx, &gameData);
    assert(check.status == Viceroy::UnitActionSystem::FoundColonyStatus::Ok);
    assert(check.isOnIndianLand);
    assert(check.indianTribeId == Viceroy::NativeSystem::getNormalizedNation(v0.nation));
    state->removeUnit(founderIdx);

    // Verify Brave patrolling onto an adjacent unowned land tile claims it in Layer 2
    int braveIdx = -1;
    int targetX = -1, targetY = -1;
    for (size_t i = 0; i < state->getUnits().size() && targetX < 0; ++i) {
        const auto& u = state->getUnits()[i];
        if (u.type != static_cast<uint8_t>(Colonize::UnitType::Brave)) continue;
        for (int dy = -1; dy <= 1 && targetX < 0; ++dy) {
            for (int dx = -1; dx <= 1 && targetX < 0; ++dx) {
                if (dx == 0 && dy == 0) continue;
                const int nx = static_cast<int>(u.x) + dx;
                const int ny = static_cast<int>(u.y) + dy;
                if (nx >= 1 && nx < state->getMapWidth() - 1 &&
                    ny >= 1 && ny < state->getMapHeight() - 1 &&
                    Viceroy::MapPostProcessor::isNonArcticLand(state->getTile(0, nx, ny).full) &&
                    ((state->getTile(2, nx, ny).full >> 4) & 0x0F) == 0x0F &&
                    !state->getColonyAt(nx, ny)) {
                    braveIdx = static_cast<int>(i);
                    targetX = nx;
                    targetY = ny;
                }
            }
        }
    }
    assert(braveIdx >= 0);
    const uint8_t braveOwner = state->getUnit(braveIdx)->owner;
    const auto moveRes = Viceroy::MovementSystem::executeMove(*state, gameData, braveIdx, targetX, targetY);
    assert(moveRes.status == Viceroy::MoveResultStatus::Success);
    assert(((state->getTile(2, targetX, targetY).full >> 4) & 0x0F) == braveOwner);

    // Ensure claimUnownedLandForTribe never overwrites European colony land (owner 0..3)
    auto colonyTile = state->getTile(2, targetX, targetY);
    colonyTile.full = static_cast<uint8_t>((0u << 4) | (colonyTile.full & 0x0F));
    state->setTile(2, targetX, targetY, colonyTile);
    assert(!Viceroy::TribePlacementSystem::claimUnownedLandForTribe(*state, targetX, targetY, braveOwner));
    assert(((state->getTile(2, targetX, targetY).full >> 4) & 0x0F) == 0);

    std::cout << "[PASS] testTribePlacementRandomWorld (capitals=" << res.capitalsPlaced
              << ", villages=" << res.villagesPlaced
              << ", claimed=" << res.tilesClaimed << ")" << std::endl;
}

void testTribePlacementAmericaMap() {
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));
    assert(!gameData.getTribeDispersal(0).empty()); // TRIBE.TXT @INCA loaded

    Colonize::Map americaMap;
    assert(americaMap.load(ViceroyTest::getAssetPath("AMER2.MP")));

    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::Spanish, "Columbus",
        americaMap.getWidth(), americaMap.getHeight(), false);
    state->setGameData(&gameData);
    state->getHeader().isRandomMap = 0;
    state->setMapData(americaMap.toSaveGameMapData());
    state->recomputeTailConnectivity();

    const auto res = Viceroy::TribePlacementSystem::populateTribes(*state, gameData, true, 1234u);
    assert(res.capitalsPlaced == Colonize::NUM_INDIAN_NATIONS);
    assert(res.villagesPlaced >= 30);
    verifyTribePlacementInvariants(*state, gameData, res);

    // Inca (level 3) should accumulate greater hill/mountain gold treasury than nomadic tribes (level 0)
    const int incaGold = state->getIndianRelations()[0].tribalGoldTreasury;
    const int siouxGold = state->getIndianRelations()[6].tribalGoldTreasury;
    assert(incaGold > 0);
    assert(incaGold > siouxGold);

    std::cout << "[PASS] testTribePlacementAmericaMap (capitals=" << res.capitalsPlaced
              << ", villages=" << res.villagesPlaced << ")" << std::endl;
}

void testTribePlacementCustomWorldSize() {
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    Viceroy::ClassicDosMapGenerator generator;
    for (const auto& [w, h, seed] : std::array<std::tuple<int, int, uint32_t>, 2>{{{36, 44, 222u}, {100, 120, 444u}}}) {
        Viceroy::MapGenParams params;
        params.width = w;
        params.height = h;
        auto state = Viceroy::GameState::createNewGame(
            Colonize::Difficulty::Explorer, Colonize::Nation::French, "Cartier", w, h, false);
        state->setGameData(&gameData);
        generator.generate(*state, params, seed);

        const auto tribeRes = Viceroy::TribePlacementSystem::populateTribes(*state, gameData, false, seed);
        verifyTribePlacementInvariants(*state, gameData, tribeRes);

        const int shipIdx = Viceroy::NewGameSetupSystem::initializeStartingExpeditions(*state, gameData, false, seed);
        assert(shipIdx >= 0);

        const std::filesystem::path tmpSav =
            std::filesystem::temp_directory_path() / ("viceroy_tribes_test_" + std::to_string(w) + ".sav");
        assert(state->toSaveGame().save(tmpSav.string()));
        Colonize::SaveGame loaded;
        assert(loaded.load(tmpSav.string()));
        std::filesystem::remove(tmpSav);

        assert(loaded.getMapWidth() == w);
        assert(loaded.getMapHeight() == h);
        assert(loaded.getTribes().size() == state->getTribes().size());
        assert(loaded.getUnits().size() == state->getUnits().size());
    }

    std::cout << "[PASS] testTribePlacementCustomWorldSize" << std::endl;
}

void testArcticPassabilityAndDoubleInit() {
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    // Verify initializeEmptyMap = false + ClassicDosMapGenerator produces identical world to true
    auto sFast = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Fast",
        Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT, false);
    auto sDefault = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Fast",
        Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT, true);
    Viceroy::ClassicDosMapGenerator generator;
    Viceroy::MapGenParams params;
    generator.generate(*sFast, params, 555u);
    generator.generate(*sDefault, params, 555u);
    for (int l = 0; l < 4; ++l) {
        const auto& a = sFast->getMapData().layer[l];
        const auto& b = sDefault->getMapData().layer[l];
        for (size_t i = 0; i < a.size(); ++i) {
            assert(a[i].full == b[i].full);
        }
    }

    // Verify Arctic (0x18) is NOT water: Caravel blocked, land Colonist allowed at Arctic cost (2 MP)
    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Arctic");
    state->setGameData(&gameData);
    Colonize::MapTile arctic{};
    arctic.full = kArctic;
    Colonize::MapTile ocean{};
    ocean.full = Viceroy::MapPostProcessor::kOcean;
    Colonize::MapTile seaLane{};
    seaLane.full = kSeaLane;

    state->setTile(0, 10, 10, ocean);
    state->setTile(0, 11, 10, arctic);
    state->setTile(0, 12, 10, seaLane);

    assert(!Viceroy::MovementSystem::isWaterTile(*state, 11, 10));
    assert(Viceroy::MovementSystem::isWaterTile(*state, 10, 10));
    assert(Viceroy::MovementSystem::isWaterTile(*state, 12, 10));

    Colonize::UnitData caravel{};
    caravel.type = static_cast<uint8_t>(Colonize::UnitType::Caravel);
    caravel.owner = 0;
    assert(!Viceroy::MovementSystem::canTraverse(*state, gameData, caravel, 11, 10));
    assert(Viceroy::MovementSystem::canTraverse(*state, gameData, caravel, 12, 10));

    Colonize::UnitData colonist{};
    colonist.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    colonist.owner = 0;
    assert(Viceroy::MovementSystem::canTraverse(*state, gameData, colonist, 11, 10));
    const auto* arcticTerrain = gameData.getTerrain("Arctic");
    const int expectedCost = (arcticTerrain ? arcticTerrain->movementCost : 2) * Viceroy::MovementSystem::kSubPointsPerMove;
    assert(Viceroy::MovementSystem::calculateMovementCost(*state, gameData, colonist, 10, 10, 11, 10) == expectedCost);

    std::cout << "[PASS] testArcticPassabilityAndDoubleInit" << std::endl;
}

void testBraveMovementLandClaimingAndLayer1Sync() {
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::English, "BraveClaim");
    state->setGameData(&gameData);

    // Prepare 4 adjacent Grassland (0x04) tiles at y=10, x=10..13
    for (int x = 10; x <= 13; ++x) {
        Colonize::MapTile l0{};
        l0.full = 0x04;
        state->setTile(0, x, 10, l0);
        Colonize::MapTile l1{};
        l1.full = 0x00;
        state->setTile(1, x, 10, l1);
    }

    auto setOwner = [&](int x, uint8_t ownerNibble) {
        Colonize::MapTile l2{};
        l2.full = static_cast<uint8_t>((ownerNibble << 4) | 0x01u);
        state->setTile(2, x, 10, l2);
    };
    setOwner(10, 0x04); // Brave origin (Tribe 4)
    setOwner(11, 0x0F); // Unowned wilderness
    setOwner(12, 0x00); // English owned
    setOwner(13, 0x05); // Rival tribe (Tribe 5)

    Colonize::UnitData brave{};
    brave.x = 10;
    brave.y = 10;
    brave.type = static_cast<uint8_t>(Colonize::UnitType::Brave);
    brave.owner = 4;
    const int braveIdx = state->addUnit(brave);
    assert(braveIdx >= 0);
    assert((state->getTile(1, 10, 10).full & 0x01) == 0x01);

    // Move onto unowned land -> claims for Tribe 4 & moves Layer 1 0x01 bit
    auto m1 = Viceroy::MovementSystem::executeMove(*state, gameData, braveIdx, 11, 10);
    assert(m1.status == Viceroy::MoveResultStatus::Success);
    assert(((state->getTile(2, 11, 10).full >> 4) & 0x0F) == 4);
    assert((state->getTile(1, 10, 10).full & 0x01) == 0);
    assert((state->getTile(1, 11, 10).full & 0x01) == 0x01);

    // Move onto English-owned land -> preserves English ownership (0)
    state->getUnit(braveIdx)->moves = 0;
    auto m2 = Viceroy::MovementSystem::executeMove(*state, gameData, braveIdx, 12, 10);
    assert(m2.status == Viceroy::MoveResultStatus::Success);
    assert(((state->getTile(2, 12, 10).full >> 4) & 0x0F) == 0);
    assert((state->getTile(1, 11, 10).full & 0x01) == 0);
    assert((state->getTile(1, 12, 10).full & 0x01) == 0x01);

    // Move onto rival-tribe-owned land -> preserves rival tribe ownership (5)
    state->getUnit(braveIdx)->moves = 0;
    auto m3 = Viceroy::MovementSystem::executeMove(*state, gameData, braveIdx, 13, 10);
    assert(m3.status == Viceroy::MoveResultStatus::Success);
    assert(((state->getTile(2, 13, 10).full >> 4) & 0x0F) == 5);
    assert((state->getTile(1, 12, 10).full & 0x01) == 0);
    assert((state->getTile(1, 13, 10).full & 0x01) == 0x01);

    // Removing the Brave clears Layer 1 0x01 bit
    state->removeUnit(braveIdx);
    assert((state->getTile(1, 13, 10).full & 0x01) == 0);

    std::cout << "[PASS] testBraveMovementLandClaimingAndLayer1Sync" << std::endl;
}

void testNonBorderArcticInColonyAndCombat() {
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Viceroy, Colonize::Nation::English, "ArcticCheck");
    state->setGameData(&gameData);

    // Land around Colony at (10, 2), except non-border Arctic (10, 1) north and Ocean (11, 2) east
    for (int y = 1; y <= 3; ++y) {
        for (int x = 9; x <= 11; ++x) {
            Colonize::MapTile t0{};
            t0.full = 0x04; // Grassland
            state->setTile(0, x, y, t0);
        }
    }
    Colonize::MapTile arcticTile{};
    arcticTile.full = kArctic; // (10, 1) non-border Arctic
    state->setTile(0, 10, 1, arcticTile);

    Colonize::MapTile oceanTile{};
    oceanTile.full = Viceroy::MapPostProcessor::kOcean; // (11, 2) Ocean
    state->setTile(0, 11, 2, oceanTile);

    Colonize::ColonyData colony{};
    colony.x = 10;
    colony.y = 2;
    colony.nation = 0;
    colony.population = 1;
    colony.buildings.docks = 0;
    std::fill(std::begin(colony.tiles), std::end(colony.tiles), static_cast<int8_t>(-1));

    const int northIdx = Viceroy::Colony::getTileIndexFromOffset(0, -1); // (10, 1) Arctic
    const int eastIdx = Viceroy::Colony::getTileIndexFromOffset(1, 0);   // (11, 2) Ocean
    assert(northIdx >= 0 && eastIdx >= 0);

    // Without Docks, water tile (11, 2) cannot be assigned to a non-fisherman,
    // while non-border Arctic (10, 1) is not classified as ocean.
    assert(Viceroy::Colony::canAssignToTile(colony, northIdx, 0, *state, &gameData));
    assert(!Viceroy::Colony::canAssignToTile(colony, eastIdx, 0, *state, &gameData));

    // Even with Docks built, non-border Arctic (10, 1) yields 0 fish, whereas Ocean (11, 2) yields > 0.
    colony.buildings.docks = 1;
    const auto arcticFishYield = Viceroy::Colony::calculatePotentialWorkedTileYield(
        colony, northIdx, 8 /* Fisherman */, 0, *state, &gameData);
    const auto oceanFishYield = Viceroy::Colony::calculatePotentialWorkedTileYield(
        colony, eastIdx, 8 /* Fisherman */, 0, *state, &gameData);
    assert(arcticFishYield.count == 0);
    assert(oceanFishYield.count > 0);

    // CombatSystem should classify non-border (10, 1) as Arctic open land (not Ocean),
    // allowing a mounted Dragoon's open-land "Mounted Charge" (+50%) attack modifier.
    const auto* arcticTerrain = gameData.getTerrain("Arctic");
    const auto* oceanTerrain = gameData.getTerrain("Ocean");
    assert(arcticTerrain != nullptr && oceanTerrain != nullptr);
    assert(arcticTerrain->movementCost != oceanTerrain->movementCost);

    Colonize::UnitData attacker{};
    attacker.x = 10;
    attacker.y = 2;
    attacker.type = static_cast<uint8_t>(Colonize::UnitType::Dragoon);
    attacker.owner = 0;
    const int attIdx = state->addUnit(attacker);

    Colonize::UnitData defender{};
    defender.x = 10;
    defender.y = 1;
    defender.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    defender.owner = 1;
    const int defIdx = state->addUnit(defender);

    Viceroy::CombatSystem::setWar(*state, 0, 1, true);
    const auto odds = Viceroy::CombatSystem::calculateCombatOdds(*state, gameData, attIdx, defIdx);

    bool hasMountedCharge = false;
    for (const auto& mod : odds.attackModifiers) {
        if (mod.label == "Mounted Charge" && mod.percent == 50) {
            hasMountedCharge = true;
            break;
        }
    }
    assert(hasMountedCharge);

    std::cout << "[PASS] testNonBorderArcticInColonyAndCombat" << std::endl;
}

void testTribePlacementIdempotency() {
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));

    auto state = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Explorer, Colonize::Nation::English, "Idempotent",
        Colonize::MAP_WIDTH, Colonize::MAP_HEIGHT, false);
    state->setGameData(&gameData);

    Viceroy::ClassicDosMapGenerator generator;
    Viceroy::MapGenParams params;
    generator.generate(*state, params, 777u);

    const auto r1 = Viceroy::TribePlacementSystem::populateTribes(*state, gameData, false, 777u);
    const size_t villagesAfterFirst = state->getTribes().size();
    const size_t unitsAfterFirst = state->getUnits().size();

    const auto r2 = Viceroy::TribePlacementSystem::populateTribes(*state, gameData, false, 777u);
    assert(r1.capitalsPlaced == r2.capitalsPlaced);
    assert(r1.villagesPlaced == r2.villagesPlaced);
    assert(r1.bravesSpawned == r2.bravesSpawned);
    assert(r1.tilesClaimed == r2.tilesClaimed);
    assert(state->getTribes().size() == villagesAfterFirst);
    assert(state->getUnits().size() == unitsAfterFirst);

    std::cout << "[PASS] testTribePlacementIdempotency" << std::endl;
}

} // namespace

int main() {
    testDeterministicGeneration();
    testDefaultWorldInvariants();
    testCustomizationParameters();
    testNewWorldRandomParams();
    testCustomWorldDimensions();
    testRegistryAndCustomGeneratorPlugin();
    testArcticTileHelper();
    testTribePlacementRandomWorld();
    testTribePlacementAmericaMap();
    testTribePlacementCustomWorldSize();
    testArcticPassabilityAndDoubleInit();
    testBraveMovementLandClaimingAndLayer1Sync();
    testNonBorderArcticInColonyAndCombat();
    testTribePlacementIdempotency();
    std::cout << "All map generator tests passed!" << std::endl;
    return 0;
}
