#include "colonize/RleDecoder.h"
#include <stdexcept>

namespace Colonize {

std::vector<uint8_t> RleDecoder::decode(const std::vector<uint8_t>& input, 
                                      size_t offset, 
                                      size_t length, 
                                      size_t height, 
                                      size_t width) {
    std::vector<uint8_t> output(width * height, 0);
    size_t inPos = offset;
    const size_t endPos = offset + length;
    bool spriteEnd = false;

    try {
        for (size_t y = 0; y < height && !spriteEnd; ++y) {
            size_t outPos = y * width;
            bool newLine = false;
            uint8_t cmd = input[inPos++];

            if (cmd == CMD_SPRITE_END) {
                spriteEnd = true;
                break;
            }

            if (cmd == CMD_LINE_END) {
                newLine = true;
            }
            else if (cmd == CMD_SPECIAL) {
                size_t x = 0;
                while (x < width) {
                    cmd = input[inPos++];
                    if (cmd == CMD_LINE_END) {
                        newLine = true;
                        break;
                    }
                    uint8_t value = input[inPos++];
                    for (int i = 0; i < cmd && x < width; ++i, ++x) {
                        output[outPos + x] = (value != CMD_SPECIAL) ? value : 255;
                    }
                }
            }
            else {
                size_t x = 0;
                while (x < width) {
                    cmd = input[inPos++];
                    if (cmd == CMD_LINE_END) {
                        newLine = true;
                        break;
                    }
                    if (cmd == CMD_RUN) {
                        uint8_t count = input[inPos++];
                        uint8_t value = input[inPos++];
                        for (int i = 0; i < count && x < width; ++i, ++x) {
                            output[outPos + x] = (value != CMD_SPECIAL) ? value : 255;
                        }
                    }
                    else {
                        output[outPos + x] = (cmd != CMD_SPECIAL) ? cmd : 255;
                        ++x;
                    }
                }
            }

            if (!newLine) {
                while (input[inPos++] != CMD_LINE_END && inPos < endPos) {
                    // Skip until line end
                }
            }
        }

        if (!spriteEnd && inPos < endPos) {
            uint8_t v = input[inPos];
            if (v != CMD_SPRITE_END) {
                // Handle error or special case if needed
            }
        }

        // Fill remaining space with 255 if needed
        for (size_t i = 0; i < output.size(); ++i) {
            if (output[i] == 0) {
                output[i] = 255;
            }
        }
    }
    catch (const std::exception& e) {
        throw std::runtime_error("RLE decoding failed: " + std::string(e.what()));
    }

    return output;
}

} // namespace Colonize