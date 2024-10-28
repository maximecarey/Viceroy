#include "colonize/FabDecompressor.h"
#include <cstring>
#include <exception>
#include <sstream>

namespace Colonize {

    std::vector<uint8_t> FabDecompressor::decompress(const std::vector<uint8_t>& input) {
        std::vector<uint8_t> output;
        size_t inputPos = 0;
        
        // Check signature
        if (input.size() < 3 || 
            input[0] != 'F' || 
            input[1] != 'A' || 
            input[2] != 'B') {
            throw std::runtime_error("Invalid compressed data");
        }
        inputPos += 3;

        uint8_t shiftVal = input[inputPos++];
        if (shiftVal < 10 || shiftVal > 13)
            throw std::runtime_error("Invalid shift start");

        int copyOfsShift = 16 - shiftVal;
        int copyOfsMask = 255 << (shiftVal - 8);
        int copyLenMask = (1 << copyOfsShift) - 1;

        bitsLeft = 16;
        bitBuffer = readWord(input, inputPos);

        while (true) {
            if (getBit(input, inputPos) == 0) {
                long copyOfs;
                int copyLen;
                long before;

                if (getBit(input, inputPos) == 0) {
                    copyLen = ((getBit(input, inputPos) << 1) | getBit(input, inputPos)) + 2;
                    uint8_t tb = input[inputPos++];
                    copyOfs = tb | 0xffffff00;
                } else {
                    uint8_t b1 = input[inputPos++];
                    uint8_t b2 = input[inputPos++];
                    copyOfs = ((b2 >> copyOfsShift) | copyOfsMask) << 8 | b1;
                    copyLen = b2 & copyLenMask;
                    if (copyLen == 0) {
                        copyLen = input[inputPos++];
                        if (copyLen == 0)
                            break;
                        if (copyLen == 1)
                            continue;
                        copyLen++;
                    } else {
                        copyLen += 2;
                    }
                    before = copyOfs;
                    copyOfs |= 0xffffffffffff0000;
                }

                // Copy from previous output
                size_t currentPos = output.size();
                for (int i = 0; i < copyLen; i++) {
                    output.push_back(output[currentPos + copyOfs]);
                }
            } else {
                output.push_back(input[inputPos++]);
            }
        }

        return output;
    }

    uint16_t FabDecompressor::readWord(const std::vector<uint8_t>& input, size_t& pos) {
        uint8_t i = input[pos++];
        uint8_t i2 = input[pos++];
        return (i2 << 8) | i;
    }

    uint8_t FabDecompressor::getBit(const std::vector<uint8_t>& input, size_t& pos) {
        bitsLeft--;
        if (bitsLeft == 0) {
            bitBuffer = readWord(input, pos) << 1 | (bitBuffer & 1L);
            bitsLeft = 16;
        }
        uint8_t bit = bitBuffer & 1L;
        bitBuffer >>= 1;
        return bit;
    }

} // namespace Colonize