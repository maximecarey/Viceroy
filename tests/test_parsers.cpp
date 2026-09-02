#include <iostream>
#include <cassert>
#include <sstream>
#include <vector>
#include <stdexcept>
#include "colonize/MadsPack.h"
#include "colonize/RleDecoder.h"
#include "colonize/Palette.h"
#include "colonize/Font.h"
#include "colonize/Picture.h"
#include "colonize/SpriteSheet.h"
#include "colonize/utils.h"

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

    run_save_game_loader_tests();

    std::cout << "\nTest Summary: " << gTestsPassed << " / " << gTestsRun << " tests passed.\n";
    return (gTestsPassed == gTestsRun) ? 0 : 1;
}



