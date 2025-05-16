#ifndef FAB_DECOMPRESSOR_H
#define FAB_DECOMPRESSOR_H

#include <vector>
#include <string> // Used by decompress indirectly for signature checking, though not in public API
#include <cstdint> // For uint8_t, int32_t, int64_t, etc.

namespace Colonize {

class FabDecompressor {
public:
    FabDecompressor();

    std::vector<uint8_t> decompress(const std::vector<uint8_t>& input);

private:
    // Input stream helper members
    const uint8_t* _input_data_ptr;
    size_t _input_data_size;
    size_t _input_current_pos;

    // Output stream data
    std::vector<uint8_t> _output_stream_data;

    // Bit buffer members
    int32_t _bitsLeft;
    int64_t _bitBuffer;

    // Private helper methods
    uint8_t readByteFromInputStream();
    int64_t readWord(); // Returns a 16-bit value stored in an int64_t
    int64_t getBit();   // Returns 0 or 1
};

} // namespace Colonize

#endif // FAB_DECOMPRESSOR_H