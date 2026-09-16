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
    uint8_t buffer[4];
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

    auto addTrack = [this](MusicId id, std::vector<uint16_t> voices) {
        MusicTrackInfo info;
        info.id = id;
        info.name = std::string(getMusicName(id));
        info.category = getMusicCategory(id);
        info.voiceOffsets = std::move(voices);
        _tracks.push_back(std::move(info));
    };

    // 25 In-game soundtrack tunes
    addTrack(MusicId::BirdSong,                 {0x3c64, 0x3cfc, 0x3e89, 0x3ea7, 0x3ec5});
    addTrack(MusicId::SmokyTune,                {0x512e, 0x532d, 0x53b1, 0x5467});
    addTrack(MusicId::Cornwall,                 {0x46d8, 0x4864, 0x4871, 0x499c});
    addTrack(MusicId::ShadyGrove,               {0x5612, 0x56b6, 0x571e, 0x572b, 0x5807, 0x5909});
    addTrack(MusicId::FiddlersDance,            {0x4c90, 0x4c9e, 0x4f11, 0x4f81, 0x50ce});
    addTrack(MusicId::JineTheCavalry,           {0x3f3e});
    addTrack(MusicId::JoeClark,                 {0x2310, 0x234c, 0x242a, 0x2a47, 0x2ae8, 0x2b82});
    addTrack(MusicId::LittleFiddle,             {0x3860, 0x380c, 0x3b66, 0x3b5d});
    addTrack(MusicId::BonnyMorn,                {0x707c, 0x719e, 0x729a, 0x74d1, 0x755f, 0x75ef});
    addTrack(MusicId::Hornpipe,                 {0x61f4, 0x6451, 0x651c});
    addTrack(MusicId::HoleInTheWall,            {0x5dae, 0x5dd9, 0x5dff, 0x5e4f, 0x5e87});
    addTrack(MusicId::Nightingale,              {0x5f64, 0x6060, 0x6179});

    addTrack(MusicId::LoveForever,              {0x1638, 0x169e, 0x16a9, 0x16b8, 0x1848, 0x16c7});
    addTrack(MusicId::YorkFusiliers,            {0x1b8a, 0x1c3e, 0x1c49, 0x1c58, 0x1c67});
    addTrack(MusicId::WashingtonArtilleryMarch, {0x0f44, 0x10c5, 0x10d0, 0x10df, 0x12c4, 0x10ee});
    addTrack(MusicId::RoadToBoston,             {0x1638, 0x169e, 0x16a9, 0x16b8, 0x1848, 0x16c7});
    addTrack(MusicId::IndependenceWay,          {0x12e4, 0x1384, 0x138f, 0x1421, 0x14e7, 0x142e});

    addTrack(MusicId::TheReveille,              {0x0f44, 0x10c5, 0x10d0, 0x10df, 0x12c4, 0x10ee});
    addTrack(MusicId::SuccessfulCampaign,       {0x0b14, 0x0bfd, 0x0c08, 0x0c17, 0x0c26});
    addTrack(MusicId::MorellisLesson,           {0x07cc, 0x08b3, 0x08be, 0x08cd, 0x08dc});
    addTrack(MusicId::ToArms,                   {0x03ee, 0x0401, 0x042f, 0x043a, 0x0459});

    addTrack(MusicId::IndianVictory,            {0x0100, 0x0175, 0x0180, 0x018f, 0x019e});
    addTrack(MusicId::Natives,                  {0x4aa1, 0x4a98, 0x4b8d, 0x4c1d, 0x4c73});
    addTrack(MusicId::Tenochtitlan,             {0x5cf5, 0x5cec, 0x5d85, 0x5d8c, 0x5d90});
    addTrack(MusicId::PizarroAtCuzco,           {0x3f3e, 0x4104, 0x4271, 0x433e, 0x4419, 0x4496, 0x4537, 0x4603});

    // Cinematic & Cutscene Themes
    addTrack(MusicId::OpeningVoyage,            {0x7a48, 0x7a6e, 0x7a88, 0x7aa0, 0x7ac7});
    addTrack(MusicId::WoodcutFanfare,           {0x7836});
    addTrack(MusicId::VictoryCelebration,       {0x7eb6, 0x7e32, 0x7f3c, 0x7e54, 0x7e7a});
    addTrack(MusicId::KingAudience,             {0x7fac, 0x7fca, 0x7fea, 0x7ffa, 0x7ec2});
    addTrack(MusicId::DeclarationSignature,     {0x7e32, 0x7f3c, 0x7e54, 0x7e7a, 0x7fac});
    addTrack(MusicId::TeaPartyBoycott,          {0x7f3c, 0x7f4f, 0x7f62, 0x7f80, 0x7e94});
    addTrack(MusicId::ContinentalCongress,      {0x7f62, 0x7f80, 0x7e94, 0x7eaa, 0x7eb6});
    addTrack(MusicId::DefeatLoss,               {0x7f80, 0x7e94, 0x7eaa, 0x7eb6, 0x7e32});

    // National Anthems
    addTrack(MusicId::EnglishAnthem,            {0x7fea, 0x7ffa, 0x7ec2});
    addTrack(MusicId::FrenchAnthem,             {0x7fac, 0x7fca, 0x7fea, 0x7ffa, 0x7ec2});
    addTrack(MusicId::SpanishAnthem,            {0x7e54, 0x7e7a, 0x7fac, 0x7fca, 0x7fea});
    addTrack(MusicId::DutchAnthem,              {0x7ed4, 0x7f0c, 0x7f1a, 0x7f24, 0x7f30});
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

std::vector<uint8_t> Gsound::decodeVoiceTrack(uint16_t seqOffset, uint8_t channel) const {
    struct TimedMidiEvent {
        uint32_t tick;
        uint8_t priority; // 0=Meta, 1=Control/Program, 2=NoteOff, 3=NoteOn
        std::vector<uint8_t> bytes;
    };

    std::vector<TimedMidiEvent> events;
    std::vector<size_t> callStack;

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
            uint8_t prog = _data[curPos + 1];
            events.push_back({currentTick, 1, {static_cast<uint8_t>(0xc0 | (channel & 0x0f)), prog}});
            curPos += 2;
        } else if (b == 0xf0) { // Pan (Controller 10)
            if (curPos + 1 >= _data.size()) break;
            uint8_t pan = _data[curPos + 1];
            events.push_back({currentTick, 1, {static_cast<uint8_t>(0xb0 | (channel & 0x0f)), 10, pan}});
            curPos += 2;
        } else if (b == 0xf1) { // Set Tempo
            if (curPos + 1 >= _data.size()) break;
            uint8_t bpm = _data[curPos + 1];
            if (bpm > 0) {
                uint32_t uspqn = 60000000 / bpm;
                events.push_back({currentTick, 0, {
                    0xff, 0x51, 0x03,
                    static_cast<uint8_t>((uspqn >> 16) & 0xff),
                    static_cast<uint8_t>((uspqn >> 8) & 0xff),
                    static_cast<uint8_t>(uspqn & 0xff)
                }});
            }
            curPos += 2;
        } else if (b == 0xf2) { // Channel Volume (Controller 7)
            if (curPos + 1 >= _data.size()) break;
            uint8_t vol = std::min<uint8_t>(127, _data[curPos + 1]);
            events.push_back({currentTick, 1, {static_cast<uint8_t>(0xb0 | (channel & 0x0f)), 7, vol}});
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
    if (!info || info->voiceOffsets.empty()) {
        return {};
    }

    std::vector<std::vector<uint8_t>> voiceTracks;
    for (size_t i = 0; i < info->voiceOffsets.size(); ++i) {
        // Skip channel 9 (GM Percussion / Drum kit) so melodic instruments aren't played as drums
        uint8_t channel = static_cast<uint8_t>(i < 9 ? i : i + 1);
        voiceTracks.push_back(decodeVoiceTrack(info->voiceOffsets[i], channel));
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
    if (!track || track->voiceOffsets.empty()) {
        return info;
    }

    info.voiceCount = track->voiceOffsets.size();
    static constexpr uint32_t MAX_TICKS = 30000;
    static constexpr uint32_t MAX_STEPS = 50000;

    for (size_t v = 0; v < track->voiceOffsets.size(); ++v) {
        size_t curPos = DS_BASE_OFFSET + track->voiceOffsets[v];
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
            } else if (b == 0xf1) { // Set Tempo
                if (curPos + 1 >= _data.size()) break;
                uint8_t bpm = _data[curPos + 1];
                if (bpm > 0) {
                    info.tempoBpm = bpm;
                }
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
                        if (loopCounter[0] > 0) curPos = loopStartIp[0];
                        else curPos += 2;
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
                        if (loopCounter[1] > 0) curPos = loopStartIp[1];
                        else curPos += 2;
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
