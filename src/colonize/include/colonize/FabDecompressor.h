#pragma once
#include <cstdint>
#include <vector>
#include <stdexcept>
#include <iostream>

using namespace std;

namespace Colonize {

    class FabDecompressor {
    public:
        std::vector<uint8_t> decompress(const std::vector<uint8_t>& input);

    private:
        uint16_t readWord(const std::vector<uint8_t>& input, size_t& pos);
        uint8_t getBit(const std::vector<uint8_t>& input, size_t& pos);

        int bitsLeft;
        long bitBuffer;
    };

} // namespace Colonize