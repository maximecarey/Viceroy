#include <iostream>
#include <cassert>
#include <sstream>
#include <fstream>
#include <vector>
#include <stdexcept>
#include <filesystem>
#include <cstring>
#include <set>
#include "colonize/MadsPack.h"
#include "colonize/RleDecoder.h"
#include "colonize/Palette.h"
#include "colonize/Font.h"
#include "colonize/Picture.h"
#include "colonize/SpriteSheet.h"
#include "colonize/Coldig.h"
#include "colonize/SoundId.h"
#include "colonize/Gsound.h"
#include "colonize/MusicId.h"
#include "colonize/utils.h"
#include "SoundManager.h"
#include "Screen.h"
#include "DialogRenderer.h"
#include "PaletteConstants.h"
#include "RenderUtils.h"
#include "TextureUtils.h"
#include "TextCache.h"
#include "widgets/GameMenu.h"
#include "widgets/MapViewportWidget.h"
#include "widgets/SidePanelWidget.h"
#include "widgets/MiniMapWidget.h"
#include "game/SaveGameLoader.h"
#include "colonize/GameData.h"
#include "colonize/TextParser.h"
#include "TestFixturePaths.h"

int gTestsRun = 0;
int gTestsPassed = 0;

#define TEST(name) \
    void name(); \
    struct name##_runner { \
        name##_runner() { \
            gTestsRun++; \
            try { \
                name(); \
                gTestsPassed++; \
                std::cout << "[PASS] " << #name << "\n"; \
            } catch (const std::exception& e) { \
                std::cerr << "[FAIL] " << #name << ": " << e.what() << "\n"; \
            } catch (...) { \
                std::cerr << "[FAIL] " << #name << ": unknown exception\n"; \
            } \
        } \
    }; \
    void name()

// Helper: build a synthetic MadsPack binary buffer
std::vector<uint8_t> createSyntheticMadsPack(const std::vector<std::vector<uint8_t>>& entries) {
    uint16_t count = static_cast<uint16_t>(entries.size());
    std::vector<uint8_t> buffer;
    
    // Magic header (12 bytes)
    const char magic[] = "MADSPACK 2.0";
    buffer.insert(buffer.end(), magic, magic + 12);
    // Padding (2 bytes)
    buffer.push_back(0);
    buffer.push_back(0);

    // Count (2 bytes LE)
    buffer.push_back(static_cast<uint8_t>(count & 0xFF));
    buffer.push_back(static_cast<uint8_t>((count >> 8) & 0xFF));

    // Write header entries (10 bytes per entry)
    for (size_t i = 0; i < entries.size(); ++i) {
        uint32_t length = static_cast<uint32_t>(entries[i].size());

        // Type (1 byte) = COMPRESS_NONE (0)
        buffer.push_back(0);
        // Priority (1 byte)
        buffer.push_back(0);

        // Uncompressed Size (4 bytes LE)
        buffer.push_back(static_cast<uint8_t>(length & 0xFF));
        buffer.push_back(static_cast<uint8_t>((length >> 8) & 0xFF));
        buffer.push_back(static_cast<uint8_t>((length >> 16) & 0xFF));
        buffer.push_back(static_cast<uint8_t>((length >> 24) & 0xFF));

        // Compressed Size (4 bytes LE)
        buffer.push_back(static_cast<uint8_t>(length & 0xFF));
        buffer.push_back(static_cast<uint8_t>((length >> 8) & 0xFF));
        buffer.push_back(static_cast<uint8_t>((length >> 16) & 0xFF));
        buffer.push_back(static_cast<uint8_t>((length >> 24) & 0xFF));
    }

    // Pad remaining header slots to 16 total entries (160 bytes)
    size_t remainingEntries = (entries.size() < 16) ? (16 - entries.size()) : 0;
    buffer.insert(buffer.end(), remainingEntries * 10, 0);

    // Write data chunks
    for (const auto& entry : entries) {
        buffer.insert(buffer.end(), entry.begin(), entry.end());
    }

    return buffer;
}

TEST(test_madspack_empty_stream_throws) {
    std::istringstream stream("");
    bool threw = false;
    try {
        Colonize::MadsPack pack(stream);
    } catch (const std::runtime_error&) {
        threw = true;
    }
    assert(threw && "Empty stream should throw runtime_error");
}

TEST(test_madspack_count_exceeds_max_throws) {
    std::vector<uint8_t> buffer;
    const char magic[] = "MADSPACK 2.0";
    buffer.insert(buffer.end(), magic, magic + 12);
    buffer.push_back(0); // padding
    buffer.push_back(0);
    uint16_t count = 17; // Exceeds MAX_MADSPACK_ENTRIES (16)
    buffer.push_back(static_cast<uint8_t>(count & 0xFF));
    buffer.push_back(static_cast<uint8_t>((count >> 8) & 0xFF));
    buffer.insert(buffer.end(), 200, 0);

    std::string dataStr(reinterpret_cast<char*>(buffer.data()), buffer.size());
    std::istringstream stream(dataStr);
    bool threw = false;
    try {
        Colonize::MadsPack pack(stream);
    } catch (const std::runtime_error&) {
        threw = true;
    }
    assert(threw && "MadsPack count > 16 must throw runtime_error");
}

TEST(test_madspack_synthetic_parsing) {
    std::vector<uint8_t> chunk0 = { 0x01, 0x02, 0x03, 0x04 };
    std::vector<uint8_t> chunk1 = { 0xAA, 0xBB, 0xCC };
    auto packData = createSyntheticMadsPack({ chunk0, chunk1 });

    std::string dataStr(reinterpret_cast<char*>(packData.data()), packData.size());
    std::istringstream stream(dataStr);
    Colonize::MadsPack pack(stream);

    assert(pack.getCount() == 2);
    assert(pack.getItem(0)._data == chunk0);
    assert(pack.getItem(1)._data == chunk1);
    assert(pack[0]._data == chunk0);
    assert(pack[1]._data == chunk1);
}

TEST(test_palette_parsing) {
    std::vector<uint8_t> rawPal(768, 0);
    // Color 1: VGA 16, 32, 63 -> 64, 129, 255
    rawPal[3] = 16;
    rawPal[4] = 32;
    rawPal[5] = 63;

    Colonize::Palette palette(rawPal);
    assert(palette.size() == 256);
    auto c0 = palette.getColor(0);
    assert(c0.r == 0 && c0.g == 0 && c0.b == 0);
    auto c1 = palette.getColor(1);
    assert(c1.r == 64 && c1.g == 129 && c1.b == 255);
}

TEST(test_picture_parsing) {
    // Picture header: height=2 (LE uint16), width=3 (LE uint16) -> { 0x02, 0x00, 0x03, 0x00 }
    std::vector<uint8_t> header = { 0x02, 0x00, 0x03, 0x00 };
    std::vector<uint8_t> pixels = { 1, 2, 3, 4, 5, 6 };
    auto packData = createSyntheticMadsPack({ header, pixels });

    std::string dataStr(reinterpret_cast<char*>(packData.data()), packData.size());
    std::istringstream stream(dataStr);
    Colonize::MadsPack pack(stream);

    Colonize::Picture pic(pack);
    assert(pic.getHeight() == 2);
    assert(pic.getWidth() == 3);
    assert(pic.getPixels() == pixels);
    assert(!pic.hasPalette());
}

TEST(test_rle_decoder_bounds_safety) {
    // Test that truncated/corrupted RLE streams do not crash or read out of bounds
    std::vector<uint8_t> corruptedData = { 0x90, 0x05, 0x01 }; // Truncated CMD_SPECIAL run
    auto decoded = Colonize::RleDecoder::decode(corruptedData, 0, corruptedData.size(), 4, 4);
    assert(decoded.size() == 16);
}

TEST(test_endian_utils) {
    uint8_t buffer16[2] = { 0x34, 0x12 };
    assert(Colonize::ReadLE<uint16_t>(buffer16) == 0x1234);

    uint8_t buffer32[4] = { 0x78, 0x56, 0x34, 0x12 };
    assert(Colonize::ReadLE<uint32_t>(buffer32) == 0x12345678);

    // Test signed types (verify no undefined behavior with sign bit / shifts)
    uint8_t bufferSigned16[2] = { 0x0c, 0xfe }; // -500 in 16-bit 2's complement
    assert(Colonize::ReadLE<int16_t>(bufferSigned16) == -500);

    uint8_t bufferNeg1[2] = { 0xff, 0xff };
    assert(Colonize::ReadLE<int16_t>(bufferNeg1) == -1);

    uint8_t bufferSigned32[4] = { 0xd6, 0xff, 0xff, 0xff }; // -42
    assert(Colonize::ReadLE<int32_t>(bufferSigned32) == -42);

    // Stream reading
    std::istringstream validStream(std::string("\x34\x12", 2));
    assert(Colonize::ReadLE<uint16_t>(validStream) == 0x1234);

    std::istringstream truncatedStream(std::string("\x34", 1));
    bool streamThrew = false;
    try {
        Colonize::ReadLE<uint16_t>(truncatedStream);
    } catch (const std::runtime_error&) {
        streamThrew = true;
    }
    assert(streamThrew && "ReadLE should throw runtime_error on truncated stream");
}

#include "colonize/Animation.h"

TEST(test_animation_parsing_opening) {
    const std::string text = 
        "@CREDITS\n"
        "25, 50, 0, 1\n"
        "120, 135, 0, 2\n"
        "@OPENING\n"
        "0, 78, 1, 640\n"
        "1, 40, 0, 640\n"
        "2, 200, 2, 320\n";
    
    Colonize::TextParser parser;
    Colonize::TextFile tf = parser.parse(text);
    
    Colonize::Animation anim;
    bool ok = anim.loadFromTextFile(tf);
    assert(ok);
    assert(anim.getType() == Colonize::AnimationType::Opening);
    assert(anim.getCredits().size() == 2);
    assert(anim.getCredits()[0].startFrame == 25);
    assert(anim.getCredits()[0].endFrame == 50);
    assert(anim.getSequences().size() == 3);
    assert(anim.getSequences()[0].series == 0);
    assert(anim.getSequences()[0].frame == 78);
}

TEST(test_animation_parsing_closing) {
    const std::string text = 
        "@CLOSING\n"
        "0, 0, -1, 0, 100\n"
        "1, 0, -1, 0, 100\n"
        "6, 0, -1, 0, 80\n";
    
    Colonize::TextParser parser;
    Colonize::TextFile tf = parser.parse(text);
    
    Colonize::Animation anim;
    bool ok = anim.loadFromTextFile(tf);
    assert(ok);
    assert(anim.getType() == Colonize::AnimationType::Closing);
    assert(anim.getSequences().size() == 3);
    assert(anim.getSequences()[2].series == 6);
    assert(anim.getSequences()[2].delay == 80);
}

TEST(test_animation_parsing_woodcut) {
    const std::string text = 
        "@WOODCUT\n"
        "A NEW WORLD\n"
        "DISCOVERY OF THE NEW WORLD\n"
        "BUILDING A COLONY\n";
    
    Colonize::TextParser parser;
    Colonize::TextFile tf = parser.parse(text);
    
    Colonize::Animation anim;
    bool ok = anim.loadFromTextFile(tf);
    assert(ok);
    assert(anim.getType() == Colonize::AnimationType::Woodcut);
    assert(anim.getWoodcuts().size() == 3);
    assert(anim.getWoodcuts()[0] == "A NEW WORLD");
    assert(anim.getWoodcuts()[2] == "BUILDING A COLONY");
}

TEST(test_coldig_table_structure) {
    const auto& table = Colonize::Coldig::getIndexTable();
    assert(table.size() == 35);
    assert(table.size() == Colonize::SOUND_COUNT);

    uint32_t expectedOffset = 0;
    for (size_t i = 0; i < table.size(); ++i) {
        assert(table[i].offset == expectedOffset);
        assert(table[i].length > 0);
        assert(static_cast<size_t>(table[i].id) == i);
        
        // Check sample rate rules
        if (i < 5) {
            assert(table[i].sampleRate == 19050);
        } else {
            assert(table[i].sampleRate == 11025);
        }

        // Check string conversions
        const char* name = Colonize::getSoundName(table[i].id);
        assert(name != nullptr && std::string(name) != "Unknown");
        const char* desc = Colonize::getSoundDescription(table[i].id);
        assert(desc != nullptr && std::string(desc) != "Unknown Sound Effect");

        expectedOffset += table[i].length;
    }

    // Exact total bytes of COLDIG.BIN
    assert(expectedOffset == 993755);
}

TEST(test_coldig_file_loading) {
    // Try to load actual COLDIG.BIN asset if present
    Colonize::Coldig coldig;
    std::string path = ViceroyTest::getAssetPath("COLDIG.BIN");
    if (std::filesystem::exists(path)) {
        bool ok = coldig.load(path);
        assert(ok);
        assert(coldig.isLoaded());
        assert(coldig.soundCount() == 35);

        // Check first sound (War Drum Loudest)
        const auto& sfx0 = coldig.getSound(0);
        assert(sfx0.id == Colonize::SoundId::WarDrumLoudest);
        assert(sfx0.offset == 0);
        assert(sfx0.length == 4960);
        assert(sfx0.sampleRate == 19050);
        assert(sfx0.pcmData.size() == 4960);

        // Check Small Cannon Close
        const auto& cannon = coldig.getSound(Colonize::SoundId::SmallCannonClose);
        assert(cannon.id == Colonize::SoundId::SmallCannonClose);
        assert(cannon.length == 5894);
        assert(cannon.sampleRate == 11025);

        // Check out of range
        bool threw = false;
        try {
            coldig.getSound(35);
        } catch (const std::out_of_range&) {
            threw = true;
        }
        assert(threw);

        // Check WAV header generation
        auto wavHeader = Colonize::Coldig::createWavHeader(1000, 11025);
        assert(wavHeader.size() == 44);
        assert(std::memcmp(&wavHeader[0], "RIFF", 4) == 0);
        assert(std::memcmp(&wavHeader[8], "WAVE", 4) == 0);
    }
}

TEST(test_sound_manager_lifecycle_and_playback) {
    Viceroy::SoundManager soundManager;
    bool inited = soundManager.initialize(ViceroyTest::getAssetsDirString());
    assert(inited);
    assert(soundManager.isInitialized());

    // Check volume and mute APIs
    soundManager.setMasterVolume(0.6f);
    assert(std::abs(soundManager.getMasterVolume() - 0.6f) < 0.001f);

    soundManager.setSfxVolume(0.75f);
    assert(std::abs(soundManager.getSfxVolume() - 0.75f) < 0.001f);

    soundManager.setMusicVolume(0.5f);
    assert(std::abs(soundManager.getMusicVolume() - 0.5f) < 0.001f);

    soundManager.setSfxMuted(true);
    assert(soundManager.isSfxMuted());
    soundManager.setSfxMuted(false);
    assert(!soundManager.isSfxMuted());

    soundManager.setMusicMuted(true);
    assert(soundManager.isMusicMuted());
    soundManager.setMusicMuted(false);
    assert(!soundManager.isMusicMuted());

    // Check sound triggering & stopping
    if (soundManager.getColdig().isLoaded()) {
        soundManager.playSound(Colonize::SoundId::GoodsBoycottTeaParty);
        assert(soundManager.isSoundPlaying(Colonize::SoundId::GoodsBoycottTeaParty));

        soundManager.stopSound(Colonize::SoundId::GoodsBoycottTeaParty);
        assert(!soundManager.isSoundPlaying(Colonize::SoundId::GoodsBoycottTeaParty));

        soundManager.playSound(Colonize::SoundId::WarDrumLoudest);
        soundManager.playSound(Colonize::SoundId::SmallCannonClose);
        soundManager.stopAllSounds();
        assert(!soundManager.isSoundPlaying(Colonize::SoundId::WarDrumLoudest));
        assert(!soundManager.isSoundPlaying(Colonize::SoundId::SmallCannonClose));
    }

    // Check music state machine
    soundManager.playMusic(Viceroy::MusicTrack::OpeningVoyage);
    assert(soundManager.isMusicPlaying());
    assert(!soundManager.isMusicPaused());
    assert(soundManager.getCurrentMusicTrack() == Viceroy::MusicTrack::OpeningVoyage);

    soundManager.pauseMusic();
    assert(soundManager.isMusicPaused());

    soundManager.resumeMusic();
    assert(!soundManager.isMusicPaused());

    soundManager.stopMusic();
    assert(!soundManager.isMusicPlaying());
    assert(soundManager.getCurrentMusicTrack() == Viceroy::MusicTrack::None);

    // Check ScreenManager integration
    Viceroy::ScreenManager screenManager;
    screenManager.setSoundManager(&soundManager);
    assert(screenManager.getSoundManager() == &soundManager);
}

TEST(test_gsound_parser_and_midi_generation) {
    // 1. Verify MusicId metadata functions
    assert(Colonize::getMusicName(Colonize::MusicId::BirdSong) == "Bird Song");
    assert(Colonize::getMusicName(Colonize::MusicId::OpeningVoyage) == "Opening Voyage");
    assert(Colonize::getMusicCategory(Colonize::MusicId::BirdSong) == Colonize::MusicCategory::General);
    assert(Colonize::getMusicCategory(Colonize::MusicId::LoveForever) == Colonize::MusicCategory::Independence);
    assert(Colonize::getMusicCategory(Colonize::MusicId::OpeningVoyage) == Colonize::MusicCategory::Cutscene);
    assert(Colonize::getMusicCategory(Colonize::MusicId::EnglishAnthem) == Colonize::MusicCategory::Anthem);
    assert(!Colonize::getMusicDescription(Colonize::MusicId::BirdSong).empty());

    // 2. Load GSOUND.COL and verify track count
    if (std::filesystem::exists(ViceroyTest::getAssetPath("GSOUND.COL"))) {
        Colonize::Gsound gsound(ViceroyTest::getAssetPath("GSOUND.COL"));
        assert(gsound.isLoaded());
        assert(gsound.getTrackCount() == 38);

        // Check track querying & verified track IDs
        assert(Colonize::MusicId::OpeningVoyage == static_cast<Colonize::MusicId>(0x34));
        assert(Colonize::MusicId::PizarroAtCuzco == static_cast<Colonize::MusicId>(0x35));
        assert(Colonize::MusicId::TheFriarAndTheNun == static_cast<Colonize::MusicId>(0x36));
        assert(Colonize::MusicId::FountainOfYouth == static_cast<Colonize::MusicId>(0x37));
        assert(Colonize::MusicId::HolyCityChime == static_cast<Colonize::MusicId>(0x3c));
        assert(Colonize::MusicId::VictoryCelebration == static_cast<Colonize::MusicId>(0x3d));
        assert(Colonize::MusicId::KingAudience == static_cast<Colonize::MusicId>(0x3e));
        assert(Colonize::MusicId::EnglishAnthem == static_cast<Colonize::MusicId>(0x3f));
        assert(Colonize::MusicId::EnglishNationalAnthem == static_cast<Colonize::MusicId>(0x8020));
        assert(Colonize::MusicId::FrenchAnthem == static_cast<Colonize::MusicId>(0x8021));
        assert(Colonize::MusicId::SpanishAnthem == static_cast<Colonize::MusicId>(0x8022));
        assert(Colonize::MusicId::DutchAnthem == static_cast<Colonize::MusicId>(0x8023));
        assert(Colonize::MusicId::ChurchHymn == static_cast<Colonize::MusicId>(0x8024));
        assert(Colonize::MusicId::DefeatLoss == static_cast<Colonize::MusicId>(0x8025));

        assert(gsound.hasTrack(Colonize::MusicId::BirdSong));
        assert(gsound.hasTrack(Colonize::MusicId::OpeningVoyage));
        assert(gsound.getTrackInfo(Colonize::MusicId::OpeningVoyage)->voices.size() == 8);
        assert(gsound.hasTrack(Colonize::MusicId::PizarroAtCuzco));
        assert(gsound.getTrackInfo(Colonize::MusicId::PizarroAtCuzco)->voices.size() == 5);
        assert(gsound.hasTrack(Colonize::MusicId::TheFriarAndTheNun));
        assert(gsound.hasTrack(Colonize::MusicId::FountainOfYouth));
        assert(gsound.hasTrack(Colonize::MusicId::HolyCityChime));
        assert(gsound.hasTrack(Colonize::MusicId::VictoryCelebration));
        assert(gsound.getTrackInfo(Colonize::MusicId::VictoryCelebration)->voices.size() == 6);
        assert(gsound.hasTrack(Colonize::MusicId::KingAudience));
        assert(gsound.hasTrack(Colonize::MusicId::EnglishAnthem));
        assert(gsound.hasTrack(Colonize::MusicId::EnglishNationalAnthem));
        assert(gsound.getTrackInfo(Colonize::MusicId::EnglishNationalAnthem)->voices.size() == 4);
        assert(gsound.hasTrack(Colonize::MusicId::FrenchAnthem));
        assert(gsound.hasTrack(Colonize::MusicId::SpanishAnthem));
        assert(gsound.hasTrack(Colonize::MusicId::DutchAnthem));
        assert(gsound.hasTrack(Colonize::MusicId::ChurchHymn));
        assert(gsound.hasTrack(Colonize::MusicId::DefeatLoss));

        // 3. Generate SMF Format 1 MIDI for Bird Song
        auto birdMidi = gsound.createStandardMidi(Colonize::MusicId::BirdSong);
        assert(birdMidi.size() > 500);
        // Verify SMF header "MThd"
        assert(std::memcmp(&birdMidi[0], "MThd", 4) == 0);
        // Header length must be 6
        assert(birdMidi[4] == 0 && birdMidi[5] == 0 && birdMidi[6] == 0 && birdMidi[7] == 6);
        // Format 1
        assert(birdMidi[8] == 0 && birdMidi[9] == 1);
        // Number of tracks >= 1
        uint16_t numTracks = (static_cast<uint16_t>(birdMidi[10]) << 8) | birdMidi[11];
        assert(numTracks == 5);
        // Division = 72
        uint16_t division = (static_cast<uint16_t>(birdMidi[12]) << 8) | birdMidi[13];
        assert(division == 72);

        // 4. Generate SMF Format 1 MIDI for Opening Voyage
        auto voyageMidi = gsound.createStandardMidi(Colonize::MusicId::OpeningVoyage);
        assert(voyageMidi.size() > 300);
        assert(std::memcmp(&voyageMidi[0], "MThd", 4) == 0);

        // 5. Test exportMidi
        std::string testPath = "build/test_bird_song.mid";
        bool exported = gsound.exportMidi(Colonize::MusicId::BirdSong, testPath);
        assert(exported);
        assert(std::filesystem::exists(testPath));
        assert(std::filesystem::file_size(testPath) == birdMidi.size());
        std::filesystem::remove(testPath);

        // 6. Test getTrackVisualInfo
        auto birdVisual = gsound.getTrackVisualInfo(Colonize::MusicId::BirdSong);
        assert(birdVisual.voiceCount == 5);
        assert(birdVisual.totalTicks > 0);
        assert(!birdVisual.notes.empty());
        assert(birdVisual.tempoBpm > 0);

        auto voyageVisual = gsound.getTrackVisualInfo(Colonize::MusicId::OpeningVoyage);
        assert(voyageVisual.voiceCount == 8);
        assert(voyageVisual.totalTicks > 0);
        assert(!voyageVisual.notes.empty());

        // 7. Test SoundManager::loadGsound
        Viceroy::SoundManager sm;
        assert(sm.loadGsound(ViceroyTest::getAssetPath("GSOUND.COL")));
        assert(sm.getGsound().getTrackCount() >= 35);
    }
}

TEST(test_dialog_hotkey_hinting_color) {
    Viceroy::DialogColors colors;
    // Default hotkey font highlight must be BrownHighlight (index 128: 121, 72, 52)
    assert(colors.hotkeyHighlight.r == 121);
    assert(colors.hotkeyHighlight.g == 72);
    assert(colors.hotkeyHighlight.b == 52);

    // Initialized from palette, hotkeyHighlight must be BrownHighlight
    Viceroy::DialogRenderer renderer(nullptr, 640, 480);
    std::vector<uint8_t> rawPal(768, 0);
    rawPal[Viceroy::PaletteIndex::BrownHighlight * 3] = 30;
    rawPal[Viceroy::PaletteIndex::BrownHighlight * 3 + 1] = 18;
    rawPal[Viceroy::PaletteIndex::BrownHighlight * 3 + 2] = 13;
    rawPal[Viceroy::PaletteIndex::GoldEmphasis * 3] = 51;
    rawPal[Viceroy::PaletteIndex::GoldEmphasis * 3 + 1] = 37;
    rawPal[Viceroy::PaletteIndex::GoldEmphasis * 3 + 2] = 13;
    auto pal = std::make_shared<Colonize::Palette>(rawPal);
    renderer.setPalette(pal);

    const auto& updatedColors = renderer.getColors();
    assert(updatedColors.hotkeyHighlight.r == 121);
    assert(updatedColors.hotkeyHighlight.g == 72);
    assert(updatedColors.hotkeyHighlight.b == 52);
    // Default checkbox colors must be Gold (Index 80)
    assert(colors.checkbox.r == 206);
    assert(colors.checkbox.g == 149);
    assert(colors.checkbox.b == 52);
    assert(colors.checkboxFill.r == 206);
    assert(colors.checkboxFill.g == 149);
    assert(colors.checkboxFill.b == 52);

    assert(updatedColors.checkbox.r == 206);
    assert(updatedColors.checkbox.g == 149);
    assert(updatedColors.checkbox.b == 52);
    assert(updatedColors.checkboxFill.r == 206);
    assert(updatedColors.checkboxFill.g == 149);
    assert(updatedColors.checkboxFill.b == 52);
}

TEST(test_gsound_subroutine_call_and_return) {
    // Construct a synthetic GSOUND image with a subroutine call and return
    // Buffer size needs to cover voices up to 0x3ec5 + DS_BASE_OFFSET (0x3420)
    std::vector<uint8_t> gsoundData(0x8000, 0xfd); // fill with 0xfd (End of Track)

    const size_t dsBase = 0x3420;
    const size_t voice0 = dsBase + 0x3c64;
    const size_t subOffset = 0x3e00;
    const size_t subAbs = dsBase + subOffset;

    // Main voice 0 sequence:
    // 1. Note 60 (pitch 0x3c, duration 0x10)
    // 2. Call Subroutine at 0x3e00 (0xfa, 0x00, 0x3e)
    // 3. Note 62 (pitch 0x3e, duration 0x10) - must be decoded after 0xf9 return!
    // 4. End of Track (0xfd)
    gsoundData[voice0 + 0] = 0x3c;
    gsoundData[voice0 + 1] = 0x10;
    gsoundData[voice0 + 2] = 0xfa;
    gsoundData[voice0 + 3] = static_cast<uint8_t>(subOffset & 0xff);
    gsoundData[voice0 + 4] = static_cast<uint8_t>((subOffset >> 8) & 0xff);
    gsoundData[voice0 + 5] = 0x3e;
    gsoundData[voice0 + 6] = 0x10;
    gsoundData[voice0 + 7] = 0xfd;

    // Subroutine sequence:
    // 1. Note 64 (pitch 0x40, duration 0x10)
    // 2. Return from Subroutine (0xf9)
    gsoundData[subAbs + 0] = 0x40;
    gsoundData[subAbs + 1] = 0x10;
    gsoundData[subAbs + 2] = 0xf9;

    std::string streamData(reinterpret_cast<char*>(gsoundData.data()), gsoundData.size());
    std::istringstream stream(streamData);
    Colonize::Gsound gsound(stream);
    assert(gsound.isLoaded());

    auto midi = gsound.createStandardMidi(Colonize::MusicId::BirdSong);
    assert(!midi.empty());

    // Verify all 3 notes (60, 64, 62) are present in the MIDI stream
    bool foundNote60 = false;
    bool foundNote64 = false;
    bool foundNote62 = false;

    for (size_t i = 0; i + 2 < midi.size(); ++i) {
        if ((midi[i] & 0xf0) == 0x90) { // Note On on any channel
            if (midi[i + 1] == 60) foundNote60 = true;
            if (midi[i + 1] == 64) foundNote64 = true;
            if (midi[i + 1] == 62) foundNote62 = true;
        }
    }

    assert(foundNote60 && "Initial note 60 before subroutine call must be present");
    assert(foundNote64 && "Subroutine note 64 must be present");
    assert(foundNote62 && "Note 62 after subroutine return must be present");
}

TEST(test_gsound_chord_and_loop_decoding) {
    // Construct synthetic GSOUND image with chord 0xed, transposition 0xee, and loop 0xff
    std::vector<uint8_t> gsoundData(0x8000, 0x00);

    const size_t dsBase = 0x3420;
    const size_t voice0 = dsBase + 0x3c64;

    size_t pos = voice0;
    // 1. Transposition +2 (0xee, 0x02)
    gsoundData[pos++] = 0xee;
    gsoundData[pos++] = 0x02;

    // 2. Loop start (0xff, 0x00)
    gsoundData[pos++] = 0xff;
    gsoundData[pos++] = 0x00;

    // 3. Chord with 3 notes: pitches 60, 64, 67 (C major triad) with duration 16
    // Opcode 0xed, count 3, pitches 60, 64, 67, duration 16
    gsoundData[pos++] = 0xed;
    gsoundData[pos++] = 0x03;
    gsoundData[pos++] = 60;
    gsoundData[pos++] = 64;
    gsoundData[pos++] = 67;
    gsoundData[pos++] = 16;

    // 4. Loop repeat 2 times (0xff, 0x02) -> total 3 iterations
    gsoundData[pos++] = 0xff;
    gsoundData[pos++] = 0x02;

    // 5. Voice stop (0x00, 0x00)
    gsoundData[pos++] = 0x00;
    gsoundData[pos++] = 0x00;

    std::string streamData(reinterpret_cast<char*>(gsoundData.data()), gsoundData.size());
    std::istringstream stream(streamData);
    Colonize::Gsound gsound(stream);
    assert(gsound.isLoaded());

    auto midi = gsound.createStandardMidi(Colonize::MusicId::BirdSong);
    assert(!midi.empty());

    // Verify transposed chord pitches (62, 66, 69) are each present exactly 3 times
    int count62 = 0;
    int count66 = 0;
    int count69 = 0;
    int count60 = 0;

    for (size_t i = 0; i + 2 < midi.size(); ++i) {
        if ((midi[i] & 0xf0) == 0x90) { // Note On on any channel
            if (midi[i + 1] == 60) count60++;
            if (midi[i + 1] == 62) count62++;
            if (midi[i + 1] == 66) count66++;
            if (midi[i + 1] == 69) count69++;
        }
    }

    assert(count60 == 0 && "Untransposed pitch 60 must not appear when transposition +2 is active");
    assert(count62 == 3 && "Transposed root pitch 62 must appear 3 times across 3 loop iterations");
    assert(count66 == 3 && "Transposed third pitch 66 must appear 3 times across 3 loop iterations");
    assert(count69 == 3 && "Transposed fifth pitch 69 must appear 3 times across 3 loop iterations");
}

TEST(test_gsound_all_game_tracks_decoding) {
    if (!std::filesystem::exists(ViceroyTest::getAssetPath("GSOUND.COL"))) {
        return;
    }

    Colonize::Gsound gsound(ViceroyTest::getAssetPath("GSOUND.COL"));
    assert(gsound.isLoaded());

    const auto& tracks = gsound.getTracks();
    assert(tracks.size() >= 35);

    for (const auto& track : tracks) {
        auto midi = gsound.createStandardMidi(track.id);
        assert(!midi.empty());
        assert(midi.size() >= 14);

        // Header chunk "MThd"
        assert(std::memcmp(&midi[0], "MThd", 4) == 0);
        // Header length 6
        assert(midi[4] == 0 && midi[5] == 0 && midi[6] == 0 && midi[7] == 6);
        // Format 1
        assert(midi[8] == 0 && midi[9] == 1);
        // Track count
        uint16_t numTracks = (static_cast<uint16_t>(midi[10]) << 8) | midi[11];
        assert(numTracks == track.voiceOffsets.size());
        // Division 72
        uint16_t division = (static_cast<uint16_t>(midi[12]) << 8) | midi[13];
        assert(division == 72);
    }
}

TEST(test_gsound_drum_channel_mapping_and_tempo) {
    if (!std::filesystem::exists(ViceroyTest::getAssetPath("GSOUND.COL"))) {
        return;
    }

    Colonize::Gsound gsound(ViceroyTest::getAssetPath("GSOUND.COL"));
    assert(gsound.isLoaded());

    // 1. Verify ToArms track info has voice 4 assigned to channel 9 (GM Drums)
    const auto* toArmsInfo = gsound.getTrackInfo(Colonize::MusicId::ToArms);
    assert(toArmsInfo != nullptr);
    assert(toArmsInfo->voices.size() == 5);
    assert(toArmsInfo->voices[4].channel == 9 && "ToArms voice 4 must be mapped to channel 9");

    // 2. Verify generated MIDI contains Channel 9 (0x99) drum notes
    auto midi = gsound.createStandardMidi(Colonize::MusicId::ToArms);
    assert(!midi.empty());

    bool foundAcousticSnare = false; // Pitch 38
    bool foundElectricSnare = false; // Pitch 40
    bool foundErraticSlowTempo = false; // Tempo < 30 BPM from old opcode 0xf1 bug
    bool foundInitialTempoMeta = false;

    for (size_t i = 0; i + 2 < midi.size(); ++i) {
        // Channel 9 Note On (0x99)
        if (midi[i] == 0x99) {
            uint8_t pitch = midi[i + 1];
            if (pitch == 38) foundAcousticSnare = true;
            if (pitch == 40) foundElectricSnare = true;
        }

        // Set Tempo Meta Event: FF 51 03 tt tt tt
        if (midi[i] == 0xff && midi[i + 1] == 0x51 && midi[i + 2] == 0x03 && i + 5 < midi.size()) {
            foundInitialTempoMeta = true;
            uint32_t uspqn = (static_cast<uint32_t>(midi[i + 3]) << 16) |
                             (static_cast<uint32_t>(midi[i + 4]) << 8) |
                             static_cast<uint32_t>(midi[i + 5]);
            uint32_t bpm = 60000000 / uspqn;
            if (bpm < 30) {
                foundErraticSlowTempo = true;
            }
        }
    }

    assert(foundAcousticSnare && "ToArms must contain Acoustic Snare (pitch 38) on channel 9");
    assert(foundElectricSnare && "ToArms must contain Electric Snare (pitch 40) on channel 9");
    assert(foundInitialTempoMeta && "ToArms must contain initial SMF tempo meta event");
    assert(!foundErraticSlowTempo && "ToArms must not contain erratic slow tempo changes from opcode 0xf1");

    auto visualInfo = gsound.getTrackVisualInfo(Colonize::MusicId::ToArms);
    assert(visualInfo.tempoBpm == 51 && "Nominal BPM must be 51 corresponding to 60.88 Hz PIT tick rate");
}

TEST(test_file_extension_handling) {
    // Tests behavior of std::filesystem::path::extension() vs old .find_last_of('.') bug
    std::string pathWithExt = ViceroyTest::getAssetPath("COLONY00.SAV");
    std::string pathNoExt = "COLONY00";
    std::string pathDotInDir = "my.dir/savegame";
    std::string pathHidden = ".hiddenfile";

    assert(std::filesystem::path(pathWithExt).extension().string() == ".SAV");
    assert(std::filesystem::path(pathNoExt).extension().string() == "");
    assert(std::filesystem::path(pathDotInDir).extension().string() == "");
    assert(std::filesystem::path(pathHidden).extension().string() == "");
}

TEST(test_font_cached_glyphs) {
    std::string fontPath = ViceroyTest::getAssetPath("FONTTINY.FF");
    if (std::filesystem::exists(fontPath)) {
        std::ifstream file(fontPath, std::ios::binary);
        assert(file.is_open());
        Colonize::MadsPack pack(file);
        Colonize::Font font(pack);

        // Verify glyph reference stability (no heap allocation on repeated queries)
        const auto& glyph1 = font.getCharacterPixels('A');
        const auto& glyph2 = font.getCharacterPixels('A');
        assert(!glyph1.empty());
        assert(&glyph1 == &glyph2 && "Consecutive getCharacterPixels calls must return the identical cached reference");

        // Verify out of range / empty character returns empty reference
        const auto& emptyGlyph = font.getCharacterPixels(0);
        assert(emptyGlyph.empty());

        // Verify renderText succeeds
        Colonize::TextRenderOptions opts;
        auto rendered = font.renderText("Hello World", opts);
        assert(rendered.width > 0 && rendered.height > 0);
        assert(!rendered.pixels.empty());
    }
}

TEST(test_text_cache_transparent_lookup) {
    Viceroy::TextCache cache;
    assert(cache.size() == 0);

    SDL_Color white{255, 255, 255, 255};
    Viceroy::CachedTextEntry entry;
    entry.width = 120;
    entry.height = 16;
    entry.texture = nullptr;

    cache.store("Gold: 500", white, Viceroy::FontType::Normal, 1.0f, 1.0f, std::move(entry));
    assert(cache.size() == 1);

    // Look up via std::string
    std::string strKey = "Gold: 500";
    const auto* hit1 = cache.find(strKey, white, Viceroy::FontType::Normal, 1.0f, 1.0f);
    assert(hit1 != nullptr);
    assert(hit1->width == 120 && hit1->height == 16);

    // Look up via std::string_view literal (zero heap allocation)
    const auto* hit2 = cache.find("Gold: 500", white, Viceroy::FontType::Normal, 1.0f, 1.0f);
    assert(hit2 == hit1);

    // Look up via string_view substring
    std::string composite = "Gold: 500 extra stuff";
    std::string_view subView(composite.data(), 9);
    const auto* hit3 = cache.find(subView, white, Viceroy::FontType::Normal, 1.0f, 1.0f);
    assert(hit3 == hit1);

    // Cache miss with different text
    assert(cache.find("Silver: 500", white, Viceroy::FontType::Normal, 1.0f, 1.0f) == nullptr);

    // Cache miss with different scale
    assert(cache.find("Gold: 500", white, Viceroy::FontType::Normal, 2.0f, 1.0f) == nullptr);

    // Clear
    cache.clear();
    assert(cache.size() == 0);
    assert(cache.find("Gold: 500", white, Viceroy::FontType::Normal, 1.0f, 1.0f) == nullptr);
}

TEST(test_indexed_pixels_lut_and_transparency) {
    // 256 colors palette
    std::vector<uint8_t> rawPal(768, 0);
    // Color 10: VGA 6-bit: 25, 37, 50 -> 100, 149, 202
    rawPal[10 * 3 + 0] = 25;
    rawPal[10 * 3 + 1] = 37;
    rawPal[10 * 3 + 2] = 50;

    // Color 20 & Color 255: VGA 6-bit: 51, 51, 51 -> 206, 206, 206 (transparent gray)
    rawPal[20 * 3 + 0] = 51;
    rawPal[20 * 3 + 1] = 51;
    rawPal[20 * 3 + 2] = 51;
    rawPal[255 * 3 + 0] = 51;
    rawPal[255 * 3 + 1] = 51;
    rawPal[255 * 3 + 2] = 51;

    Colonize::Palette palette(rawPal);

    // 2x2 indexed pixels:
    // [0,0] = 10 (Color 10)
    // [1,0] = 0  (Transparent index 0)
    // [0,1] = 20 (Transparent gray RGB 206,206,206)
    // [1,1] = 255 (Transparent index 255 with transparentGray=true)
    std::vector<uint8_t> pixels = { 10, 0, 20, 255 };

    SDL_Surface* surface = SDLUtil::createSurfaceFromIndexedPixels(
        pixels, 2, 2, palette, 0, true, true
    );
    assert(surface != nullptr);
    assert(surface->w == 2 && surface->h == 2);

    uint32_t* row0 = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(surface->pixels) + 0 * surface->pitch);
    uint32_t* row1 = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(surface->pixels) + 1 * surface->pitch);

    // Pixel [0,0] must be opaque color 10
    auto c10 = palette.getColor(10);
    uint32_t expectedC10 = static_cast<uint32_t>(c10.r) |
                          (static_cast<uint32_t>(c10.g) << 8) |
                          (static_cast<uint32_t>(c10.b) << 16) |
                          (0xFFu << 24);
    assert(row0[0] == expectedC10);

    // Pixel [1,0] (index 0) must be transparent (0)
    assert(row0[1] == 0);

    // Pixel [0,1] (index 20 with transparent gray) must be transparent (0)
    assert(row1[0] == 0);

    // Pixel [1,1] (index 255 with transparent gray) must be transparent (0)
    assert(row1[1] == 0);

    SDL_FreeSurface(surface);
}

class MockTestScreen : public Viceroy::Screen {
public:
    Viceroy::ScreenResult handleEvent(const SDL_Event&) override {
        return Viceroy::ScreenResult::Continue;
    }
};

TEST(test_render_utils_and_screen_draw_delegation) {
    // 1. Coordinate scaling helpers
    SDL_Rect origRect{10, 20, 30, 40};
    SDL_Rect scaledR = Viceroy::scaleRect(origRect, 2.0f, 3.0f);
    assert(scaledR.x == 20 && scaledR.y == 60 && scaledR.w == 60 && scaledR.h == 120);

    SDL_Point scaledP = Viceroy::scalePoint(15, 25, 2.0f, 4.0f);
    assert(scaledP.x == 30 && scaledP.y == 100);

    // 2. Error handling on null/invalid inputs
    SDL_Color red{255, 0, 0, 255};
    assert(!Viceroy::drawFilledRect(nullptr, red, 0, 0, 10, 10));
    assert(!Viceroy::drawFilledRect(nullptr, red, origRect));
    assert(!Viceroy::drawStrokedRect(nullptr, red, 1, 0, 0, 10, 10));
    assert(!Viceroy::drawStrokedRect(nullptr, red, 1, origRect));
    assert(!Viceroy::fillTiledTexture(nullptr, nullptr, origRect));
    assert(!Viceroy::fillTiledRect(nullptr, nullptr, origRect));
    assert(!Viceroy::fillTiledRect(nullptr, nullptr, origRect, "WOODTILE.SS", 0, 1.0f, 1.0f, false));
    assert(!Viceroy::drawSprite(nullptr, nullptr, "TEST.SS", 0, 0, 0));
    assert(!Viceroy::drawSpriteScaled(nullptr, nullptr, "TEST.SS", 0, 0, 0, 10, 10));
    assert(!Viceroy::drawSpriteShadow(nullptr, nullptr, "TEST.SS", 0, 0, 0, 2));

    // 3. Drawing on software SDL_Renderer
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, 64, 64, 32, SDL_PIXELFORMAT_RGBA32);
    assert(surface != nullptr);
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);
    assert(renderer != nullptr);

    // Clear to black
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);

    // Test drawFilledRect
    bool filledOk = Viceroy::drawFilledRect(renderer, red, 10, 10, 20, 20);
    assert(filledOk);

    // Test drawStrokedRect (green border, stroke 2)
    SDL_Color green{0, 255, 0, 255};
    bool strokedOk = Viceroy::drawStrokedRect(renderer, green, 2, 40, 40, 20, 20);
    assert(strokedOk);

    // 4. Test Screen delegator convenience functions
    MockTestScreen mockScreen;
    mockScreen.setRenderer(renderer);

    SDL_Rect mockRect = mockScreen.scaleRect(SDL_Rect{5, 5, 10, 10});
    assert(mockRect.w > 0 && mockRect.h > 0);

    SDL_Color blue{0, 0, 255, 255};
    mockScreen.drawFilledRect(SDL_Rect{0, 0, 5, 5}, blue, false);
    mockScreen.drawStrokedRect(SDL_Rect{0, 20, 8, 8}, green, 1, false);

    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(surface);
}

TEST(test_game_menu_lifecycle_and_dynamic_scaling) {
    MockTestScreen mockScreen;
    Viceroy::GameMenu menu(mockScreen);
    assert(&menu.getScreen() == &mockScreen);

    // Parse simple menu text
    std::string menuData =
        "@GAME\n"
        "~Game\n"
        " $Game Options\n"
        " $Exit to DOS\n"
        "@VIEW\n"
        "~View\n"
        " $Zoom In   Z\n"
        "@END\n";

    Colonize::TextParser parser;
    Colonize::TextFile tf = parser.parse(menuData);
    menu.initialize(tf);

    assert(!menu.isOpen());

    // Software renderer at 320x200 (scale 1.0, 1.0)
    SDL_Surface* surface1 = SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
    assert(surface1 != nullptr);
    SDL_Renderer* renderer1 = SDL_CreateSoftwareRenderer(surface1);
    assert(renderer1 != nullptr);
    mockScreen.setRenderer(renderer1);

    assert(mockScreen.getScaleX() == 1.0f);
    assert(mockScreen.getScaleY() == 1.0f);

    // Plain 'g' without Alt does not intercept unit GoTo shortcut when menu is closed
    SDL_Event plainG{};
    plainG.type = SDL_KEYDOWN;
    plainG.key.keysym.sym = SDLK_g;
    assert(!menu.handleEvent(plainG).consumed);
    assert(!menu.isOpen());

    // Hotkey 'Alt+g' opens the GAME section
    SDL_Event keyEvent{};
    keyEvent.type = SDL_KEYDOWN;
    keyEvent.key.keysym.sym = SDLK_g;
    keyEvent.key.keysym.mod = KMOD_ALT;
    auto res = menu.handleEvent(keyEvent);
    assert(res.consumed);
    assert(menu.isOpen());

    // Render at scale 1.0
    menu.render(renderer1);

    // Now test dynamic scaling on the fly!
    // Change screen renderer to 640x400 (scale 2.0, 2.0)
    SDL_Surface* surface2 = SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA32);
    assert(surface2 != nullptr);
    SDL_Renderer* renderer2 = SDL_CreateSoftwareRenderer(surface2);
    assert(renderer2 != nullptr);
    mockScreen.setRenderer(renderer2);

    assert(mockScreen.getScaleX() == 2.0f);
    assert(mockScreen.getScaleY() == 2.0f);

    // Menu dynamically adapts to the new scale on the fly without re-initialization!
    menu.render(renderer2);

    // Escape closes menu
    SDL_Event escEvent{};
    escEvent.type = SDL_KEYDOWN;
    escEvent.key.keysym.sym = SDLK_ESCAPE;
    auto escRes = menu.handleEvent(escEvent);
    assert(escRes.consumed);
    assert(!menu.isOpen());

    SDL_DestroyRenderer(renderer1);
    SDL_FreeSurface(surface1);
    SDL_DestroyRenderer(renderer2);
    SDL_FreeSurface(surface2);
}

TEST(test_widget_hierarchy_and_dynamic_parent_binding) {
    MockTestScreen mockScreen;
    Viceroy::MapViewportWidget viewport(mockScreen);
    Viceroy::SidePanelWidget sidePanel(mockScreen, viewport);
    Viceroy::GameState gameState;
    viewport.bindGameState(gameState);
    sidePanel.bindGameState(gameState);

    assert(&viewport.getScreen() == &mockScreen);
    assert(&sidePanel.getScreen() == &mockScreen);
    assert(&sidePanel.getViewport() == &viewport);
    assert(&sidePanel.getMiniMap().getScreen() == &mockScreen);
    assert(&sidePanel.getMiniMap().getViewport() == &viewport);

    // 1. Dynamic scaling test on the fly: 320x200 (scale 1.0)
    SDL_Surface* surface1 = SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
    assert(surface1 != nullptr);
    SDL_Renderer* renderer1 = SDL_CreateSoftwareRenderer(surface1);
    assert(renderer1 != nullptr);
    mockScreen.setRenderer(renderer1);

    assert(mockScreen.getScaleX() == 1.0f);
    assert(mockScreen.getScaleY() == 1.0f);

    // Event handling without passing scale/viewport
    SDL_Event clickOutside{};
    clickOutside.type = SDL_MOUSEBUTTONDOWN;
    clickOutside.button.button = SDL_BUTTON_LEFT;
    clickOutside.button.x = 10;
    clickOutside.button.y = 10;
    bool handled = sidePanel.handleEvent(clickOutside);
    assert(!handled);

    // 2. 640x400 (scale 2.0) - dynamic on the fly
    SDL_Surface* surface2 = SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA32);
    assert(surface2 != nullptr);
    SDL_Renderer* renderer2 = SDL_CreateSoftwareRenderer(surface2);
    assert(renderer2 != nullptr);
    mockScreen.setRenderer(renderer2);

    assert(mockScreen.getScaleX() == 2.0f);
    assert(mockScreen.getScaleY() == 2.0f);

    // Mini-map click inside bounds at 2x:
    // Virtual X=252..308, Y=9..48 -> Screen X=504..616, Y=18..96
    SDL_Event clickMiniMap{};
    clickMiniMap.type = SDL_MOUSEBUTTONDOWN;
    clickMiniMap.button.button = SDL_BUTTON_LEFT;
    clickMiniMap.button.x = 510;
    clickMiniMap.button.y = 25;
    bool miniMapHandled = sidePanel.handleEvent(clickMiniMap);
    assert(miniMapHandled);

    SDL_DestroyRenderer(renderer1);
    SDL_FreeSurface(surface1);
    SDL_DestroyRenderer(renderer2);
    SDL_FreeSurface(surface2);
}

TEST(test_advisor_sprite_headers) {
    // 1. Verify exact layout metadata loaded from asset headers (data-driven)
    {
        Colonize::MadsPack pack0(ViceroyTest::getAssetPath("MSS0.SS").c_str());
        Colonize::SpriteSheet sheet0(pack0);
        assert(sheet0.getAlignment() == 0); // Naval: Left
        assert(sheet0.getOverlapY() == 20);
        assert(sheet0.getOverlapX() == 71);

        Colonize::MadsPack pack1(ViceroyTest::getAssetPath("MSS1.SS").c_str());
        Colonize::SpriteSheet sheet1(pack1);
        assert(sheet1.getAlignment() == 2); // Military: Right
        assert(sheet1.getOverlapY() == 62);
        assert(sheet1.getOverlapX() == 55);

        Colonize::MadsPack pack2(ViceroyTest::getAssetPath("MSS2.SS").c_str());
        Colonize::SpriteSheet sheet2(pack2);
        assert(sheet2.getAlignment() == 1); // Foreign: Center
        assert(sheet2.getOverlapY() == 6);
        assert(sheet2.getOverlapX() == 0);

        Colonize::MadsPack pack3(ViceroyTest::getAssetPath("MSS3.SS").c_str());
        Colonize::SpriteSheet sheet3(pack3);
        assert(sheet3.getAlignment() == 1); // Exploration: Center
        assert(sheet3.getOverlapY() == 8);
        assert(sheet3.getOverlapX() == 0);

        Colonize::MadsPack pack4(ViceroyTest::getAssetPath("MSS4.SS").c_str());
        Colonize::SpriteSheet sheet4(pack4);
        assert(sheet4.getAlignment() == 1); // Religious: Center
        assert(sheet4.getOverlapY() == 7);
        assert(sheet4.getOverlapX() == 0);

        Colonize::MadsPack pack5(ViceroyTest::getAssetPath("MSS5.SS").c_str());
        Colonize::SpriteSheet sheet5(pack5);
        assert(sheet5.getAlignment() == 1); // Colony: Center
        assert(sheet5.getOverlapY() == 6);
        assert(sheet5.getOverlapX() == 0);

        // Mayors
        Colonize::MadsPack myr0(ViceroyTest::getAssetPath("MYR0.SS").c_str());
        Colonize::SpriteSheet smyr0(myr0);
        assert(smyr0.getAlignment() == 2); // English Mayor: Right
        assert(smyr0.getOverlapY() == 36);
        assert(smyr0.getOverlapX() == 87);

        Colonize::MadsPack myr1(ViceroyTest::getAssetPath("MYR1.SS").c_str());
        Colonize::SpriteSheet smyr1(myr1);
        assert(smyr1.getAlignment() == 1); // French Mayor: Center
        assert(smyr1.getOverlapY() == 7);
        assert(smyr1.getOverlapX() == 0);
    }
}

TEST(test_dialog_layout_positioning) {
    if (SDL_Init(SDL_INIT_VIDEO) == 0) {
        SDL_Window* testWin = SDL_CreateWindow("Test", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 640, 400, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
        if (testWin) {
            int winW = 0, winH = 0;
            SDL_GetWindowSize(testWin, &winW, &winH);
            SDL_Renderer* testRend = SDL_CreateRenderer(testWin, -1, SDL_RENDERER_ACCELERATED);
            if (testRend) {
                int rendW = 0, rendH = 0;
                SDL_GetRendererOutputSize(testRend, &rendW, &rendH);
                std::cout << "\n>>> REAL SDL WINDOW: winSize=(" << winW << "x" << winH << ") rendererOutputSize=(" << rendW << "x" << rendH << ") <<<\n";
                SDL_DestroyRenderer(testRend);
            }
            SDL_DestroyWindow(testWin);
        }
    }
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA32);
    assert(surface != nullptr);
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);
    assert(renderer != nullptr);

    auto fontManager = std::make_shared<Viceroy::FontManager>();
    fontManager->setAssetsPath(ViceroyTest::getAssetsDirString());
    fontManager->loadDefaultPalette();
    fontManager->loadStandardFonts();

    Viceroy::AssetManager assetManager;
    assetManager.initialize(renderer, ViceroyTest::getAssetsDirString());
    assetManager.setDefaultPalette(fontManager->getPalette());

    Viceroy::DialogRenderer dialogRenderer(renderer, 640, 400);
    dialogRenderer.setFontManager(fontManager);
    dialogRenderer.setPalette(fontManager->getPalette());
    dialogRenderer.setAssetManager(&assetManager);

    Colonize::TextParser parser;
    auto gameText = parser.parseFile(ViceroyTest::getAssetPath("GAME.TXT"));
    Viceroy::DialogManager dialogManager;
    dialogManager.loadFromTextFile(gameText);

    // 1. Check LOADGAME dialog
    std::vector<Viceroy::SaveSlotInfo> slots;
    for (int i = 0; i < 5; ++i) {
        Viceroy::SaveSlotInfo info;
        info.slotNumber = i;
        info.optionText = "Slot " + std::to_string(i);
        slots.push_back(info);
    }
    auto loadDialog = Viceroy::createLoadGameDialog(dialogManager, slots);
    assert(loadDialog != nullptr);
    assert(loadDialog->getWidth().value_or(0) == 190);
    assert(!loadDialog->getX().has_value());
    assert(!loadDialog->getY().has_value());

    const auto* normalFont = fontManager->getNormalFont();
    const auto* tinyFont = fontManager->getTinyFont();
    assert(normalFont && tinyFont);

    auto loadLayout = dialogRenderer.calculateDialogLayout(*loadDialog, *tinyFont);
    // Vertically centered in 400px screen (and within wood plaque)
    int expectedLoadY = (400 - loadLayout.dialogHeight) / 2;
    assert(std::abs(loadLayout.dialogY - expectedLoadY) <= 1);
    // Horizontally centered
    int expectedLoadX = (640 - loadLayout.dialogWidth) / 2;
    assert(std::abs(loadLayout.dialogX - expectedLoadX) <= 1);

    // 2. Check LOSTCITY1 with centered portrait (MSS3.SS)
    auto lostCityDialog = dialogManager.createDialog("LOSTCITY1");
    assert(lostCityDialog != nullptr);
    lostCityDialog->setPortraitAsset("MSS3.SS");

    auto rumorLayout = dialogRenderer.calculateDialogLayout(*lostCityDialog, *normalFont);
    assert(rumorLayout.hasPortrait);
    // Combined (portrait + dialog) height is centered vertically
    int rumorTotalH = (rumorLayout.dialogY + rumorLayout.dialogHeight) - rumorLayout.portraitY;
    assert(std::abs(rumorLayout.portraitY - (400 - rumorTotalH) / 2) <= 2);
    // Portrait is above dialog
    assert(rumorLayout.portraitY < rumorLayout.dialogY);
    // Portrait overlaps dialog by overlapY (8 unscaled -> 16 scaled)
    assert(rumorLayout.portraitY + rumorLayout.portraitHeight - rumorLayout.dialogY == 16);
    int rumorDialogCenter = rumorLayout.dialogX + rumorLayout.dialogWidth / 2;
    int rumorPortraitCenter = rumorLayout.portraitX + rumorLayout.portraitWidth / 2;
    assert(std::abs(rumorDialogCenter - rumorPortraitCenter) <= 2);

    // 3. Check Naval Advisor MSS0.SS (left-aligned: 75 - 71 = 4 unscaled px -> 8 scaled left of dialog)
    auto navalDialog = dialogManager.createDialog("LOSTCITY1");
    assert(navalDialog != nullptr);
    navalDialog->setPortraitAsset("MSS0.SS");
    auto navalLayout = dialogRenderer.calculateDialogLayout(*navalDialog, *normalFont);
    assert(navalLayout.hasPortrait);
    assert(navalLayout.dialogX - navalLayout.portraitX == 8);
    assert(navalLayout.portraitY + navalLayout.portraitHeight - navalLayout.dialogY == 40);

    // 4. Check Right-aligned Advisor MSS1.SS (overlapX=55 -> 110 scaled, overlapY=62 -> 124 scaled)
    auto rightAdvisorDialog = dialogManager.createDialog("LOSTCITY1");
    assert(rightAdvisorDialog != nullptr);
    rightAdvisorDialog->setPortraitAsset("MSS1.SS");
    auto rightLayout = dialogRenderer.calculateDialogLayout(*rightAdvisorDialog, *normalFont);
    assert(rightLayout.hasPortrait);
    assert(rightLayout.portraitX == rightLayout.dialogX + rightLayout.dialogWidth - 110);
    assert(rightLayout.portraitY + rightLayout.portraitHeight - rightLayout.dialogY == 124);

    // 4. Check paragraph reflow wrapping on Recruit dialog
    Viceroy::DialogSpec recruitSpec;
    recruitSpec.name = "RECRUIT";
    recruitSpec.width = 190;
    recruitSpec.portraitAsset = "MSS2.SS";
    recruitSpec.lines = {
        "The following individuals will",
        "accompany us to the New World if we will",
        "pay their passage (620 gold).  Whom",
        "shall we recruit?"
    };
    Viceroy::Dialog recruitDialog(recruitSpec);
    auto recruitWrapped = dialogRenderer.wrapFormattedLines(recruitDialog.getProcessedLines(), 190, *normalFont);
    assert(recruitWrapped.size() == 4);
    std::string line0Text;
    for (const auto& s : recruitWrapped[0].spans) line0Text += s.text;
    assert(line0Text == "The following individuals will accompany");

    std::string line1Text;
    for (const auto& s : recruitWrapped[1].spans) line1Text += s.text;
    assert(line1Text == "us to the New World if we will pay their");

    std::string line2Text;
    for (const auto& s : recruitWrapped[2].spans) line2Text += s.text;
    assert(line2Text.find("passage (620 gold).") != std::string::npos);
    assert(line2Text.find("Whom shall we") != std::string::npos);

    std::string line3Text;
    for (const auto& s : recruitWrapped[3].spans) line3Text += s.text;
    assert(line3Text == "recruit?");

    // 4b. Check @PEACEMANLY formatting ("own peril." punctuation spacing),
    // long option width expansion, and MYR0.SS portrait horizontal clamping
    auto peaceDlg = dialogManager.createDialog("PEACEMANLY");
    assert(peaceDlg != nullptr);
    peaceDlg->setPortraitAsset("MYR0.SS");
    peaceDlg->setPlaceholder("%STRING0", "Spanish");
    peaceDlg->setPlaceholder("%STRING1", "English");
    peaceDlg->setPlaceholder("%STRING2", "English");

    auto peaceLayout = dialogRenderer.calculateDialogLayout(*peaceDlg, *normalFont);
    assert(peaceLayout.hasPortrait);
    assert(peaceLayout.contentOrigWidth >= 264);
    assert(peaceLayout.dialogWidth <= 316 * 2);
    assert(peaceLayout.dialogX >= 4 && peaceLayout.dialogX + peaceLayout.dialogWidth <= 636);
    assert(peaceLayout.portraitX >= 4 && peaceLayout.portraitX + peaceLayout.portraitWidth <= 636);

    int withdrawOptWidth = 0;
    for (const auto& opt : peaceDlg->getOptions()) {
        if (opt.text.find("withdraw") != std::string::npos) {
            withdrawOptWidth = normalFont->measureTextWidth(opt.text);
        }
    }
    assert(withdrawOptWidth > 220);
    assert(withdrawOptWidth * 2 <= peaceLayout.menuWidth);

    auto peaceWrapped = dialogRenderer.wrapFormattedLines(
        peaceDlg->getProcessedLines(), peaceLayout.contentOrigWidth, *normalFont);
    std::string peaceJoined;
    for (const auto& line : peaceWrapped) {
        if (!peaceJoined.empty()) peaceJoined += "\n";
        for (const auto& span : line.spans) peaceJoined += span.text;
    }
    assert(peaceJoined.find("own peril.") != std::string::npos);
    assert(peaceJoined.find("peril .") == std::string::npos);

    auto oldPeaceDlg = dialogManager.createDialog("OLDPEACEMANLY");
    assert(oldPeaceDlg != nullptr);
    oldPeaceDlg->setPortraitAsset("MYR0.SS");
    auto oldPeaceLayout = dialogRenderer.calculateDialogLayout(*oldPeaceDlg, *normalFont);
    assert(oldPeaceLayout.hasPortrait);
    assert(oldPeaceLayout.dialogWidth <= 316 * 2);
    assert(oldPeaceLayout.dialogX >= 4 && oldPeaceLayout.dialogX + oldPeaceLayout.dialogWidth <= 636);
    assert(oldPeaceLayout.portraitX >= 4 && oldPeaceLayout.portraitX + oldPeaceLayout.portraitWidth <= 636);

    // 5. Render to check stability
    dialogRenderer.renderDialog(*loadDialog, false);
    dialogRenderer.renderDialog(*lostCityDialog, true);
    dialogRenderer.renderDialog(*navalDialog, true);
    dialogRenderer.renderDialog(recruitDialog, true);
    dialogRenderer.renderDialog(*peaceDlg, true);
    dialogRenderer.renderDialog(*oldPeaceDlg, true);

    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(surface);
}

TEST(test_advisor_dialog_association_table) {
    // 1. Check enum mapping and sprite asset resolution
    assert(Viceroy::getAdvisorAsset(Viceroy::AdvisorType::Naval) == "MSS0.SS");
    assert(Viceroy::getAdvisorAsset(Viceroy::AdvisorType::Military) == "MSS1.SS");
    assert(Viceroy::getAdvisorAsset(Viceroy::AdvisorType::Economic) == "MSS2.SS");
    assert(Viceroy::getAdvisorAsset(Viceroy::AdvisorType::Exploration) == "MSS3.SS");
    assert(Viceroy::getAdvisorAsset(Viceroy::AdvisorType::Religious) == "MSS4.SS");
    assert(Viceroy::getAdvisorAsset(Viceroy::AdvisorType::Colony) == "MSS5.SS");
    assert(Viceroy::getAdvisorAsset(Viceroy::AdvisorType::None).empty());

    // 2. Check dialog name lookup for each advisor type
    assert(Viceroy::getAdvisorTypeForDialog("SAILHOME") == Viceroy::AdvisorType::Naval);
    assert(Viceroy::getAdvisorAssetForDialog("SAILHOME") == "MSS0.SS");
    assert(Viceroy::getAdvisorTypeForDialog("OVERBOARD") == Viceroy::AdvisorType::Naval);
    assert(Viceroy::getAdvisorAssetForDialog("OVERBOARD") == "MSS0.SS");

    assert(Viceroy::getAdvisorTypeForDialog("TEAPARTY") == Viceroy::AdvisorType::Military);
    assert(Viceroy::getAdvisorAssetForDialog("TEAPARTY") == "MSS1.SS");

    assert(Viceroy::getAdvisorTypeForDialog("RECRUIT") == Viceroy::AdvisorType::Economic);
    assert(Viceroy::getAdvisorAssetForDialog("PURCHASE") == "MSS2.SS");

    assert(Viceroy::getAdvisorTypeForDialog("LANDFALL") == Viceroy::AdvisorType::Exploration);
    assert(Viceroy::getAdvisorTypeForDialog("LANDFALL2") == Viceroy::AdvisorType::Exploration);
    assert(Viceroy::getAdvisorAssetForDialog("LANDFALL") == "MSS3.SS");
    assert(Viceroy::getAdvisorAssetForDialog("LANDHO") == "MSS3.SS");
    assert(Viceroy::getAdvisorAssetForDialog("LOSTCITY0") == "MSS3.SS");

    assert(Viceroy::getAdvisorTypeForDialog("UNREST") == Viceroy::AdvisorType::Religious);
    assert(Viceroy::getAdvisorAssetForDialog("UNREST") == "MSS4.SS");
    assert(Viceroy::getAdvisorAssetForDialog("DEADCONVERTS") == "MSS4.SS");
    assert(Viceroy::getAdvisorTypeForDialog("MISSION0") == Viceroy::AdvisorType::Religious);
    assert(Viceroy::getAdvisorAssetForDialog("MISSION0") == "MSS4.SS");
    assert(Viceroy::getAdvisorTypeForDialog("HERESY0") == Viceroy::AdvisorType::Religious);
    assert(Viceroy::getAdvisorAssetForDialog("HERESY0") == "MSS4.SS");

    assert(Viceroy::getAdvisorTypeForDialog("CLEARCUT") == Viceroy::AdvisorType::Colony);
    assert(Viceroy::getAdvisorAssetForDialog("CLEARCUT") == "MSS5.SS");
    assert(Viceroy::getAdvisorAssetForDialog("WAREHOUSEFULL") == "MSS5.SS");
    assert(Viceroy::getAdvisorTypeForDialog("BUILT") == Viceroy::AdvisorType::Colony);
    assert(Viceroy::getAdvisorAssetForDialog("BUILT") == "MSS5.SS");
    assert(Viceroy::getAdvisorAssetForDialog("ALREADYHAVE") == "MSS5.SS");
    assert(Viceroy::getAdvisorAssetForDialog("NEEDTOOLS") == "MSS5.SS");
    assert(Viceroy::getAdvisorAssetForDialog("NEEDTOOLS0") == "MSS5.SS");
    assert(Viceroy::getAdvisorTypeForDialog("SPOIL1") == Viceroy::AdvisorType::Colony);
    assert(Viceroy::getAdvisorAssetForDialog("SPOIL1") == "MSS5.SS");
    assert(Viceroy::getAdvisorTypeForDialog("CARGOREADY0") == Viceroy::AdvisorType::Colony);
    assert(Viceroy::getAdvisorAssetForDialog("CARGOREADY0") == "MSS5.SS");
    assert(Viceroy::getAdvisorTypeForDialog("NOMOREWAGONS") == Viceroy::AdvisorType::Colony);
    assert(Viceroy::getAdvisorAssetForDialog("NOMOREWAGONS") == "MSS5.SS");
    assert(Viceroy::getAdvisorTypeForDialog("VANISH") == Viceroy::AdvisorType::Colony);
    assert(Viceroy::getAdvisorAssetForDialog("VANISH") == "MSS5.SS");

    // 3. Test leading '@' prefix tolerance
    assert(Viceroy::getAdvisorTypeForDialog("@LANDFALL") == Viceroy::AdvisorType::Exploration);
    assert(Viceroy::getAdvisorAssetForDialog("@LANDFALL") == "MSS3.SS");
    assert(Viceroy::getAdvisorTypeForDialog("@SAILHOME") == Viceroy::AdvisorType::Naval);

    // 4. Test dialog without advisor
    assert(Viceroy::getAdvisorTypeForDialog("TRAIN") == Viceroy::AdvisorType::None);
    assert(Viceroy::getAdvisorAssetForDialog("TRAIN").empty());
    assert(Viceroy::getAdvisorTypeForDialog("TUTORIAL13") == Viceroy::AdvisorType::None);
    assert(Viceroy::getAdvisorAssetForDialog("TUTORIAL13").empty());

    // 5. Test automatic portrait assignment through DialogManager
    Colonize::TextParser parser;
    auto gameText = parser.parseFile(ViceroyTest::getAssetPath("GAME.TXT"));
    Viceroy::DialogManager dialogManager;
    dialogManager.loadFromTextFile(gameText);

    auto landfallDlg = dialogManager.createDialog("LANDFALL");
    assert(landfallDlg != nullptr);
    assert(landfallDlg->getPortraitAsset() == "MSS3.SS");
    assert(landfallDlg->getAdvisorType() == Viceroy::AdvisorType::Exploration);

    auto sailHomeDlg = dialogManager.createDialog("SAILHOME");
    assert(sailHomeDlg != nullptr);
    assert(sailHomeDlg->getPortraitAsset() == "MSS0.SS");
    assert(sailHomeDlg->getAdvisorType() == Viceroy::AdvisorType::Naval);

    auto unrestDlg = dialogManager.createDialog("UNREST");
    assert(unrestDlg != nullptr);
    assert(unrestDlg->getPortraitAsset() == "MSS4.SS");
    assert(unrestDlg->getAdvisorType() == Viceroy::AdvisorType::Religious);

    auto clearcutDlg = dialogManager.createDialog("CLEARCUT");
    assert(clearcutDlg != nullptr);
    assert(clearcutDlg->getPortraitAsset() == "MSS5.SS");
    assert(clearcutDlg->getAdvisorType() == Viceroy::AdvisorType::Colony);

    auto builtDlg = dialogManager.createDialog("BUILT");
    assert(builtDlg != nullptr);
    assert(builtDlg->getPortraitAsset() == "MSS5.SS");
    assert(builtDlg->getAdvisorType() == Viceroy::AdvisorType::Colony);
}

TEST(test_scenario_parsing) {
    Colonize::GameData gameData;
    assert(gameData.load(ViceroyTest::getAssetsDirString()));
    const auto& scenarios = gameData.getScenarios();
    assert(scenarios.size() >= 2);

    const Colonize::Scenario* amer2 = nullptr;
    const Colonize::Scenario* america = nullptr;
    for (const auto& s : scenarios) {
        if (s.mapFile == "AMER2") amer2 = &s;
        if (s.mapFile == "AMERICA") america = &s;
    }
    assert(amer2 != nullptr);
    assert(amer2->nationPositions[0] == std::make_pair(34, 20));
    assert(amer2->nationPositions[1] == std::make_pair(39, 10));
    assert(amer2->nationPositions[2] == std::make_pair(47, 61));
    assert(amer2->nationPositions[3] == std::make_pair(50, 33));
    assert(amer2->startX == 34 && amer2->startY == 20);

    assert(america != nullptr);
    assert(america->nationPositions[0] == std::make_pair(56, 27));
    assert(america->nationPositions[1] == std::make_pair(67, 12));
    assert(america->nationPositions[2] == std::make_pair(66, 42));
    assert(america->nationPositions[3] == std::make_pair(84, 65));
    assert(america->startX == 56 && america->startY == 27);
}

TEST(test_batch1_parsers_gsound_dialog_wrap_regressions) {
    // 1. TextUtils::extractHotkey short/empty input safety
    assert(Colonize::TextUtils::extractHotkey("") == '\0');
    assert(Colonize::TextUtils::extractHotkey("~") == '\0');
    assert(Colonize::TextUtils::extractHotkey("~Ok") == 'O');

    // 2. GameData orders, civ levels, and FoundingFather::effect parsing
    Colonize::GameData gd;
    assert(gd.load(ViceroyTest::getAssetsDirString()));
    assert(!gd.getOrders().empty());
    assert(!gd.getCivLevels().empty());
    const auto& fathers = gd.getFoundingFathers();
    assert(fathers.size() == Colonize::NUM_FOUNDING_FATHERS);
    for (const auto& f : fathers) {
        assert(!f.name.empty());
        assert(!f.effect.empty());
    }

    // 3. Gsound track table fixes (JineTheCavalry, Hornpipe, TheFriarAndTheNun)
    if (std::filesystem::exists(ViceroyTest::getAssetPath("GSOUND.COL"))) {
        Colonize::Gsound gsound(ViceroyTest::getAssetPath("GSOUND.COL"));
        assert(gsound.isLoaded());
        for (auto mid : {Colonize::MusicId::JineTheCavalry,
                         Colonize::MusicId::Hornpipe,
                         Colonize::MusicId::TheFriarAndTheNun}) {
            assert(gsound.hasTrack(mid));
            auto midi = gsound.createStandardMidi(mid);
            assert(midi.size() > 64);
            assert(std::memcmp(&midi[0], "MThd", 4) == 0);
        }
    }

    // 4. DialogRenderer::wrapFormattedLines terminates cleanly on oversized centered line
    auto fontManager = std::make_shared<Viceroy::FontManager>();
    fontManager->setAssetsPath(ViceroyTest::getAssetsDirString());
    fontManager->loadDefaultPalette();
    fontManager->loadStandardFonts();
    const Colonize::Font* normalFont = fontManager->getNormalFont();
    assert(normalFont != nullptr);

    Viceroy::DialogRenderer dialogRenderer(nullptr, 320, 200);
    dialogRenderer.setFontManager(fontManager);

    Colonize::FormattedText oversizedCentered;
    oversizedCentered.centered = true;
    Colonize::TextSpan span;
    span.text = "Supercalifragilisticexpialidocious centered header exceeding narrow box width";
    oversizedCentered.spans.push_back(span);

    auto wrapped = dialogRenderer.wrapFormattedLines({oversizedCentered}, 80, *normalFont);
    assert(wrapped.size() >= 2);
}

TEST(test_batch4_cache_dialog_map_regressions) {
    // 1. TextCache differentiates distinct highlightColor & shadowColor
    {
        Viceroy::TextCache tc;
        SDL_Color fg{85, 149, 52, 255};
        SDL_Color hl1{121, 72, 52, 255};
        SDL_Color hl2{200, 100, 50, 255};
        SDL_Color sh1{0, 0, 0, 255};

        Viceroy::CachedTextEntry e1;
        e1.width = 10;
        e1.height = 8;
        tc.store("Hi", fg, Viceroy::FontType::Normal, 1.0f, 1.0f, std::move(e1), hl1, sh1);

        Viceroy::CachedTextEntry e2;
        e2.width = 20;
        e2.height = 8;
        tc.store("Hi", fg, Viceroy::FontType::Normal, 1.0f, 1.0f, std::move(e2), hl2, sh1);

        const auto* r1 = tc.find("Hi", fg, Viceroy::FontType::Normal, 1.0f, 1.0f, hl1, sh1);
        const auto* r2 = tc.find("Hi", fg, Viceroy::FontType::Normal, 1.0f, 1.0f, hl2, sh1);
        assert(r1 != nullptr && r1->width == 10);
        assert(r2 != nullptr && r2->width == 20);
    }

    // 2. Dialog::setOptions empty list -> _selectedIndex == -1, and %STRING1 boundary check
    {
        Viceroy::Dialog dlg(Viceroy::DialogSpec{});
        dlg.setOptions(std::vector<Viceroy::DialogOption>{});
        assert(dlg.getSelectedIndex() == -1);

        dlg.addLine("First=%STRING1 Tenth=%STRING10");
        Viceroy::DialogOption opt;
        opt.text = "Opt %STRING10 %STRING1";
        dlg.setOptions(std::vector<Viceroy::DialogOption>{opt});
        dlg.setPlaceholder("%STRING1", "Alpha");
        dlg.setPlaceholder("%STRING10", "Omega");
        auto processed = dlg.getProcessedLines();
        assert(processed.size() == 1);
        assert(processed[0].getPlainText() == "First=Alpha Tenth=Omega");
        assert(dlg.getOptions()[0].text == "Opt Omega Alpha");

        Viceroy::Dialog dlgSingle(Viceroy::DialogSpec{});
        dlgSingle.addLine("%STRING10 stays %STRING1");
        dlgSingle.setPlaceholder("%STRING1", "Alpha");
        assert(dlgSingle.getProcessedLines()[0].getPlainText() == "%STRING10 stays Alpha");
    }

    // 3. UnitOrder::Plow == 8
    assert(static_cast<uint8_t>(Colonize::UnitOrder::Plow) == 8);

    // 4. Map::calculateMovementCost aligned to NAMES.TXT & Map::load atomic failure
    {
        Colonize::TerrainInfo t{};
        t.tileType = 2; // Plains
        assert(Colonize::calculateMovementCost(t) == 1);
        t.hasLightForest = true; // Mixed Forest
        assert(Colonize::calculateMovementCost(t) == 2);
        t.hasLightForest = false;
        t.tileType = 1; // Desert
        t.hasLightForest = true; // Scrub Forest
        assert(Colonize::calculateMovementCost(t) == 1);
        t.tileType = 6; // Marsh
        assert(Colonize::calculateMovementCost(t) == 3); // Wetland Forest
        t.hasLightForest = false;
        assert(Colonize::calculateMovementCost(t) == 2); // Marsh unforested
        t.hasHills = true;
        assert(Colonize::calculateMovementCost(t) == 2); // Hills
        t.hasHills = false;
        t.hasMountain = true;
        assert(Colonize::calculateMovementCost(t) == 3); // Mountains

        Colonize::TerrainInfo arctic{};
        arctic.isWater = true;
        arctic.tileType = 0;
        assert(Colonize::calculateMovementCost(arctic) == 2);
        Colonize::TerrainInfo ocean{};
        ocean.isWater = true;
        ocean.tileType = 1;
        assert(Colonize::calculateMovementCost(ocean) == 1);

        Colonize::Map validMap;
        validMap.create(4, 4);
        validMap.setTile(1, 1, 0x04);
        const std::string badPath = "/tmp/viceroy_corrupt_map_test.mp";
        {
            std::ofstream out(badPath, std::ios::binary | std::ios::trunc);
            const char bad[10] = {4, 0, 4, 0, 0, 0, 1, 2, 3, 4}; // Truncated
            out.write(bad, sizeof(bad));
        }
        assert(!validMap.load(badPath));
        assert(validMap.isValid());
        assert(validMap.getWidth() == 4 && validMap.getTile(1, 1) == 0x04);
        std::filesystem::remove(badPath);
    }

    // 5. GameMenu positional mapping handles @ORDERS duplicate Fortify & item 12 (Pillage)
    if (std::filesystem::exists(ViceroyTest::getAssetPath("MENU.TXT"))) {
        MockTestScreen mockScreen;
        Viceroy::GameMenu menu(mockScreen);
        Colonize::TextParser parser;
        auto menuTf = parser.parseFile(ViceroyTest::getAssetPath("MENU.TXT"));
        menu.initialize(menuTf);

        SDL_Event altO{};
        altO.type = SDL_KEYDOWN;
        altO.key.keysym.sym = SDLK_o;
        altO.key.keysym.mod = KMOD_ALT;
        assert(menu.handleEvent(altO).consumed);
        assert(menu.isOpen());

        SDL_Event down{};
        down.type = SDL_KEYDOWN;
        down.key.keysym.sym = SDLK_DOWN;
        for (int i = 0; i < 12; ++i) {
            assert(menu.handleEvent(down).consumed);
        }
        SDL_Event enter{};
        enter.type = SDL_KEYDOWN;
        enter.key.keysym.sym = SDLK_RETURN;
        auto pickRes = menu.handleEvent(enter);
        assert(pickRes.consumed && pickRes.action == Viceroy::ActionId::Pillage);
    }
}

TEST(test_gsound_multivoice_vm_harmony_sync) {
    if (!std::filesystem::exists(ViceroyTest::getAssetPath("GSOUND.COL"))) {
        return;
    }

    Colonize::Gsound gsound(ViceroyTest::getAssetPath("GSOUND.COL"));
    assert(gsound.isLoaded());

    // Helper to parse total ticks of each MTrk chunk in an SMF file.
    auto getTrackTicks = [](const std::vector<uint8_t>& midi) -> std::vector<uint32_t> {
        std::vector<uint32_t> ticks;
        if (midi.size() < 14 || std::memcmp(&midi[0], "MThd", 4) != 0) {
            return ticks;
        }
        uint32_t hdrLen = (static_cast<uint32_t>(midi[4]) << 24) |
                          (static_cast<uint32_t>(midi[5]) << 16) |
                          (static_cast<uint32_t>(midi[6]) << 8) |
                          static_cast<uint32_t>(midi[7]);
        size_t pos = 8 + hdrLen;
        while (pos + 8 <= midi.size()) {
            uint32_t clen = (static_cast<uint32_t>(midi[pos + 4]) << 24) |
                            (static_cast<uint32_t>(midi[pos + 5]) << 16) |
                            (static_cast<uint32_t>(midi[pos + 6]) << 8) |
                            static_cast<uint32_t>(midi[pos + 7]);
            size_t p = pos + 8;
            size_t end = std::min(midi.size(), p + clen);
            uint32_t tick = 0;
            uint8_t rs = 0;
            while (p < end) {
                uint32_t d = 0;
                while (p < end) {
                    uint8_t c = midi[p++];
                    d = (d << 7) | (c & 0x7fu);
                    if ((c & 0x80u) == 0) break;
                }
                tick += d;
                if (p >= end) break;
                uint8_t b = midi[p];
                uint8_t st = 0;
                if (b & 0x80u) {
                    st = b;
                    ++p;
                    rs = (st < 0xf0u) ? st : 0;
                } else {
                    st = rs;
                }
                if (st == 0xffu) {
                    if (p >= end) break;
                    ++p;
                    uint32_t ml = 0;
                    while (p < end) {
                        uint8_t c = midi[p++];
                        ml = (ml << 7) | (c & 0x7fu);
                        if ((c & 0x80u) == 0) break;
                    }
                    p = std::min(end, p + ml);
                } else if (st == 0xf0u || st == 0xf7u) {
                    uint32_t sl = 0;
                    while (p < end) {
                        uint8_t c = midi[p++];
                        sl = (sl << 7) | (c & 0x7fu);
                        if ((c & 0x80u) == 0) break;
                    }
                    p = std::min(end, p + sl);
                } else if ((st & 0xf0u) == 0xc0u || (st & 0xf0u) == 0xd0u) {
                    ++p;
                } else {
                    p += 2;
                }
            }
            ticks.push_back(tick);
            pos = end;
        }
        return ticks;
    };

    // 1. Hornpipe: voices 0, 1, and 2 synchronize on final D-major triad (62, 54, 50)
    // starting at tick 5376 (duration 63, ending at tick 5439), with SMF track lengths [5439, 5439, 5551].
    {
        auto vis = gsound.getTrackVisualInfo(Colonize::MusicId::Hornpipe);
        assert(vis.voiceCount == 3);
        bool hasV0 = false, hasV1 = false, hasV2 = false;
        for (const auto& n : vis.notes) {
            if (n.startTick == 5376 && n.duration == 63) {
                if (n.voiceIndex == 0 && n.pitch == 62) hasV0 = true;
                if (n.voiceIndex == 1 && n.pitch == 54) hasV1 = true;
                if (n.voiceIndex == 2 && n.pitch == 50) hasV2 = true;
            }
        }
        assert(hasV0 && hasV1 && hasV2 && "Hornpipe final chord D4/F#3/D3 must align at tick 5376");

        auto midi = gsound.createStandardMidi(Colonize::MusicId::Hornpipe);
        auto ticks = getTrackTicks(midi);
        assert(ticks.size() == 3);
        assert(ticks[0] == 5439 && ticks[1] == 5439 && ticks[2] == 5551);
    }

    // 2. LoveForever & Cornwall: harmony voice 1 follows backward 0xFB jump into voice 0's stream.
    for (auto mid : {Colonize::MusicId::LoveForever, Colonize::MusicId::Cornwall}) {
        auto vis = gsound.getTrackVisualInfo(mid);
        size_t v1Count = 0;
        for (const auto& n : vis.notes) {
            if (n.voiceIndex == 1) ++v1Count;
        }
        assert(v1Count > 100);
    }

    // 3. Tenochtitlan: 0xEC random table patch must NOT produce simultaneous chords within a single voice.
    {
        auto vis = gsound.getTrackVisualInfo(Colonize::MusicId::Tenochtitlan);
        assert(!vis.notes.empty());
        for (size_t i = 1; i < vis.notes.size(); ++i) {
            for (size_t j = 0; j < i; ++j) {
                assert(!(vis.notes[i].voiceIndex == vis.notes[j].voiceIndex &&
                         vis.notes[i].startTick == vis.notes[j].startTick));
            }
        }
    }

    // 4. OpeningVoyage: shorter 0xFB accompaniment loops must keep repeating until all
    //    active voices enter infinite loops simultaneously (instead of silencing midway).
    {
        auto vis = gsound.getTrackVisualInfo(Colonize::MusicId::OpeningVoyage);
        assert(vis.totalTicks == 8160);
        std::set<int> lateVoices;
        for (const auto& n : vis.notes) {
            if (n.startTick >= 4000) {
                lateVoices.insert(n.voiceIndex);
            }
        }
        assert(lateVoices.size() >= 6);
    }
}

void run_save_game_loader_tests();

int main() {
    test_advisor_dialog_association_table_runner r_advisor;
    test_scenario_parsing_runner r_scenario;
    test_dialog_layout_positioning_runner r_layout;
    test_advisor_sprite_headers_runner r0;
    test_madspack_empty_stream_throws_runner r1;
    test_madspack_count_exceeds_max_throws_runner r1b;
    test_madspack_synthetic_parsing_runner r2;
    test_palette_parsing_runner r3;
    test_picture_parsing_runner r4;

    test_rle_decoder_bounds_safety_runner r5;
    test_endian_utils_runner r6;
    test_animation_parsing_opening_runner r7;
    test_animation_parsing_closing_runner r8;
    test_animation_parsing_woodcut_runner r9;
    test_coldig_table_structure_runner r10;
    test_coldig_file_loading_runner r11;
    test_sound_manager_lifecycle_and_playback_runner r12;
    test_gsound_parser_and_midi_generation_runner r13;
    test_gsound_subroutine_call_and_return_runner r13b;
    test_gsound_chord_and_loop_decoding_runner r13c;
    test_gsound_all_game_tracks_decoding_runner r13d;
    test_dialog_hotkey_hinting_color_runner r14;
    test_file_extension_handling_runner r15;
    test_font_cached_glyphs_runner r16;
    test_text_cache_transparent_lookup_runner r17;
    test_indexed_pixels_lut_and_transparency_runner r18;
    test_render_utils_and_screen_draw_delegation_runner r19;
    test_game_menu_lifecycle_and_dynamic_scaling_runner r20;
    test_widget_hierarchy_and_dynamic_parent_binding_runner r21;
    test_batch1_parsers_gsound_dialog_wrap_regressions_runner r22;
    test_batch4_cache_dialog_map_regressions_runner r23;
    test_gsound_multivoice_vm_harmony_sync_runner r24;

    run_save_game_loader_tests();

    std::cout << "\nTest Summary: " << gTestsPassed << " / " << gTestsRun << " tests passed.\n";
    return (gTestsPassed == gTestsRun) ? 0 : 1;
}



