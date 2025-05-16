#include "colonize/FabDecompressor.h"
#include <stdexcept> // For std::runtime_error, std::out_of_range
#include <string>    // For std::string usage with signature

// <iostream> could be included here if you need it for debugging

namespace Colonize {

// Constructor
FabDecompressor::FabDecompressor() :
    _input_data_ptr(nullptr),
    _input_data_size(0),
    _input_current_pos(0),
    _bitsLeft(0),
    _bitBuffer(0) {
}

// Private helper method implementations
uint8_t FabDecompressor::readByteFromInputStream() {
    if (_input_current_pos >= _input_data_size) {
        throw std::out_of_range("Attempt to read past end of input stream");
    }
    return _input_data_ptr[_input_current_pos++];
}

int64_t FabDecompressor::readWord() {
    uint8_t byte1 = readByteFromInputStream();
    uint8_t byte2 = readByteFromInputStream();
    // Combine to form a 16-bit value: (MSB << 8) | LSB
    return (static_cast<int64_t>(byte2) << 8) | static_cast<int64_t>(byte1);
}

int64_t FabDecompressor::getBit() {
    _bitsLeft--;
    if (_bitsLeft == 0) {
        int64_t last_bit_of_current_buffer = _bitBuffer & 1LL;
        _bitBuffer = (readWord() << 1) | last_bit_of_current_buffer;
        _bitsLeft = 16;
    }
    int64_t bit = _bitBuffer & 1LL;
    _bitBuffer >>= 1;
    return bit;
}

// Public method implementation
std::vector<uint8_t> FabDecompressor::decompress(const std::vector<uint8_t>& input) {
    _input_data_ptr = input.data();
    _input_data_size = input.size();
    _input_current_pos = 0;
    _output_stream_data.clear();

    // Minimum 3 for "FAB", 1 for shiftVal, 2 for initial word for bit buffer
    if (_input_data_size < 6) { 
         throw std::runtime_error("Input data too short");
    }

    // 1. Read and validate signature
    std::vector<uint8_t> signature_bytes_vec(3);
    for (int32_t i = 0; i < 3; ++i) {
        signature_bytes_vec[i] = readByteFromInputStream();
    }
    // Assuming signature is ASCII and char can represent it.
    std::string signatureString(reinterpret_cast<const char*>(signature_bytes_vec.data()), 3);
    if (signatureString != "FAB") {
        throw std::runtime_error("Invalid compressed data: Incorrect signature");
    }

    // 2. Read shiftVal
    int32_t shiftVal = static_cast<int32_t>(readByteFromInputStream());
    if (shiftVal < 10 || shiftVal > 13) {
        throw std::runtime_error("Invalid shift start value");
    }

    // 3. Calculate masks and shifts based on shiftVal
    int32_t copyOfsShift = 16 - shiftVal;
    int32_t copyOfsMask = (0xFF << (shiftVal - 8)); // 255 is 0xFF
    int32_t copyLenMask = (1 << copyOfsShift) - 1;
    uint64_t copyOfs_64bit = static_cast<uint64_t>(0xFFFF0000);
    int32_t copyLen;
    uint8_t bit1;
    uint8_t bit0;


    // 4. Initialize bit buffer
    _bitsLeft = 16;
    _bitBuffer = readWord();

    // 5. Main decompression loop
    while (true) {
        if (getBit() == 0LL) { // Control bit indicates copy or literal


            if (getBit() == 0LL) { // Short copy
                bit1 = static_cast<uint8_t>(getBit()); // getBit returns 0 or 1
                bit0 = static_cast<uint8_t>(getBit());
                copyLen = static_cast<int32_t>((bit1 << 1 | bit0) + 2);

                uint8_t tb = readByteFromInputStream();
                copyOfs_64bit = static_cast<int64_t>(static_cast<int32_t>(tb) | (~0xFF));

            } else { // Long copy / special codes
                // Read the two bytes for the long copy:
                bit1 = readByteFromInputStream(); // Previously "b1": low byte of the offset
                bit0 = readByteFromInputStream(); // Previously "b2": high byte (with extra info)

                // Replicate the original extraction on the high byte (now "bit0"):
                int32_t extracted_high = (static_cast<int32_t>(bit0) >> copyOfsShift) | copyOfsMask;

                // Combine the extracted high bits with the low byte (now "bit1"):
                int32_t temp_copyOfs16_val = (extracted_high << 8) | static_cast<int32_t>(bit1);

                // Sign-extend the 16-bit value properly:
                // This effectively forces the upper 16 bits to one when needed, mimicking the original
                // OR with 0xFFFF0000, but in a safer, idiomatic C++ manner.
                copyOfs_64bit = static_cast<int64_t>(static_cast<int16_t>(temp_copyOfs16_val));


                copyLen = static_cast<int32_t>(bit0) & copyLenMask;

                if (copyLen == 0) { // Extended copyLen or break/continue codes
                    copyLen = static_cast<int32_t>(readByteFromInputStream()); // Read actual length byte
                    if (copyLen == 0) { // Terminator
                        break; // Exit main loop
                    }
                    if (copyLen == 1) { // Skip/padding
                        continue; // Next iteration of main loop
                    }
                    copyLen++; // Actual length is byte_val + 1
                } else {
                    copyLen += 2; // Base length is (val & mask) + 2
                }
            }

            // Perform the copy operation from _output_stream_data itself
            if (copyLen > 0) {
                for (int32_t i = 0; i < copyLen; ++i) {
                    size_t current_output_pos = _output_stream_data.size();
                    // copyOfs_64bit is relative to the current writing position.
                    // Source index must be < current_output_pos and >= 0.
                    int64_t source_idx_signed = static_cast<int64_t>(current_output_pos) + static_cast<int64_t>(copyOfs_64bit);

                    if (source_idx_signed < 0 || static_cast<size_t>(source_idx_signed) >= current_output_pos) {
                        throw std::out_of_range("Copy source offset is out of bounds");
                    }
                    _output_stream_data.push_back(_output_stream_data[static_cast<size_t>(source_idx_signed)]);
                }
            }
        } else { // Literal byte
            _output_stream_data.push_back(readByteFromInputStream());
        }
    } // end while(true)

    return _output_stream_data;
}

} // namespace Colonize