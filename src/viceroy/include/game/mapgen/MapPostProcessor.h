#pragma once

#include "colonize/Map.h"
#include "colonize/SaveGame.h"
#include <cstdint>
#include <random>
#include <vector>

namespace Viceroy {

class GameState;

/**
 * Configures which shared engine-contract passes MapPostProcessor::finalize executes.
 * Alternative map generators can toggle passes (for instance, skipping
 * generateEasternSeaLanes if they author custom Europe Sea Lane layouts).
 */
struct MapFinalizeOptions {
    bool enforcePolarBorders = true;
    bool generateEasternSeaLanes = true;
    bool enforceEdgeSeaLanes = true;
    bool normalizeTerrainFeatures = true;
    bool labelContiguousRegions = true;
    bool markPacificOcean = true;
    bool suppressOpenOceanFisheries = true;
    bool populateTailSeeds = true;
};

/**
 * Shared engine-contract finalizer for procedural map generators.
 *
 * Applies MS-DOS / Viceroy map invariants on top of generated Layer 0 terrain:
 * Arctic polar border rows, east/west Sea Lanes + 3-tile coastal Ocean buffer,
 * Hills/Mountain & LightForest normalization, Layer 2 region IDs, Layer 1
 * Pacific Ocean (0x20) and open-ocean fishery suppression (0x04), TailData
 * seeds, and coarse connectivity/continent metrics.
 */
class MapPostProcessor {
public:
    static constexpr uint8_t kArctic = Colonize::TerrainFeature::Sea | 0x00;  // 0x18
    static constexpr uint8_t kOcean = Colonize::TerrainFeature::Sea | 0x01;   // 0x19
    static constexpr uint8_t kSeaLane = Colonize::TerrainFeature::Sea | 0x02; // 0x1A

    static bool isOpenWater(uint8_t terrainByte);
    static bool isNonArcticLand(uint8_t terrainByte);

    static void generateEasternSeaLanes(std::vector<uint8_t>& layer0, int w, int h);
    static void enforceBorders(
        std::vector<uint8_t>& layer0, int w, int h,
        bool polarBorders, bool edgeSeaLanes
    );
    static void normalizeTerrainFeatures(std::vector<uint8_t>& layer0);
    static void labelContiguousRegions(
        const std::vector<uint8_t>& layer0,
        std::vector<uint8_t>& layer2,
        int w, int h
    );
    static void markPacificOcean(
        const std::vector<uint8_t>& layer0,
        std::vector<uint8_t>& layer1,
        int w, int h
    );
    static void suppressOpenOceanFisheries(
        const std::vector<uint8_t>& layer0,
        std::vector<uint8_t>& layer1,
        int w, int h
    );

    static void finalize(
        GameState& state,
        std::vector<uint8_t>& layer0,
        std::mt19937& rng,
        const MapFinalizeOptions& options = {}
    );
};

} // namespace Viceroy
