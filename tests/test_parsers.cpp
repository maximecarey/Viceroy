#include <iostream>
#include <cassert>
#include <sstream>
#include <vector>
#include <stdexcept>
#include <filesystem>
#include <cstring>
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
    std::string path = "assets/COLDIG.BIN";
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
    bool inited = soundManager.initialize("assets/");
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
    if (std::filesystem::exists("assets/GSOUND.COL")) {
        Colonize::Gsound gsound("assets/GSOUND.COL");
        assert(gsound.isLoaded());
        assert(gsound.getTrackCount() >= 35);

        // Check track querying
        assert(gsound.hasTrack(Colonize::MusicId::BirdSong));
        assert(gsound.hasTrack(Colonize::MusicId::OpeningVoyage));
        assert(gsound.hasTrack(Colonize::MusicId::KingAudience));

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
        assert(voyageMidi.size() > 500);
        assert(std::memcmp(&voyageMidi[0], "MThd", 4) == 0);

        // 5. Test exportMidi
        std::string testPath = "build/test_bird_song.mid";
        bool exported = gsound.exportMidi(Colonize::MusicId::BirdSong, testPath);
        assert(exported);
        assert(std::filesystem::exists(testPath));
        assert(std::filesystem::file_size(testPath) == birdMidi.size());
        std::filesystem::remove(testPath);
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

void run_save_game_loader_tests();

int main() {
    test_madspack_empty_stream_throws_runner r1;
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
    test_dialog_hotkey_hinting_color_runner r14;

    run_save_game_loader_tests();

    std::cout << "\nTest Summary: " << gTestsPassed << " / " << gTestsRun << " tests passed.\n";
    return (gTestsPassed == gTestsRun) ? 0 : 1;
}



