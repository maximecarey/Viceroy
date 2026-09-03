#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include <iosfwd>
#include "SoundId.h"

namespace Colonize {

struct SoundEffect {
    SoundId id;
    uint32_t offset;
    uint32_t length;
    uint32_t sampleRate;
    double duration;
    std::vector<uint8_t> pcmData;
};

struct SoundTableEntry {
    uint32_t offset;
    uint32_t length;
    uint32_t sampleRate;
    SoundId id;
};

class Coldig {
public:
    Coldig() = default;
    explicit Coldig(const std::string& filepath);
    explicit Coldig(std::istream& stream);

    bool load(const std::string& filepath);
    bool load(std::istream& stream);

    bool isLoaded() const { return !_sounds.empty(); }
    size_t soundCount() const { return _sounds.size(); }

    const SoundEffect& getSound(size_t index) const;
    const SoundEffect& getSound(SoundId id) const;
    const std::vector<SoundEffect>& getSounds() const { return _sounds; }

    bool exportWav(size_t index, const std::string& outputPath) const;
    bool exportWav(SoundId id, const std::string& outputPath) const;
    bool exportAllWav(const std::string& outputDir) const;

    static const std::vector<SoundTableEntry>& getIndexTable();
    static std::vector<uint8_t> createWavHeader(uint32_t pcmSize, uint32_t sampleRate, 
                                                uint16_t channels = 1, uint16_t bitsPerSample = 8);

private:
    std::vector<SoundEffect> _sounds;
};

} // namespace Colonize
