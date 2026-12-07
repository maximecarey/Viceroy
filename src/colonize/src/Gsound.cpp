#include "colonize/Gsound.h"
#include <fstream>
#include <stdexcept>
#include <cstring>
#include <algorithm>
#include <filesystem>

namespace Colonize {

static constexpr size_t DS_BASE_OFFSET = 0x3420;
static constexpr uint16_t TICKS_PER_QUARTER = 72;

static void writeVlq(std::vector<uint8_t>& out, uint32_t value) {
    uint8_t buffer[5];
    int count = 0;
    buffer[count++] = value & 0x7f;
    value >>= 7;
    while (value > 0) {
        buffer[count++] = (value & 0x7f) | 0x80;
        value >>= 7;
    }
    for (int i = count - 1; i >= 0; --i) {
        out.push_back(buffer[i]);
    }
}

Gsound::Gsound(const std::string& filepath) {
    if (!load(filepath)) {
        throw std::runtime_error("Failed to load GSOUND file: " + filepath);
    }
}

Gsound::Gsound(std::istream& stream) {
    if (!load(stream)) {
        throw std::runtime_error("Failed to load GSOUND from stream");
    }
}

bool Gsound::load(const std::string& filepath) {
    std::ifstream file(filepath, std::ios::binary);
    if (!file.is_open()) {
        return false;
    }
    return load(file);
}

bool Gsound::load(std::istream& stream) {
    _data.clear();
    _tracks.clear();

    stream.seekg(0, std::ios::end);
    std::streamsize fileSize = stream.tellg();
    stream.seekg(0, std::ios::beg);

    if (fileSize <= static_cast<std::streamsize>(DS_BASE_OFFSET)) {
        return false;
    }

    _data.resize(static_cast<size_t>(fileSize));
    if (!stream.read(reinterpret_cast<char*>(_data.data()), fileSize)) {
        _data.clear();
        return false;
    }

    initializeTrackList();
    return !_tracks.empty();
}

void Gsound::initializeTrackList() {
    _tracks.clear();

    auto addTrack = [this](MusicId id, std::vector<VoiceInfo> voices) {
        MusicTrackInfo info;
        info.id = id;
        info.name = std::string(getMusicName(id));
        info.category = getMusicCategory(id);
        info.voices = voices;
        for (const auto& v : voices) {
            info.voiceOffsets.push_back(v.offset);
        }
        _tracks.push_back(std::move(info));
    };

    // 25 In-game soundtrack tunes
    addTrack(MusicId::BirdSong,                 {{0x3c64, 1}, {0x3cfc, 2}, {0x3e89, 3}, {0x3ea7, 4}, {0x3ec5, 5}});
    addTrack(MusicId::SmokyTune,                {{0x512e, 1}, {0x532d, 2}, {0x53b1, 3}, {0x5467, 4}});
    addTrack(MusicId::Cornwall,                 {{0x46d8, 1}, {0x4864, 2}, {0x4871, 3}, {0x499c, 4}});
    addTrack(MusicId::ShadyGrove,               {{0x5612, 1}, {0x56b6, 2}, {0x571e, 3}, {0x572b, 4}, {0x5807, 5}, {0x5909, 6}});
    addTrack(MusicId::FiddlersDance,            {{0x4c90, 1}, {0x4c9e, 2}, {0x4f11, 3}, {0x4f81, 4}, {0x50ce, 5}});
    addTrack(MusicId::JineTheCavalry,           {{0x2e5e, 1}, {0x30ec, 2}, {0x3432, 3}, {0x354c, 4}, {0x36a6, 5}});
    addTrack(MusicId::JoeClark,                 {{0x2310, 1}, {0x234c, 2}, {0x242a, 3}, {0x2a47, 4}, {0x2ae8, 5}, {0x2b82, 6}});
    addTrack(MusicId::LittleFiddle,             {{0x3860, 1}, {0x380c, 2}, {0x3b66, 3}, {0x3b5d, 4}});
    addTrack(MusicId::BonnyMorn,                {{0x707c, 1}, {0x719e, 2}, {0x729a, 3}, {0x74d1, 4}, {0x755f, 5}, {0x75ef, 6}});
    addTrack(MusicId::Hornpipe,                 {{0x61f4, 1}, {0x6451, 2}, {0x651c, 3}});
    addTrack(MusicId::HoleInTheWall,            {{0x5dae, 1}, {0x5dd9, 2}, {0x5dff, 3}, {0x5e4f, 4}, {0x5e87, 5}});
    addTrack(MusicId::Nightingale,              {{0x5f64, 1}, {0x6060, 2}, {0x6179, 3}});

    // Military / Fife & Drum tracks (Channel 9 = General MIDI Drum Kit)
    addTrack(MusicId::LoveForever,              {{0x1638, 1}, {0x169e, 2}, {0x16a9, 3}, {0x16b8, 4}, {0x1848, 5}, {0x16c7, 9}});
    addTrack(MusicId::YorkFusiliers,            {{0x1b8a, 1}, {0x1c3e, 2}, {0x1c49, 3}, {0x1c58, 4}, {0x1c67, 9}});
    addTrack(MusicId::WashingtonArtilleryMarch, {{0x0f44, 1}, {0x10c5, 2}, {0x10d0, 3}, {0x10df, 4}, {0x12c4, 5}, {0x10ee, 9}});
    addTrack(MusicId::RoadToBoston,             {{0x1638, 1}, {0x169e, 2}, {0x16a9, 3}, {0x16b8, 4}, {0x1848, 5}, {0x16c7, 9}});
    addTrack(MusicId::IndependenceWay,          {{0x12e4, 1}, {0x1384, 2}, {0x138f, 3}, {0x1421, 4}, {0x14e7, 5}, {0x142e, 9}});

    addTrack(MusicId::TheReveille,              {{0x0f44, 1}, {0x10c5, 2}, {0x10d0, 3}, {0x10df, 4}, {0x12c4, 5}, {0x10ee, 9}});
    addTrack(MusicId::SuccessfulCampaign,       {{0x0b14, 1}, {0x0bfd, 2}, {0x0c08, 3}, {0x0c17, 4}, {0x0c26, 9}});
    addTrack(MusicId::MorellisLesson,           {{0x07cc, 1}, {0x08b3, 2}, {0x08be, 3}, {0x08cd, 4}, {0x08dc, 9}});
    addTrack(MusicId::ToArms,                   {{0x03ee, 1}, {0x0401, 2}, {0x042f, 3}, {0x043a, 4}, {0x0459, 9}});

    addTrack(MusicId::IndianVictory,            {{0x0100, 1}, {0x0175, 2}, {0x0180, 3}, {0x018f, 4}, {0x019e, 9}});
    addTrack(MusicId::Natives,                  {{0x4aa1, 1}, {0x4a98, 2}, {0x4b8d, 3}, {0x4c1d, 4}, {0x4c73, 5}});
    addTrack(MusicId::Tenochtitlan,             {{0x5cf5, 1}, {0x5cec, 2}, {0x5d85, 3}, {0x5d8c, 4}, {0x5d90, 5}});
    addTrack(MusicId::PizarroAtCuzco,           {{0x59a9, 1}, {0x599e, 2}, {0x5a68, 3}, {0x5b1c, 4}, {0x5c3c, 5}});

    // Cutscenes, Discovery & Cinematic Themes
    addTrack(MusicId::OpeningVoyage,            {{0x3f3e, 1}, {0x4104, 2}, {0x4271, 3}, {0x433e, 4}, {0x4419, 5}, {0x4496, 6}, {0x4537, 7}, {0x4603, 8}});
    addTrack(MusicId::TheFriarAndTheNun,        {{0x7886, 1}, {0x7937, 2}, {0x7958, 3}, {0x796b, 4}, {0x797e, 9}});
    addTrack(MusicId::FountainOfYouth,          {{0x6838, 1}, {0x6994, 2}, {0x6b34, 3}, {0x6bc2, 4}, {0x6c5d, 5}, {0x6d45, 6}});
    addTrack(MusicId::HolyCityChime,            {{0x7af8, 1}});
    addTrack(MusicId::VictoryCelebration,       {{0x1edc, 1}, {0x1f70, 2}, {0x1f7b, 3}, {0x1f8a, 4}, {0x2274, 5}, {0x1f99, 9}});
    addTrack(MusicId::KingAudience,             {{0x7a48, 1}, {0x7a6e, 2}, {0x7a88, 3}, {0x7aa0, 4}, {0x7ac7, 5}});
    addTrack(MusicId::EnglishAnthem,            {{0x7836, 1}});

    // Full 4-Voice National Anthems & Special Themes
    addTrack(MusicId::EnglishNationalAnthem,    {{0x7d82, 1}, {0x7db5, 2}, {0x7ddd, 3}, {0x7e03, 4}});
    addTrack(MusicId::FrenchAnthem,             {{0x7b24, 1}, {0x7b77, 2}, {0x7ba5, 3}, {0x7be3, 4}});
    addTrack(MusicId::SpanishAnthem,            {{0x7c2a, 1}, {0x7c69, 2}, {0x7c8d, 3}, {0x7cb1, 4}});
    addTrack(MusicId::DutchAnthem,              {{0x7cda, 1}, {0x7d0d, 2}, {0x7d31, 3}, {0x7d57, 4}});
    addTrack(MusicId::ChurchHymn,               {{0x77f6, 1}, {0x781f, 2}});
    addTrack(MusicId::DefeatLoss,               {{0x79d6, 1}, {0x79fb, 2}});
}

bool Gsound::hasTrack(MusicId id) const {
    return getTrackInfo(id) != nullptr;
}

const MusicTrackInfo* Gsound::getTrackInfo(MusicId id) const {
    for (const auto& track : _tracks) {
        if (track.id == id) {
            return &track;
        }
    }
    return nullptr;
}

std::vector<uint8_t> Gsound::decodeVoiceTrack(uint16_t seqOffset, uint8_t channel, bool isFirstVoice) const {
    struct TimedMidiEvent {
        uint32_t tick;
        uint8_t priority; // 0=Meta, 1=Control/Program/PitchBend, 2=NoteOff, 3=NoteOn
        std::vector<uint8_t> bytes;
    };

    std::vector<TimedMidiEvent> events;
    std::vector<size_t> callStack;

    // On first voice (track 0), write standard MIDI Set Tempo meta event.
    // Hardware PIT timer: 1193182 / 1960 / 10 = 60.8766 Hz (~16426.66 microseconds per tick).
    // (Timer 0 divisor 1960 -> 608.766 Hz; INT 08h tests bit 0 [/2] and counter [/5] -> 60.8766 Hz).
    // For TICKS_PER_QUARTER (72): 72 * 16426.66 us = 1182720 us (~50.73 nominal BPM).
    if (isFirstVoice) {
        static constexpr uint32_t NOMINAL_USPQN = 1182720;
        events.push_back({0, 0, {
            0xff, 0x51, 0x03,
            static_cast<uint8_t>((NOMINAL_USPQN >> 16) & 0xff),
            static_cast<uint8_t>((NOMINAL_USPQN >> 8) & 0xff),
            static_cast<uint8_t>(NOMINAL_USPQN & 0xff)
        }});
    }

    size_t curPos = DS_BASE_OFFSET + seqOffset;
    uint32_t currentTick = 0;
    uint8_t currentVelocity = 64;
    int8_t transpose = 0;

    // Loop state initialized to voice start
    size_t loopStartIp[2] = {curPos, curPos}; // [0]=outer (0xff), [1]=inner (0xfe)
    uint16_t loopCounter[2] = {0, 0};

    static constexpr uint32_t MAX_TICKS = 30000;
    static constexpr uint32_t MAX_STEPS = 50000;
    uint32_t steps = 0;

    while (curPos < _data.size() && currentTick < MAX_TICKS && steps < MAX_STEPS) {
        ++steps;
        uint8_t b = _data[curPos];

        if (b < 0x80) { // Note or Rest
            if (curPos + 1 >= _data.size()) break;
            uint8_t pitch = b;
            uint8_t duration = _data[curPos + 1];
            if (pitch == 0 && duration == 0) {
                break; // Stop / end of voice stream
            }
            curPos += 2;

            if (pitch > 0) {
                uint8_t effPitch = static_cast<uint8_t>(std::clamp<int>(pitch + transpose, 0, 127));
                // Note On (priority 3)
                events.push_back({currentTick, 3, {static_cast<uint8_t>(0x90 | (channel & 0x0f)), effPitch, currentVelocity}});
                // Note Off (priority 2)
                events.push_back({currentTick + duration, 2, {static_cast<uint8_t>(0x80 | (channel & 0x0f)), effPitch, 0}});
            }
            currentTick += duration;
        } else if (b == 0xed || b == 0xec) { // Polyphonic Chord
            if (curPos + 1 >= _data.size()) break;
            uint8_t numPitches = _data[curPos + 1];
            if (curPos + 2 + numPitches >= _data.size()) break;
            uint8_t duration = _data[curPos + 2 + numPitches];

            for (uint8_t i = 0; i < numPitches; ++i) {
                uint8_t p = _data[curPos + 2 + i];
                if (p > 0) {
                    uint8_t effPitch = static_cast<uint8_t>(std::clamp<int>(p + transpose, 0, 127));
                    events.push_back({currentTick, 3, {static_cast<uint8_t>(0x90 | (channel & 0x0f)), effPitch, currentVelocity}});
                    events.push_back({currentTick + duration, 2, {static_cast<uint8_t>(0x80 | (channel & 0x0f)), effPitch, 0}});
                }
            }
            curPos += 3 + numPitches;
            currentTick += duration;
        } else if (b == 0xf4) { // Set Velocity
            if (curPos + 1 >= _data.size()) break;
            currentVelocity = std::min<uint8_t>(127, _data[curPos + 1]);
            curPos += 2;
        } else if (b == 0xf8) { // Program Change
            if (curPos + 1 >= _data.size()) break;
            uint8_t prog = static_cast<uint8_t>(_data[curPos + 1] & 0x7f);
            events.push_back({currentTick, 1, {static_cast<uint8_t>(0xc0 | (channel & 0x0f)), prog}});
            curPos += 2;
        } else if (b == 0xf0) { // Pan (Controller 10)
            if (curPos + 1 >= _data.size()) break;
            uint8_t pan = static_cast<uint8_t>(_data[curPos + 1] & 0x7f);
            events.push_back({currentTick, 1, {static_cast<uint8_t>(0xb0 | (channel & 0x0f)), 10, pan}});
            curPos += 2;
        } else if (b == 0xf1) { // Channel Volume (Controller 7)
            if (curPos + 1 >= _data.size()) break;
            uint8_t vol = std::min<uint8_t>(127, _data[curPos + 1]);
            events.push_back({currentTick, 1, {static_cast<uint8_t>(0xb0 | (channel & 0x0f)), 7, vol}});
            curPos += 2;
        } else if (b == 0xf2) { // Pitch Bend (Status 0xE0)
            if (curPos + 1 >= _data.size()) break;
            uint8_t pb = _data[curPos + 1];
            events.push_back({currentTick, 1, {static_cast<uint8_t>(0xe0 | (channel & 0x0f)), 0, static_cast<uint8_t>(pb & 0x7f)}});
            curPos += 2;
        } else if (b == 0xc2) { // Reverb Level (Controller 91)
            if (curPos + 1 >= _data.size()) break;
            uint8_t rev = std::min<uint8_t>(127, _data[curPos + 1]);
            events.push_back({currentTick, 1, {static_cast<uint8_t>(0xb0 | (channel & 0x0f)), 91, rev}});
            curPos += 2;
        } else if (b == 0xc1) { // Chorus Level (Controller 93)
            if (curPos + 1 >= _data.size()) break;
            uint8_t chor = std::min<uint8_t>(127, _data[curPos + 1]);
            events.push_back({currentTick, 1, {static_cast<uint8_t>(0xb0 | (channel & 0x0f)), 93, chor}});
            curPos += 2;
        } else if (b == 0xee) { // Key Transposition
            if (curPos + 1 >= _data.size()) break;
            transpose = static_cast<int8_t>(_data[curPos + 1]);
            curPos += 2;
        } else if (b == 0xfa) { // Call Subroutine
            if (curPos + 2 >= _data.size()) break;
            if (callStack.size() >= 16) {
                // Prevent call stack overflow / circular subroutine loops
                break;
            }
            uint16_t targetOffset = _data[curPos + 1] | (_data[curPos + 2] << 8);
            callStack.push_back(curPos + 3);
            curPos = DS_BASE_OFFSET + targetOffset;
        } else if (b == 0xf9) { // Return from Subroutine
            if (!callStack.empty()) {
                curPos = callStack.back();
                callStack.pop_back();
            } else {
                curPos += 1;
            }
        } else if (b == 0xff) { // Outer Loop: ff <count>
            if (curPos + 1 >= _data.size()) break;
            uint8_t count = _data[curPos + 1];
            if (count == 0) {
                loopStartIp[0] = curPos + 2;
                loopCounter[0] = 0;
                curPos += 2;
            } else {
                if (loopCounter[0] == 0) {
                    loopCounter[0] = count;
                    curPos = loopStartIp[0];
                } else {
                    --loopCounter[0];
                    if (loopCounter[0] > 0) {
                        curPos = loopStartIp[0];
                    } else {
                        curPos += 2;
                        loopStartIp[0] = curPos;
                    }
                }
            }
        } else if (b == 0xfe) { // Inner Loop: fe <count>
            if (curPos + 1 >= _data.size()) break;
            uint8_t count = _data[curPos + 1];
            if (count == 0) {
                loopStartIp[0] = curPos + 2;
                loopStartIp[1] = curPos + 2;
                loopCounter[0] = 0;
                loopCounter[1] = 0;
                curPos += 2;
            } else {
                if (loopCounter[1] == 0) {
                    loopCounter[1] = count;
                    curPos = loopStartIp[1];
                } else {
                    --loopCounter[1];
                    if (loopCounter[1] > 0) {
                        curPos = loopStartIp[1];
                    } else {
                        curPos += 2;
                        loopStartIp[0] = curPos;
                        loopStartIp[1] = curPos;
                    }
                }
            }
        } else if (b == 0xfb) { // Jump
            if (curPos + 2 >= _data.size()) break;
            uint16_t targetOffset = _data[curPos + 1] | (_data[curPos + 2] << 8);
            size_t targetPos = DS_BASE_OFFSET + targetOffset;
            if (targetPos > curPos && targetPos < _data.size()) {
                curPos = targetPos; // Forward jump
            } else {
                break; // Backward jump (repeat loop) - stop to keep MIDI finite
            }
        } else if (b == 0xfc) { // Loop Restart
            curPos += 3;
        } else if (b == 0xfd) { // End of Track
            break;
        } else if (b == 0xbb || b == 0xbc || b == 0xbd || b == 0xbf || b == 0xc0 ||
                   b == 0xc3 || b == 0xe5 || b == 0xe6 || b == 0xf6 || b == 0xf7) {
            curPos += 2;
        } else if (b == 0xbe || b == 0xc4 || b == 0xef || b == 0xf3 ||
                   (b >= 0xd5 && b <= 0xe4) || (b >= 0xe7 && b <= 0xe9)) {
            curPos += 3;
        } else if (b == 0xea || b == 0xeb || b == 0xf5) {
            curPos += 4;
        } else if (b >= 0xc5 && b <= 0xd4) {
            curPos += 5;
        } else {
            curPos += 2;
        }
    }

    std::stable_sort(events.begin(), events.end(), [](const TimedMidiEvent& a, const TimedMidiEvent& b) {
        if (a.tick != b.tick) {
            return a.tick < b.tick;
        }
        return a.priority < b.priority;
    });

    std::vector<uint8_t> trackData;
    uint32_t lastTick = 0;
    for (const auto& ev : events) {
        uint32_t delta = ev.tick - lastTick;
        writeVlq(trackData, delta);
        trackData.insert(trackData.end(), ev.bytes.begin(), ev.bytes.end());
        lastTick = ev.tick;
    }

    // End of Track meta-event
    writeVlq(trackData, 0);
    trackData.push_back(0xff);
    trackData.push_back(0x2f);
    trackData.push_back(0x00);

    return trackData;
}

std::vector<uint8_t> Gsound::createStandardMidi(MusicId id) const {
    const auto* info = getTrackInfo(id);
    if (!info || (info->voices.empty() && info->voiceOffsets.empty())) {
        return {};
    }

    std::vector<std::vector<uint8_t>> voiceTracks;
    if (!info->voices.empty()) {
        for (size_t i = 0; i < info->voices.size(); ++i) {
            voiceTracks.push_back(decodeVoiceTrack(info->voices[i].offset, info->voices[i].channel, i == 0));
        }
    } else {
        for (size_t i = 0; i < info->voiceOffsets.size(); ++i) {
            uint8_t channel = static_cast<uint8_t>(i < 9 ? i : i + 1);
            voiceTracks.push_back(decodeVoiceTrack(info->voiceOffsets[i], channel, i == 0));
        }
    }

    std::vector<uint8_t> midiFile;

    // 1. MThd Header Chunk
    midiFile.push_back('M');
    midiFile.push_back('T');
    midiFile.push_back('h');
    midiFile.push_back('d');

    // Header length: 6 bytes (Big Endian)
    midiFile.push_back(0x00);
    midiFile.push_back(0x00);
    midiFile.push_back(0x00);
    midiFile.push_back(0x06);

    // Format 1 (multi-track synchronous)
    midiFile.push_back(0x00);
    midiFile.push_back(0x01);

    // Number of tracks (Big Endian)
    uint16_t numTracks = static_cast<uint16_t>(voiceTracks.size());
    midiFile.push_back(static_cast<uint8_t>((numTracks >> 8) & 0xff));
    midiFile.push_back(static_cast<uint8_t>(numTracks & 0xff));

    // Division (Ticks per quarter note = 72)
    midiFile.push_back(static_cast<uint8_t>((TICKS_PER_QUARTER >> 8) & 0xff));
    midiFile.push_back(static_cast<uint8_t>(TICKS_PER_QUARTER & 0xff));

    // 2. MTrk Track Chunks
    for (const auto& trackData : voiceTracks) {
        midiFile.push_back('M');
        midiFile.push_back('T');
        midiFile.push_back('r');
        midiFile.push_back('k');

        uint32_t len = static_cast<uint32_t>(trackData.size());
        midiFile.push_back(static_cast<uint8_t>((len >> 24) & 0xff));
        midiFile.push_back(static_cast<uint8_t>((len >> 16) & 0xff));
        midiFile.push_back(static_cast<uint8_t>((len >> 8) & 0xff));
        midiFile.push_back(static_cast<uint8_t>(len & 0xff));

        midiFile.insert(midiFile.end(), trackData.begin(), trackData.end());
    }

    return midiFile;
}

TrackVisualInfo Gsound::getTrackVisualInfo(MusicId id) const {
    TrackVisualInfo info;
    const auto* track = getTrackInfo(id);
    if (!track || (track->voices.empty() && track->voiceOffsets.empty())) {
        return info;
    }

    const size_t voiceCount = !track->voices.empty() ? track->voices.size() : track->voiceOffsets.size();
    info.voiceCount = voiceCount;
    info.tempoBpm = 51; // Authentic nominal BPM corresponding to 60.88 Hz PIT sequencer tick rate
    static constexpr uint32_t MAX_TICKS = 30000;
    static constexpr uint32_t MAX_STEPS = 50000;

    for (size_t v = 0; v < voiceCount; ++v) {
        uint16_t offset = !track->voices.empty() ? track->voices[v].offset : track->voiceOffsets[v];
        size_t curPos = DS_BASE_OFFSET + offset;
        uint32_t currentTick = 0;
        uint8_t currentVelocity = 64;
        int8_t transpose = 0;
        std::vector<size_t> callStack;
        size_t loopStartIp[2] = {curPos, curPos};
        uint16_t loopCounter[2] = {0, 0};
        uint32_t steps = 0;

        while (curPos < _data.size() && currentTick < MAX_TICKS && steps < MAX_STEPS) {
            ++steps;
            uint8_t b = _data[curPos];

            if (b < 0x80) { // Note or Rest
                if (curPos + 1 >= _data.size()) break;
                uint8_t pitch = b;
                uint8_t duration = _data[curPos + 1];
                if (pitch == 0 && duration == 0) {
                    break;
                }
                curPos += 2;

                if (pitch > 0) {
                    uint8_t effPitch = static_cast<uint8_t>(std::clamp<int>(pitch + transpose, 0, 127));
                    info.notes.push_back({static_cast<uint8_t>(v), currentTick, duration, effPitch, currentVelocity});
                }
                currentTick += duration;
            } else if (b == 0xed || b == 0xec) { // Polyphonic Chord
                if (curPos + 1 >= _data.size()) break;
                uint8_t numPitches = _data[curPos + 1];
                if (curPos + 2 + numPitches >= _data.size()) break;
                uint8_t duration = _data[curPos + 2 + numPitches];

                for (uint8_t i = 0; i < numPitches; ++i) {
                    uint8_t p = _data[curPos + 2 + i];
                    if (p > 0) {
                        uint8_t effPitch = static_cast<uint8_t>(std::clamp<int>(p + transpose, 0, 127));
                        info.notes.push_back({static_cast<uint8_t>(v), currentTick, duration, effPitch, currentVelocity});
                    }
                }
                curPos += 3 + numPitches;
                currentTick += duration;
            } else if (b == 0xf4) { // Set Velocity
                if (curPos + 1 >= _data.size()) break;
                currentVelocity = std::min<uint8_t>(127, _data[curPos + 1]);
                curPos += 2;
            } else if (b == 0xf1) { // Channel Volume (Controller 7)
                curPos += 2;
            } else if (b == 0xee) { // Key Transposition
                if (curPos + 1 >= _data.size()) break;
                transpose = static_cast<int8_t>(_data[curPos + 1]);
                curPos += 2;
            } else if (b == 0xfa) { // Call Subroutine
                if (curPos + 2 >= _data.size() || callStack.size() >= 16) break;
                uint16_t targetOffset = _data[curPos + 1] | (_data[curPos + 2] << 8);
                callStack.push_back(curPos + 3);
                curPos = DS_BASE_OFFSET + targetOffset;
            } else if (b == 0xf9) { // Return from Subroutine
                if (!callStack.empty()) {
                    curPos = callStack.back();
                    callStack.pop_back();
                } else {
                    curPos += 1;
                }
            } else if (b == 0xff) { // Outer Loop
                if (curPos + 1 >= _data.size()) break;
                uint8_t count = _data[curPos + 1];
                if (count == 0) {
                    loopStartIp[0] = curPos + 2;
                    loopCounter[0] = 0;
                    curPos += 2;
                } else {
                    if (loopCounter[0] == 0) {
                        loopCounter[0] = count;
                        curPos = loopStartIp[0];
                    } else {
                        --loopCounter[0];
                        if (loopCounter[0] > 0) {
                            curPos = loopStartIp[0];
                        } else {
                            curPos += 2;
                            loopStartIp[0] = curPos;
                        }
                    }
                }
            } else if (b == 0xfe) { // Inner Loop
                if (curPos + 1 >= _data.size()) break;
                uint8_t count = _data[curPos + 1];
                if (count == 0) {
                    loopStartIp[0] = curPos + 2;
                    loopStartIp[1] = curPos + 2;
                    loopCounter[0] = 0;
                    loopCounter[1] = 0;
                    curPos += 2;
                } else {
                    if (loopCounter[1] == 0) {
                        loopCounter[1] = count;
                        curPos = loopStartIp[1];
                    } else {
                        --loopCounter[1];
                        if (loopCounter[1] > 0) {
                            curPos = loopStartIp[1];
                        } else {
                            curPos += 2;
                            loopStartIp[0] = curPos;
                            loopStartIp[1] = curPos;
                        }
                    }
                }
            } else if (b == 0xfb) { // Jump
                if (curPos + 2 >= _data.size()) break;
                uint16_t targetOffset = _data[curPos + 1] | (_data[curPos + 2] << 8);
                size_t targetPos = DS_BASE_OFFSET + targetOffset;
                if (targetPos > curPos && targetPos < _data.size()) {
                    curPos = targetPos;
                } else {
                    break;
                }
            } else if (b == 0xfc) {
                curPos += 3;
            } else if (b == 0xfd) {
                break;
            } else if (b == 0xbb || b == 0xbc || b == 0xbd || b == 0xbf || b == 0xc0 ||
                       b == 0xc3 || b == 0xe5 || b == 0xe6 || b == 0xf6 || b == 0xf7 ||
                       b == 0xf8 || b == 0xf0 || b == 0xf2 || b == 0xc2 || b == 0xc1) {
                curPos += 2;
            } else if (b == 0xbe || b == 0xc4 || b == 0xef || b == 0xf3 ||
                       (b >= 0xd5 && b <= 0xe4) || (b >= 0xe7 && b <= 0xe9)) {
                curPos += 3;
            } else if (b == 0xea || b == 0xeb || b == 0xf5) {
                curPos += 4;
            } else if (b >= 0xc5 && b <= 0xd4) {
                curPos += 5;
            } else {
                curPos += 2;
            }
        }

        if (currentTick > info.totalTicks) {
            info.totalTicks = currentTick;
        }
    }

    return info;
}

bool Gsound::exportMidi(MusicId id, const std::string& outputPath) const {
    auto midi = createStandardMidi(id);
    if (midi.empty()) {
        return false;
    }

    std::ofstream out(outputPath, std::ios::binary);
    if (!out) {
        return false;
    }

    out.write(reinterpret_cast<const char*>(midi.data()), midi.size());
    return out.good();
}

bool Gsound::exportAllMidi(const std::string& outputDir) const {
    std::filesystem::create_directories(outputDir);
    for (const auto& track : _tracks) {
        std::string filename = outputDir + "/" + std::string(getMusicName(track.id)) + ".mid";
        // Replace spaces with underscores
        std::replace(filename.begin() + outputDir.length() + 1, filename.end(), ' ', '_');
        if (!exportMidi(track.id, filename)) {
            return false;
        }
    }
    return true;
}

} // namespace Colonize
