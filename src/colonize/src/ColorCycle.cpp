#include "colonize/ColorCycle.h"
#include <algorithm>
#include <fstream>

namespace Colonize {

bool ColorCycle::loadFromStream(std::istream& stream) {
    if (!stream) {
        return false;
    }

    ColorCycleFileData raw{};
    stream.read(reinterpret_cast<char*>(&raw), sizeof(raw));
    if (stream.gcount() != static_cast<std::streamsize>(sizeof(raw))) {
        return false;
    }

    _bands.clear();
    const size_t bandCount = std::min<size_t>(raw.count, 8);
    for (size_t i = 0; i < bandCount; ++i) {
        ColorCycleEntry entry = raw.entries[i];
        if (entry.length == 0 ||
            static_cast<int>(entry.startIndex) + static_cast<int>(entry.length) > 256) {
            continue;
        }
        entry.position = 0;
        _bands.push_back(BandState{entry, 0.0});
    }

    _generation = 0;
    return true;
}

bool ColorCycle::loadFromFile(const std::string& filename) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) {
        return false;
    }
    return loadFromStream(file);
}

bool ColorCycle::isIndexCycled(uint8_t paletteIndex) const {
    for (const auto& state : _bands) {
        const auto& e = state.entry;
        if (e.length > 1 &&
            paletteIndex >= e.startIndex &&
            static_cast<int>(paletteIndex) < static_cast<int>(e.startIndex) + static_cast<int>(e.length)) {
            return true;
        }
    }
    return false;
}

bool ColorCycle::hasActiveBands() const {
    for (const auto& state : _bands) {
        if (state.entry.length > 1) {
            return true;
        }
    }
    return false;
}

void ColorCycle::setEnabled(bool enabled) {
    if (_enabled == enabled) {
        return;
    }
    _enabled = enabled;
    if (!_enabled) {
        reset();
    }
}

void ColorCycle::reset() {
    bool anyNonZero = false;
    for (auto& state : _bands) {
        if (state.entry.position != 0) {
            anyNonZero = true;
        }
        state.entry.position = 0;
        state.accumulatedTicks = 0.0;
    }
    if (anyNonZero) {
        ++_generation;
    }
}

bool ColorCycle::update(float deltaTime) {
    if (!_enabled || _bands.empty() || !(deltaTime > 0.0f)) {
        return false;
    }

    const double dt = std::min<double>(static_cast<double>(deltaTime), 5.0);
    bool changed = false;

    for (auto& state : _bands) {
        if (state.entry.length <= 1 || state.entry.delayTicks == 0) {
            continue;
        }
        state.accumulatedTicks += dt * kDosTickRateHz;
        const double stepDelay = static_cast<double>(state.entry.delayTicks);
        while (state.accumulatedTicks >= stepDelay) {
            state.accumulatedTicks -= stepDelay;
            state.entry.position = static_cast<uint8_t>((state.entry.position + 1) % state.entry.length);
            changed = true;
        }
    }

    if (changed) {
        ++_generation;
    }
    return changed;
}

Palette ColorCycle::applyToPalette(const Palette& targetPalette, const Palette* sourcePalette) const {
    Palette out = targetPalette;
    const Palette& src = sourcePalette ? *sourcePalette : targetPalette;
    for (const auto& state : _bands) {
        const auto& entry = state.entry;
        if (entry.length <= 1) {
            continue;
        }
        const uint8_t shift = static_cast<uint8_t>(entry.position % entry.length);
        for (uint8_t k = 0; k < entry.length; ++k) {
            const uint8_t dstIdx = static_cast<uint8_t>(entry.startIndex + k);
            const uint8_t srcOff = static_cast<uint8_t>((k + entry.length - shift) % entry.length);
            const uint8_t srcIdx = static_cast<uint8_t>(entry.startIndex + srcOff);
            out.setColor(dstIdx, src.getColor(srcIdx));
        }
    }
    return out;
}

} // namespace Colonize
