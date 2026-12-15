#include "colonize/Gsound.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <stdexcept>
#include <tuple>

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

Gsound::DecodedTrackData Gsound::decodeTrack(const MusicTrackInfo& info) const {
    DecodedTrackData result;
    if (_data.size() <= DS_BASE_OFFSET) {
        return result;
    }

    std::vector<VoiceInfo> voiceList;
    if (!info.voices.empty()) {
        voiceList = info.voices;
    } else {
        voiceList.reserve(info.voiceOffsets.size());
        for (size_t i = 0; i < info.voiceOffsets.size(); ++i) {
            uint8_t channel = static_cast<uint8_t>(i < 9 ? i : i + 1);
            voiceList.push_back({info.voiceOffsets[i], channel});
        }
    }

    if (voiceList.empty()) {
        return result;
    }

    result.voiceCount = voiceList.size();
    result.voiceMidiEvents.resize(voiceList.size());
    result.voiceEndTicks.assign(voiceList.size(), 0);

    // Copy the DS bytecode segment into mutable driver memory so self-modifying
    // opcodes (0xEA, 0xEB, 0xEC, 0xE7) and native callbacks (0xC4) match DOS execution.
    std::vector<uint8_t> mem(_data.begin() + DS_BASE_OFFSET, _data.end());
    std::array<uint8_t, 256> vars{};

    uint32_t rng = 0x12345678u;
    auto nextRand = [&]() -> uint16_t {
        rng = (rng * 1103515245u + 12345u) & 0x7FFFFFFFu;
        return static_cast<uint16_t>((rng >> 16) & 0x7FFFu);
    };

    using FbState = std::tuple<uint16_t, uint16_t, uint16_t, uint16_t, uint16_t, uint16_t, int8_t, std::array<uint8_t, 256>>;
    struct VoiceState {
        uint16_t ip = 0;
        uint16_t loopStart0 = 0;
        uint16_t loopStart1 = 0;
        uint16_t cnt0 = 0;
        uint16_t cnt1 = 0;
        uint16_t retAddr = 0;
        uint8_t channel = 0;
        uint8_t velocity = 64;
        uint16_t dur = 1; // Initial tick decrements 1 -> 0 to run immediately at tick 0
        int8_t transpose = 0;
        bool active = true;
        bool inInfiniteLoop = false;
        std::set<FbState> fbStates;
    };

    std::vector<VoiceState> voices(voiceList.size());
    for (size_t i = 0; i < voiceList.size(); ++i) {
        voices[i].ip = voiceList[i].offset;
        voices[i].loopStart0 = voiceList[i].offset;
        voices[i].loopStart1 = voiceList[i].offset;
        voices[i].channel = voiceList[i].channel;

        // Hardware PIT timer: 1193182 / 1960 / 10 = 60.8766 Hz (~16426.66 us/tick).
        // For TICKS_PER_QUARTER (72): 72 * 16426.66 us = 1182720 us (~50.73 nominal BPM).
        if (i == 0) {
            static constexpr uint32_t NOMINAL_USPQN = 1182720;
            result.voiceMidiEvents[0].push_back({0, 0, {
                0xff, 0x51, 0x03,
                static_cast<uint8_t>((NOMINAL_USPQN >> 16) & 0xff),
                static_cast<uint8_t>((NOMINAL_USPQN >> 8) & 0xff),
                static_cast<uint8_t>(NOMINAL_USPQN & 0xff)
            }});
        }
    }

    auto readU16 = [&](size_t offset) -> uint16_t {
        return static_cast<uint16_t>(mem[offset] | (mem[offset + 1] << 8));
    };

    static constexpr uint32_t MAX_TICKS = 30000;
    static constexpr uint32_t MAX_OPS_PER_TICK = 500;

    for (uint32_t tick = 0; tick < MAX_TICKS; ++tick) {
        bool anyActive = false;
        std::vector<size_t> prevEventCounts(voices.size(), 0);
        for (size_t vi = 0; vi < voices.size(); ++vi) {
            prevEventCounts[vi] = result.voiceMidiEvents[vi].size();
        }
        const size_t prevNotesCount = result.notes.size();

        for (size_t vi = 0; vi < voices.size(); ++vi) {
            auto& v = voices[vi];
            if (!v.active) {
                continue;
            }
            anyActive = true;
            --v.dur;
            if (v.dur > 0) {
                continue;
            }

            auto& events = result.voiceMidiEvents[vi];
            const uint8_t chLow = static_cast<uint8_t>(v.channel & 0x0f);
            bool hitFbRepeatThisTick = false;

            for (uint32_t ops = 0; ops < MAX_OPS_PER_TICK; ++ops) {
                const size_t ip = v.ip;
                if (ip >= mem.size()) {
                    v.active = false;
                    result.voiceEndTicks[vi] = tick;
                    break;
                }

                const uint8_t b = mem[ip];

                if (b <= 0xBA) { // Note or Rest
                    if (ip + 1 >= mem.size()) {
                        v.active = false;
                        result.voiceEndTicks[vi] = tick;
                        break;
                    }
                    const uint8_t pitch = b;
                    const uint8_t duration = mem[ip + 1];
                    v.ip = static_cast<uint16_t>(ip + 2);
                    if (pitch == 0 && duration == 0) {
                        v.active = false;
                        result.voiceEndTicks[vi] = tick;
                        break;
                    }
                    if (pitch > 0 && duration > 0) {
                        const uint8_t effPitch = static_cast<uint8_t>(
                            std::clamp<int>(static_cast<int>(pitch) + v.transpose, 0, 127));
                        events.push_back({tick, 3, {static_cast<uint8_t>(0x90 | chLow), effPitch, v.velocity}});
                        events.push_back({tick + duration, 2, {static_cast<uint8_t>(0x80 | chLow), effPitch, 0}});
                        result.notes.push_back({static_cast<uint8_t>(vi), tick, duration, effPitch, v.velocity});
                    }
                    v.dur = duration;
                    if (duration > 0) {
                        break;
                    }
                    continue;
                }

                if (b == 0xED) { // Polyphonic Chord: ed <n> <p0..pn-1> <dur>
                    if (ip + 1 >= mem.size()) {
                        v.active = false;
                        result.voiceEndTicks[vi] = tick;
                        break;
                    }
                    const uint8_t n = mem[ip + 1];
                    if (ip + 2 + n >= mem.size()) {
                        v.active = false;
                        result.voiceEndTicks[vi] = tick;
                        break;
                    }
                    const uint8_t duration = mem[ip + 2 + n];
                    for (uint8_t k = 0; k < n; ++k) {
                        const uint8_t p = mem[ip + 2 + k];
                        if (p > 0 && duration > 0) {
                            const uint8_t effPitch = static_cast<uint8_t>(
                                std::clamp<int>(static_cast<int>(p) + v.transpose, 0, 127));
                            events.push_back({tick, 3, {static_cast<uint8_t>(0x90 | chLow), effPitch, v.velocity}});
                            events.push_back({tick + duration, 2, {static_cast<uint8_t>(0x80 | chLow), effPitch, 0}});
                            result.notes.push_back({static_cast<uint8_t>(vi), tick, duration, effPitch, v.velocity});
                        }
                    }
                    v.ip = static_cast<uint16_t>(ip + 3 + n);
                    v.dur = duration;
                    if (duration > 0) {
                        break;
                    }
                    continue;
                }

                if (b == 0xEC) { // Random Table Patch: ec <n> <b0..bn-1> <off>
                    if (ip + 1 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    const uint8_t n = mem[ip + 1];
                    if (ip + 2 + n >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    if (n > 0) {
                        const uint8_t r = static_cast<uint8_t>(nextRand() % n);
                        const uint8_t val = mem[ip + 2 + r];
                        const uint8_t off = mem[ip + 2 + n];
                        const size_t dst = (ip + 2) + off + n + 1;
                        if (dst < mem.size()) {
                            mem[dst] = val;
                        }
                    }
                    v.ip = static_cast<uint16_t>(ip + 3 + n);
                } else if (b == 0xEB) { // Random Range Patch: eb <lo> <hi> <off>
                    if (ip + 3 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    const uint8_t lo = mem[ip + 1];
                    const uint8_t hi = mem[ip + 2];
                    const uint8_t off = mem[ip + 3];
                    const uint16_t span = (hi >= lo)
                        ? static_cast<uint16_t>(static_cast<uint16_t>(hi) - static_cast<uint16_t>(lo) + 1u)
                        : 1u;
                    const uint8_t val = static_cast<uint8_t>(lo + (nextRand() % span));
                    const size_t dst = (ip + 3) + off + 1;
                    if (dst < mem.size()) {
                        mem[dst] = val;
                    }
                    v.ip = static_cast<uint16_t>(ip + 4);
                } else if (b == 0xEA) { // Indexed Table Patch: ea <varIdx> <n> <b0..bn-1> <off>
                    if (ip + 2 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    const uint8_t vIdx = mem[ip + 1];
                    const uint8_t n = mem[ip + 2];
                    if (ip + 3 + n >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    const uint8_t idx = vars[vIdx];
                    const uint8_t val = (ip + 3 + idx < mem.size()) ? mem[ip + 3 + idx] : 0;
                    const uint8_t off = mem[ip + 3 + n];
                    const size_t dst = (ip + 3) + off + n + 1;
                    if (dst < mem.size()) {
                        mem[dst] = val;
                    }
                    v.ip = static_cast<uint16_t>(ip + 4 + n);
                } else if (b >= 0xC5 && b <= 0xD4) { // Conditional Jump/Call
                    if (ip + 4 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    const uint8_t a = mem[ip + 1];
                    const uint8_t arg2 = mem[ip + 2];
                    const uint16_t tgt = readU16(ip + 3);
                    const bool isCall = (b <= 0xCC);
                    const bool isVar2 = ((b >= 0xCD && b <= 0xD0) || (b >= 0xC5 && b <= 0xC8));
                    const uint8_t lhs = vars[a];
                    const uint8_t rhs = isVar2 ? vars[arg2] : arg2;
                    const int opKind = (0xD4 - b) % 4;
                    const bool cond = (opKind == 0) ? (lhs == rhs)
                                    : (opKind == 1) ? (lhs != rhs)
                                    : (opKind == 2) ? (lhs < rhs)
                                                    : (lhs > rhs);
                    v.inInfiniteLoop = false;
                    if (cond) {
                        if (isCall) {
                            v.retAddr = static_cast<uint16_t>(ip + 5);
                        }
                        v.ip = tgt;
                    } else {
                        v.ip = static_cast<uint16_t>(ip + 5);
                    }
                } else if (b == 0xE9) {
                    if (ip + 2 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    vars[mem[ip + 1]] = mem[ip + 2];
                    v.ip = static_cast<uint16_t>(ip + 3);
                } else if (b == 0xE8) {
                    if (ip + 2 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    vars[mem[ip + 1]] = vars[mem[ip + 2]];
                    v.ip = static_cast<uint16_t>(ip + 3);
                } else if (b == 0xE7) {
                    if (ip + 2 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    const size_t dst = (ip + 2) + mem[ip + 2] + 1;
                    if (dst < mem.size()) {
                        mem[dst] = vars[mem[ip + 1]];
                    }
                    v.ip = static_cast<uint16_t>(ip + 3);
                } else if (b == 0xE6) {
                    if (ip + 1 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    ++vars[mem[ip + 1]];
                    v.ip = static_cast<uint16_t>(ip + 2);
                } else if (b == 0xE5) {
                    if (ip + 1 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    --vars[mem[ip + 1]];
                    v.ip = static_cast<uint16_t>(ip + 2);
                } else if (b >= 0xD5 && b <= 0xE4) {
                    if (ip + 2 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    const uint8_t a = mem[ip + 1];
                    const uint8_t arg2 = mem[ip + 2];
                    const bool isVar2 = (((0xE4 - b) % 2) == 1);
                    const uint8_t rhs = isVar2 ? vars[arg2] : arg2;
                    const int kind = (0xE4 - b) / 2;
                    switch (kind) {
                        case 0: vars[a] = static_cast<uint8_t>(vars[a] + rhs); break;
                        case 1: vars[a] = static_cast<uint8_t>(vars[a] - rhs); break;
                        case 2: vars[a] = static_cast<uint8_t>(vars[a] * rhs); break;
                        case 3: vars[a] = rhs ? static_cast<uint8_t>(vars[a] / rhs) : 0; break;
                        case 4: vars[a] = rhs ? static_cast<uint8_t>(vars[a] % rhs) : 0; break;
                        case 5: vars[a] = static_cast<uint8_t>(vars[a] & rhs); break;
                        case 6: vars[a] = static_cast<uint8_t>(vars[a] | rhs); break;
                        case 7: vars[a] = static_cast<uint8_t>(vars[a] ^ rhs); break;
                        default: break;
                    }
                    v.ip = static_cast<uint16_t>(ip + 3);
                } else if (b == 0xC4) { // Native callback stub
                    if (ip + 2 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    const uint16_t tgt = readU16(ip + 1);
                    if (tgt == 0x2E02) { // Cornwall duration toggle
                        if (0x485F < mem.size()) {
                            mem[0x485F] = (mem[0x485F] == 0x10) ? 0x18 : 0x10;
                        }
                    } else if (tgt == 0x2C66) { // JoeClark pitch swap
                        uint8_t bl = 0x32;
                        uint8_t bh = 0x35;
                        if ((nextRand() & 4u) != 0) {
                            std::swap(bl, bh);
                        }
                        if (0x2D76 < mem.size()) {
                            mem[0x2D47] = bl;
                            mem[0x2D72] = bh;
                            mem[0x2D4B] = bh;
                            mem[0x2D76] = bl;
                        }
                    }
                    v.ip = static_cast<uint16_t>(ip + 3);
                } else if (b == 0xFF) { // Outer Loop (CS:02af)
                    if (ip + 1 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    const uint8_t count = mem[ip + 1];
                    if (v.cnt0 == 0) {
                        if (count == 0) {
                            v.ip = static_cast<uint16_t>(ip + 2);
                            v.loopStart0 = v.ip;
                        } else {
                            v.cnt0 = count;
                            v.ip = v.loopStart0;
                        }
                    } else {
                        --v.cnt0;
                        if (v.cnt0 == 0) {
                            v.ip = static_cast<uint16_t>(ip + 2);
                            v.loopStart0 = v.ip;
                        } else {
                            v.ip = v.loopStart0;
                        }
                    }
                } else if (b == 0xFE) { // Inner Loop (CS:0315)
                    if (ip + 1 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    const uint8_t count = mem[ip + 1];
                    if (v.cnt1 == 0) {
                        if (count == 0) {
                            v.ip = static_cast<uint16_t>(ip + 2);
                            v.loopStart1 = v.ip;
                            v.loopStart0 = v.ip;
                            v.cnt0 = 0;
                        } else {
                            v.cnt1 = count;
                            v.ip = v.loopStart1;
                            v.loopStart0 = v.ip;
                        }
                    } else {
                        --v.cnt1;
                        if (v.cnt1 == 0) {
                            v.ip = static_cast<uint16_t>(ip + 2);
                            v.loopStart1 = v.ip;
                            v.loopStart0 = v.ip;
                        } else {
                            v.ip = v.loopStart1;
                            v.loopStart0 = v.ip;
                        }
                    }
                } else if (b == 0xFA) { // Call Subroutine
                    if (ip + 2 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    v.retAddr = static_cast<uint16_t>(ip + 3);
                    v.ip = readU16(ip + 1);
                } else if (b == 0xF9) { // Return from Subroutine
                    if (v.retAddr != 0) {
                        v.ip = v.retAddr;
                        v.retAddr = 0;
                    } else {
                        v.ip = static_cast<uint16_t>(ip + 1);
                    }
                } else if (b == 0xFB) { // Jump (detect true infinite repeat loops via full VM state)
                    if (ip + 2 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    FbState state{static_cast<uint16_t>(ip), v.cnt0, v.cnt1, v.retAddr, v.loopStart0, v.loopStart1, v.transpose, vars};
                    if (!v.fbStates.insert(state).second) {
                        if (hitFbRepeatThisTick) {
                            v.active = false;
                            result.voiceEndTicks[vi] = tick;
                            break;
                        }
                        hitFbRepeatThisTick = true;
                        v.inInfiniteLoop = true;
                    } else {
                        v.inInfiniteLoop = false;
                    }
                    v.ip = readU16(ip + 1);
                } else if (b == 0xFC) { // Loop Restart Jump (CS:03bc)
                    if (ip + 2 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    FbState state{static_cast<uint16_t>(ip), v.cnt0, v.cnt1, v.retAddr, v.loopStart0, v.loopStart1, v.transpose, vars};
                    if (!v.fbStates.insert(state).second) {
                        if (hitFbRepeatThisTick) {
                            v.active = false;
                            result.voiceEndTicks[vi] = tick;
                            break;
                        }
                        hitFbRepeatThisTick = true;
                        v.inInfiniteLoop = true;
                    } else {
                        v.inInfiniteLoop = false;
                    }
                    const uint16_t tgt = readU16(ip + 1);
                    v.ip = tgt;
                    v.loopStart0 = tgt;
                    v.loopStart1 = tgt;
                } else if (b == 0xFD) { // End of Track
                    v.active = false;
                    result.voiceEndTicks[vi] = tick;
                    break;
                } else if (b == 0xEE) { // Key Transposition
                    if (ip + 1 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    v.transpose = static_cast<int8_t>(mem[ip + 1]);
                    v.ip = static_cast<uint16_t>(ip + 2);
                } else if (b == 0xF4) { // Set Velocity
                    if (ip + 1 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    v.velocity = std::min<uint8_t>(127, mem[ip + 1]);
                    v.ip = static_cast<uint16_t>(ip + 2);
                } else if (b == 0xF8) { // Program Change
                    if (ip + 1 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    const uint8_t prog = static_cast<uint8_t>(mem[ip + 1] & 0x7f);
                    events.push_back({tick, 1, {static_cast<uint8_t>(0xc0 | chLow), prog}});
                    v.ip = static_cast<uint16_t>(ip + 2);
                } else if (b == 0xF0) { // Pan (CC 10)
                    if (ip + 1 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    const uint8_t pan = static_cast<uint8_t>(mem[ip + 1] & 0x7f);
                    events.push_back({tick, 1, {static_cast<uint8_t>(0xb0 | chLow), 10, pan}});
                    v.ip = static_cast<uint16_t>(ip + 2);
                } else if (b == 0xF1) { // Channel Volume (CC 7)
                    if (ip + 1 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    const uint8_t vol = std::min<uint8_t>(127, mem[ip + 1]);
                    events.push_back({tick, 1, {static_cast<uint8_t>(0xb0 | chLow), 7, vol}});
                    v.ip = static_cast<uint16_t>(ip + 2);
                } else if (b == 0xF2) { // Pitch Bend (0xE0)
                    if (ip + 1 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    const uint8_t pb = static_cast<uint8_t>(mem[ip + 1] & 0x7f);
                    events.push_back({tick, 1, {static_cast<uint8_t>(0xe0 | chLow), 0, pb}});
                    v.ip = static_cast<uint16_t>(ip + 2);
                } else if (b == 0xC2) { // Reverb Level (CC 91)
                    if (ip + 1 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    const uint8_t rev = std::min<uint8_t>(127, mem[ip + 1]);
                    events.push_back({tick, 1, {static_cast<uint8_t>(0xb0 | chLow), 91, rev}});
                    v.ip = static_cast<uint16_t>(ip + 2);
                } else if (b == 0xC1) { // Chorus Level (CC 93)
                    if (ip + 1 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    const uint8_t chor = std::min<uint8_t>(127, mem[ip + 1]);
                    events.push_back({tick, 1, {static_cast<uint8_t>(0xb0 | chLow), 93, chor}});
                    v.ip = static_cast<uint16_t>(ip + 2);
                } else if (b == 0xBB) { // Pitch Bend Sensitivity (RPN 0,0)
                    if (ip + 1 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    const uint8_t range = static_cast<uint8_t>(mem[ip + 1] & 0x7f);
                    events.push_back({tick, 1, {static_cast<uint8_t>(0xb0 | chLow), 101, 0}});
                    events.push_back({tick, 1, {static_cast<uint8_t>(0xb0 | chLow), 100, 0}});
                    events.push_back({tick, 1, {static_cast<uint8_t>(0xb0 | chLow), 6, range}});
                    events.push_back({tick, 1, {static_cast<uint8_t>(0xb0 | chLow), 38, 0}});
                    v.ip = static_cast<uint16_t>(ip + 2);
                } else if (b == 0xBE || b == 0xEF || b == 0xF3) {
                    if (ip + 2 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    v.ip = static_cast<uint16_t>(ip + 3);
                } else if (b == 0xF5) {
                    if (ip + 3 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    v.ip = static_cast<uint16_t>(ip + 4);
                } else {
                    if (ip + 1 >= mem.size()) { v.active = false; result.voiceEndTicks[vi] = tick; break; }
                    v.ip = static_cast<uint16_t>(ip + 2);
                }
            }
            if (v.active && v.dur == 0) {
                v.active = false;
                result.voiceEndTicks[vi] = tick;
            }
        }

        if (!anyActive) {
            break;
        }
        bool allRemainingInInfiniteLoop = true;
        for (size_t vi = 0; vi < voices.size(); ++vi) {
            if (voices[vi].active && !voices[vi].inInfiniteLoop) {
                allRemainingInInfiniteLoop = false;
                break;
            }
        }
        if (allRemainingInInfiniteLoop) {
            for (size_t vi = 0; vi < voices.size(); ++vi) {
                if (voices[vi].active) {
                    result.voiceMidiEvents[vi].resize(prevEventCounts[vi]);
                    result.voiceEndTicks[vi] = tick;
                    voices[vi].active = false;
                }
            }
            result.notes.resize(prevNotesCount);
            break;
        }
    }

    for (size_t vi = 0; vi < voices.size(); ++vi) {
        if (voices[vi].active) {
            result.voiceEndTicks[vi] = MAX_TICKS;
        }
        uint32_t maxVoiceTick = result.voiceEndTicks[vi];
        for (const auto& ev : result.voiceMidiEvents[vi]) {
            if (ev.tick > maxVoiceTick) {
                maxVoiceTick = ev.tick;
            }
        }
        if (maxVoiceTick > result.totalTicks) {
            result.totalTicks = maxVoiceTick;
        }
    }

    return result;
}

std::vector<uint8_t> Gsound::createStandardMidi(MusicId id) const {
    const auto* info = getTrackInfo(id);
    if (!info || (info->voices.empty() && info->voiceOffsets.empty())) {
        return {};
    }

    DecodedTrackData decoded = decodeTrack(*info);
    if (decoded.voiceMidiEvents.empty()) {
        return {};
    }

    std::vector<std::vector<uint8_t>> voiceTracks;
    voiceTracks.reserve(decoded.voiceMidiEvents.size());
    for (size_t vi = 0; vi < decoded.voiceMidiEvents.size(); ++vi) {
        auto& events = decoded.voiceMidiEvents[vi];
        std::stable_sort(events.begin(), events.end(), [](const TimedMidiEvent& a, const TimedMidiEvent& b) {
            if (a.tick != b.tick) {
                return a.tick < b.tick;
            }
            return a.priority < b.priority;
        });

        std::vector<uint8_t> trackData;
        uint32_t lastTick = 0;
        for (const auto& ev : events) {
            const uint32_t delta = ev.tick - lastTick;
            writeVlq(trackData, delta);
            trackData.insert(trackData.end(), ev.bytes.begin(), ev.bytes.end());
            lastTick = ev.tick;
        }

        const uint32_t eotTick = std::max(lastTick, decoded.voiceEndTicks[vi]);
        writeVlq(trackData, eotTick - lastTick);
        trackData.push_back(0xff);
        trackData.push_back(0x2f);
        trackData.push_back(0x00);
        voiceTracks.push_back(std::move(trackData));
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

    DecodedTrackData decoded = decodeTrack(*track);
    info.voiceCount = decoded.voiceCount;
    info.tempoBpm = 51; // Authentic nominal BPM corresponding to 60.88 Hz PIT sequencer tick rate
    info.totalTicks = decoded.totalTicks;
    info.notes = std::move(decoded.notes);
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
