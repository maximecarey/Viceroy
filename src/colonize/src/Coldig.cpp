#include "colonize/Coldig.h"
#include <fstream>
#include <stdexcept>
#include <cstring>
#include <filesystem>
#include <iomanip>
#include <sstream>

namespace Colonize {

static const std::vector<SoundTableEntry> STATIC_SOUND_TABLE = {
    {      0,  4960, 19050, SoundId::WarDrumLoudest},
    {   4960,  4952, 19050, SoundId::WarDrumClose},
    {   9912,  4833, 19050, SoundId::WarDrumMedium},
    {  14745,  4683, 19050, SoundId::WarDrumFar},
    {  19428,  4718, 19050, SoundId::WarDrumDistant},
    {  24146, 46745, 11025, SoundId::NativeAttackDragoon},
    {  70891, 39737, 11025, SoundId::NativeAttackRaid},
    { 110628, 51364, 11025, SoundId::NativeAttackCavalry},
    { 161992, 61684, 11025, SoundId::CavalryGallop},
    { 223676, 45999, 11025, SoundId::GoodsBoycottTeaParty},
    { 269675, 42299, 11025, SoundId::NavalCombat},
    { 311974, 39737, 11025, SoundId::NativeAttackAmbush},
    { 351711, 38912, 11025, SoundId::WagonTrain},
    { 390623, 60739, 11025, SoundId::ColonyFounded},
    { 451362, 61684, 11025, SoundId::DragoonAttackGunfire},
    { 513046, 57327, 11025, SoundId::SonsOfLibertyCheering},
    { 570373, 46480, 11025, SoundId::ShipSinking},
    { 616853, 12040, 11025, SoundId::GunfireRicochetLand},
    { 628893, 12545, 11025, SoundId::CannonballWaterSplash},
    { 641438, 59707, 11025, SoundId::ColonyBurning},
    { 701145, 22418, 11025, SoundId::UnitPerishing},
    { 723563,  8557, 11025, SoundId::WeaponReload},
    { 732120, 42496, 11025, SoundId::MusketVolley},
    { 774616,  5894, 11025, SoundId::SmallCannonClose},
    { 780510,  7941, 11025, SoundId::SmallCannonDistant},
    { 788451, 20992, 11025, SoundId::HeavyCannonClose},
    { 809443, 34623, 11025, SoundId::HeavyCannonDistant},
    { 844066, 19299, 11025, SoundId::ArtilleryBombardment},
    { 863365, 30207, 11025, SoundId::ShipDamaged},
    { 893572, 11071, 11025, SoundId::ShipEvades},
    { 904643, 13629, 11025, SoundId::NavalCannonBlast},
    { 918272,  5455, 11025, SoundId::MusketShot1},
    { 923727,  9407, 11025, SoundId::MusketShot2},
    { 933134, 36299, 11025, SoundId::ColonyCaptured},
    { 969433, 24322, 11025, SoundId::ColonyDestroyed}
};

const std::vector<SoundTableEntry>& Coldig::getIndexTable() {
    return STATIC_SOUND_TABLE;
}

Coldig::Coldig(const std::string& filepath) {
    if (!load(filepath)) {
        throw std::runtime_error("Failed to load COLDIG file: " + filepath);
    }
}

Coldig::Coldig(std::istream& stream) {
    if (!load(stream)) {
        throw std::runtime_error("Failed to load COLDIG from stream");
    }
}

bool Coldig::load(const std::string& filepath) {
    std::ifstream file(filepath, std::ios::binary);
    if (!file.is_open()) {
        return false;
    }
    return load(file);
}

bool Coldig::load(std::istream& stream) {
    _sounds.clear();
    
    // Read entire stream into a contiguous buffer
    stream.seekg(0, std::ios::end);
    std::streamsize fileSize = stream.tellg();
    stream.seekg(0, std::ios::beg);

    if (fileSize <= 0) {
        return false;
    }

    std::vector<uint8_t> buffer(static_cast<size_t>(fileSize));
    if (!stream.read(reinterpret_cast<char*>(buffer.data()), fileSize)) {
        return false;
    }

    const auto& table = getIndexTable();
    _sounds.reserve(table.size());

    for (const auto& entry : table) {
        if (entry.offset + entry.length > buffer.size()) {
            throw std::runtime_error("COLDIG file truncated: sound offset beyond end of file");
        }

        SoundEffect sfx;
        sfx.id = entry.id;
        sfx.offset = entry.offset;
        sfx.length = entry.length;
        sfx.sampleRate = entry.sampleRate;
        sfx.duration = static_cast<double>(entry.length) / static_cast<double>(entry.sampleRate);
        sfx.pcmData.assign(buffer.begin() + entry.offset, buffer.begin() + entry.offset + entry.length);

        _sounds.push_back(std::move(sfx));
    }

    return !_sounds.empty();
}

const SoundEffect& Coldig::getSound(size_t index) const {
    if (index >= _sounds.size()) {
        throw std::out_of_range("Sound effect index out of range: " + std::to_string(index));
    }
    return _sounds[index];
}

const SoundEffect& Coldig::getSound(SoundId id) const {
    return getSound(static_cast<size_t>(id));
}

std::vector<uint8_t> Coldig::createWavHeader(uint32_t pcmSize, uint32_t sampleRate, 
                                             uint16_t channels, uint16_t bitsPerSample) {
    std::vector<uint8_t> header(44);
    uint32_t byteRate = sampleRate * channels * (bitsPerSample / 8);
    uint16_t blockAlign = channels * (bitsPerSample / 8);
    uint32_t totalChunkSize = 36 + pcmSize;

    // RIFF chunk descriptor
    std::memcpy(&header[0], "RIFF", 4);
    std::memcpy(&header[4], &totalChunkSize, 4);
    std::memcpy(&header[8], "WAVE", 4);

    // "fmt " subchunk
    std::memcpy(&header[12], "fmt ", 4);
    uint32_t subchunk1Size = 16;
    uint16_t audioFormat = 1; // PCM
    std::memcpy(&header[16], &subchunk1Size, 4);
    std::memcpy(&header[20], &audioFormat, 2);
    std::memcpy(&header[22], &channels, 2);
    std::memcpy(&header[24], &sampleRate, 4);
    std::memcpy(&header[28], &byteRate, 4);
    std::memcpy(&header[32], &blockAlign, 2);
    std::memcpy(&header[34], &bitsPerSample, 2);

    // "data" subchunk
    std::memcpy(&header[36], "data", 4);
    std::memcpy(&header[40], &pcmSize, 4);

    return header;
}

bool Coldig::exportWav(size_t index, const std::string& outputPath) const {
    const auto& sfx = getSound(index);
    std::ofstream out(outputPath, std::ios::binary);
    if (!out) {
        return false;
    }

    auto header = createWavHeader(static_cast<uint32_t>(sfx.pcmData.size()), sfx.sampleRate);
    out.write(reinterpret_cast<const char*>(header.data()), header.size());
    out.write(reinterpret_cast<const char*>(sfx.pcmData.data()), sfx.pcmData.size());
    return out.good();
}

bool Coldig::exportWav(SoundId id, const std::string& outputPath) const {
    return exportWav(static_cast<size_t>(id), outputPath);
}

bool Coldig::exportAllWav(const std::string& outputDir) const {
    std::filesystem::create_directories(outputDir);
    for (size_t i = 0; i < _sounds.size(); ++i) {
        std::ostringstream ss;
        ss << outputDir << "/" << std::setw(2) << std::setfill('0') << i 
           << "_" << getSoundName(_sounds[i].id) << ".wav";
        if (!exportWav(i, ss.str())) {
            return false;
        }
    }
    return true;
}

} // namespace Colonize
