#pragma once

#include "game/mapgen/ClassicDosMapGenerator.h"
#include "game/mapgen/IMapGenerator.h"
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace Viceroy {

/**
 * Factory & Registry mapping generator IDs -> swappable IMapGenerator strategies.
 */
class MapGeneratorRegistry {
public:
    using Factory = std::function<std::unique_ptr<IMapGenerator>()>;
    static constexpr const char* kDefaultGeneratorId = ClassicDosMapGenerator::kId;

    static MapGeneratorRegistry createDefault();

    void registerGenerator(const std::string& id, Factory factory);
    bool hasGenerator(const std::string& id) const;

    std::vector<std::string> listIds() const;
    std::vector<MapGeneratorDescriptor> listDescriptors() const;

    std::unique_ptr<IMapGenerator> create(const std::string& id) const;
    std::unique_ptr<IMapGenerator> createOrDefault(const std::string& id) const;

private:
    std::vector<std::string> orderedIds_;
    std::unordered_map<std::string, Factory> factories_;
};

} // namespace Viceroy
