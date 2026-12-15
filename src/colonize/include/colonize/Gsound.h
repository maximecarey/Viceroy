#pragma once

#include <vector>
#include <string>
#include <istream>
#include <memory>
#include <cstdint>
#include "MusicId.h"

namespace Colonize {

struct VoiceInfo {
    uint16_t offset = 0;
    uint8_t channel = 0; // 0-indexed MIDI channel (e.g. 9 for GM Percussion/Drums)
};

struct MusicTrackInfo {
    MusicId id = MusicId::None;
    std::string name;
    MusicCategory category = MusicCategory::None;
    std::vector<VoiceInfo> voices;
    std::vector<uint16_t> voiceOffsets; // Preserved for backwards compatibility
};

struct NoteVisualEvent {
    uint8_t voiceIndex = 0;
    uint32_t startTick = 0;
    uint32_t duration = 0;
    uint8_t pitch = 0;
    uint8_t velocity = 64;
};

struct TrackVisualInfo {
    uint32_t totalTicks = 0;
    uint8_t tempoBpm = 120;
    size_t voiceCount = 0;
    std::vector<NoteVisualEvent> notes;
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
     * Extract decoded note visual events and timeline metrics for visualization.
     */
    TrackVisualInfo getTrackVisualInfo(MusicId id) const;

    /**
     * Export decoded MIDI file to disk.
     */
    bool exportMidi(MusicId id, const std::string& outputPath) const;
    bool exportAllMidi(const std::string& outputDir) const;

private:
    std::vector<uint8_t> _data;
    std::vector<MusicTrackInfo> _tracks;

    void initializeTrackList();

    struct TimedMidiEvent {
        uint32_t tick = 0;
        uint8_t priority = 0; // 0=Meta, 1=Control/Program/PitchBend, 2=NoteOff, 3=NoteOn
        std::vector<uint8_t> bytes;
    };

    struct DecodedTrackData {
        uint32_t totalTicks = 0;
        size_t voiceCount = 0;
        std::vector<std::vector<TimedMidiEvent>> voiceMidiEvents;
        std::vector<uint32_t> voiceEndTicks;
        std::vector<NoteVisualEvent> notes;
    };

    DecodedTrackData decodeTrack(const MusicTrackInfo& info) const;
};

} // namespace Colonize
