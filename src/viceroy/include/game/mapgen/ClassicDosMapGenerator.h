#pragma once

#include "game/mapgen/IMapGenerator.h"
#include <cstdint>
#include <optional>
#include <random>
#include <vector>

namespace Viceroy {

/**
 * Authentic MS-DOS VICEROY.EXE (OVL20) 11-stage procedural New World generator.
 */
class ClassicDosMapGenerator final : public IMapGenerator {
public:
    static constexpr const char* kId = "classic_dos";

    static constexpr const char* kParamAge = "age";
    static constexpr const char* kParamRawLandMass = "rawLandMass";
    static constexpr const char* kParamRawLandForm = "rawLandForm";
    static constexpr const char* kParamRawTemperature = "rawTemperature";
    static constexpr const char* kParamRawClimate = "rawClimate";

    MapGeneratorDescriptor getDescriptor() const override;

    std::string describeParams(const MapGenParams& params) const override;

    MapGenParams createRandomParams(
        int width = Colonize::MAP_WIDTH,
        int height = Colonize::MAP_HEIGHT,
        std::optional<uint32_t> seed = std::nullopt
    ) const override;

    void generate(
        GameState& state,
        const MapGenParams& params,
        std::optional<uint32_t> seed = std::nullopt
    ) const override;

    static int effectiveLandMass(const MapGenParams& params);
    static int effectiveLandForm(const MapGenParams& params);
    static int effectiveTemperature(const MapGenParams& params);
    static int effectiveClimate(const MapGenParams& params);
    static int effectiveAge(const MapGenParams& params);

private:
    struct GenerationContext {
        int w = Colonize::MAP_WIDTH;
        int h = Colonize::MAP_HEIGHT;
        size_t totalTiles = 0;
        double areaScale = 1.0;

        int landMass = 1;
        int landForm = 1;
        int temperature = 1;
        int climate = 1;
        int age = 1;

        int minX = 0;
        int maxX = 0;
        int polarPassage = 0;
        int minY = 0;
        int maxY = 0;

        std::mt19937 rng;
        std::vector<uint8_t> layer0;
        std::vector<uint8_t> heightMap;
        std::vector<uint8_t> stamp;
    };

    static void stampLandmassesAndIslands(GenerationContext& ctx);
    static void smoothCoastlinePinches(GenerationContext& ctx);
    static void assignLatitudeBiomesAndElevation(GenerationContext& ctx);
    static void applyRainfallAndRainShadows(GenerationContext& ctx);
    static void erodeTerrainAndPromotePeaks(GenerationContext& ctx);
    static void placeForests(GenerationContext& ctx);
    static void carveRiversAndMajorRivers(GenerationContext& ctx);
    static void applyPolarPassagesAndArcticCaps(GenerationContext& ctx);
};

} // namespace Viceroy
