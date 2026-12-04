#pragma once

#include "colonize/SaveGame.h"
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>

namespace Viceroy {

class GameState;

/**
 * Shared procedural world generation parameters across map generators.
 *
 * Generators that expose extra tuning knobs (such as MS-DOS "age" or raw 0..3
 * uncustomized parameter rolls) read them from `extraParams` instead of
 * polluting the core cross-generator parameter contract.
 */
struct MapGenParams {
    enum class LandMass { Small = 0, Medium = 1, Large = 2 };
    enum class LandForm { Archipelago = 0, Normal = 1, Continents = 2 };
    enum class Temperature { Cold = 0, Temperate = 1, Warm = 2 };
    enum class Climate { Arid = 0, Normal = 1, Wet = 2 };

    LandMass landMass = LandMass::Medium;
    LandForm landForm = LandForm::Normal;
    Temperature temperature = Temperature::Temperate;
    Climate climate = Climate::Normal;

    // Provision for configurable world dimensions (classic DOS default: 58x72).
    int width = Colonize::MAP_WIDTH;
    int height = Colonize::MAP_HEIGHT;

    std::string generatorId = "classic_dos";
    std::optional<uint32_t> seed;

    std::unordered_map<std::string, int> extraParams;

    int getExtraParam(const std::string& key, int defaultValue) const {
        const auto it = extraParams.find(key);
        return (it != extraParams.end()) ? it->second : defaultValue;
    }

    void setExtraParam(const std::string& key, int value) {
        extraParams[key] = value;
    }
};

/**
 * Metadata describing a registered map generator strategy.
 */
struct MapGeneratorDescriptor {
    std::string id;
    std::string displayName;
    std::string description;
    bool supportsCustomSize = true;
    bool supportsCustomization = true;
};

/**
 * Strategy interface for procedural New World map generators.
 *
 * Implementations only need to synthesize terrain (ideally delegating shared
 * border, Sea Lane, region labeling, Layer 1 flags, and TailData finalization
 * to `MapPostProcessor::finalize`).
 */
class IMapGenerator {
public:
    virtual ~IMapGenerator() = default;

    virtual MapGeneratorDescriptor getDescriptor() const = 0;

    /**
     * Format generation parameters for diagnostic logging without coupling callers
     * to a concrete generator subclass.
     */
    virtual std::string describeParams(const MapGenParams& params) const {
        return getDescriptor().id + " " +
               std::to_string(params.width) + "x" + std::to_string(params.height) +
               " landMass=" + std::to_string(static_cast<int>(params.landMass)) +
               " landForm=" + std::to_string(static_cast<int>(params.landForm)) +
               " temp=" + std::to_string(static_cast<int>(params.temperature)) +
               " climate=" + std::to_string(static_cast<int>(params.climate));
    }

    /**
     * Build randomized default parameters for an uncustomized "New World" start.
     */
    virtual MapGenParams createRandomParams(
        int width = Colonize::MAP_WIDTH,
        int height = Colonize::MAP_HEIGHT,
        std::optional<uint32_t> seed = std::nullopt
    ) const = 0;

    /**
     * Populate `GameState`'s 4 map layers, seeds, and connectivity structures.
     */
    virtual void generate(
        GameState& state,
        const MapGenParams& params,
        std::optional<uint32_t> seed = std::nullopt
    ) const = 0;
};

} // namespace Viceroy
