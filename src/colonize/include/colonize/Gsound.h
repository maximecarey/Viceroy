#pragma once

#include <vector>
#include <string>
#include <istream>
#include <memory>
#include <cstdint>
#include "MusicId.h"

namespace Colonize {

struct MusicTrackInfo {
    MusicId id = MusicId::None;
    std::string name;
    MusicCategory category = MusicCategory::None;
    std::vector<uint16_t> voiceOffsets;
};

/**
 * Parser and Standard MIDI generator for MicroProse GSOUND.COL music driver.
 * Extracts Ken Lagace's tokenized bytecode sequences and converts them into
 * standard SMF Type 1 MIDI files.
 */
class Gsound {
public:
    Gsound() = default;
    explicit Gsound(const std::string& filepath);
    explicit Gsound(std::istream& stream);

    bool load(const std::string& filepath);
    bool load(std::istream& stream);

    bool isLoaded() const { return !_data.empty(); }
    size_t getTrackCount() const { return _tracks.size(); }
    bool hasTrack(MusicId id) const;

    const std::vector<MusicTrackInfo>& getTracks() const { return _tracks; }
    const MusicTrackInfo* getTrackInfo(MusicId id) const;

    /**
     * Decode the sequence bytecode for the specified music track into
     * a valid Standard MIDI File (SMF Type 1) byte vector.
     */
    std::vector<uint8_t> createStandardMidi(MusicId id) const;

    /**
     * Export decoded MIDI file to disk.
     */
    bool exportMidi(MusicId id, const std::string& outputPath) const;
    bool exportAllMidi(const std::string& outputDir) const;

private:
    std::vector<uint8_t> _data;
    std::vector<MusicTrackInfo> _tracks;

    void initializeTrackList();
    std::vector<uint8_t> decodeVoiceTrack(uint16_t seqOffset, uint8_t channel) const;
};

} // namespace Colonize
