#pragma once
#include <vector>
#include <cstdint>

namespace Colonize {

class RleDecoder {
public:
    static std::vector<uint8_t> decode(const std::vector<uint8_t>& input, 
                                     size_t offset, 
                                     size_t length, 
                                     size_t height, 
                                     size_t width);

private:
    // Special command values as static members
    static constexpr uint8_t CMD_SPRITE_END = 252;
    static constexpr uint8_t CMD_SPECIAL = 253;    // 253 is encoded as 255
    static constexpr uint8_t CMD_RUN = 254;
    static constexpr uint8_t CMD_LINE_END = 255;
};

} // namespace Colonize