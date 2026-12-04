#include "game/mapgen/MapGeneratorRegistry.h"

namespace Viceroy {

MapGeneratorRegistry MapGeneratorRegistry::createDefault() {
    MapGeneratorRegistry registry;
    registry.registerGenerator(
        ClassicDosMapGenerator::kId,
        []() { return std::make_unique<ClassicDosMapGenerator>(); }
    );
    return registry;
}

void MapGeneratorRegistry::registerGenerator(const std::string& id, Factory factory) {
    if (!factory) {
        return;
    }
    if (factories_.find(id) == factories_.end()) {
        orderedIds_.push_back(id);
    }
    factories_[id] = std::move(factory);
}

bool MapGeneratorRegistry::hasGenerator(const std::string& id) const {
    return factories_.find(id) != factories_.end();
}

std::vector<std::string> MapGeneratorRegistry::listIds() const {
    return orderedIds_;
}

std::vector<MapGeneratorDescriptor> MapGeneratorRegistry::listDescriptors() const {
    std::vector<MapGeneratorDescriptor> descriptors;
    descriptors.reserve(orderedIds_.size());
    for (const auto& id : orderedIds_) {
        if (auto gen = create(id)) {
            descriptors.push_back(gen->getDescriptor());
        }
    }
    return descriptors;
}

std::unique_ptr<IMapGenerator> MapGeneratorRegistry::create(const std::string& id) const {
    const auto it = factories_.find(id);
    if (it == factories_.end()) {
        return nullptr;
    }
    return it->second();
}

std::unique_ptr<IMapGenerator> MapGeneratorRegistry::createOrDefault(const std::string& id) const {
    if (auto gen = create(id)) {
        return gen;
    }
    if (auto fallback = create(kDefaultGeneratorId)) {
        return fallback;
    }
    if (!orderedIds_.empty()) {
        return create(orderedIds_.front());
    }
    return nullptr;
}

} // namespace Viceroy
