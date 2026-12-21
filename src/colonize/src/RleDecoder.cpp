#include "colonize/RleDecoder.h"
#include <stdexcept>
#include <algorithm>

namespace Colonize {

std::vector<uint8_t> RleDecoder::decode(const std::vector<uint8_t>& input, 
                                      size_t offset, 
                                      size_t length, 
                                      size_t height, 
                                      size_t width) {
    // Initialize output buffer - will be filled with transparency (255) as needed
    std::vector<uint8_t> output(width * height, CMD_LINE_END);
    
    if (offset >= input.size() || length > input.size() - offset) {
        return output;
    }

    size_t inPos = offset;
    const size_t endPos = offset + length;
    bool spriteEnd = false;
    
    try {
        for (size_t y = 0; y < height && !spriteEnd; ++y) {
            size_t outPos = y * width;  // Seek to line start
            bool newLine = false;
            size_t x = 0;
            
            if (inPos >= endPos) break;
            int cmd = input[inPos++];
            
            // 0xFC (252) = end of sprite
            if (cmd == CMD_SPRITE_END) {
                spriteEnd = true;
                break;
            }
            
            // 0xFF (255) = entire line is transparent
            if (cmd == CMD_LINE_END) {
                // Fill line with transparency
                while (x < width) {
                    output[outPos + x] = CMD_LINE_END;
                    x++;
                }
                newLine = true;
            }
            // 0xFD (253) = count/value pairs mode
            else if (cmd == CMD_SPECIAL) {
                while (x < width && inPos < endPos) {
                    cmd = input[inPos++];
                    if (cmd == CMD_LINE_END) {
                        // Fill rest of line with transparency
                        while (x < width) {
                            output[outPos + x] = CMD_LINE_END;
                            x++;
                        }
                        newLine = true;
                        break;
                    }
                    if (inPos >= endPos) {
                        break;
                    }
                    int v = input[inPos++];
                    // Write 'cmd' pixels of value 'v' (0xFD becomes 0xFF)
                    while (cmd-- > 0) {
                        if (x < width) {
                            output[outPos + x] = (v == CMD_SPECIAL) ? CMD_LINE_END : static_cast<uint8_t>(v);
                        }
                        x++;
                    }
                }
            }
            // Normal mode - mixed literals and RLE runs
            else {
                while (x < width && inPos < endPos) {
                    cmd = input[inPos++];
                    if (cmd == CMD_LINE_END) {
                        // Fill rest of line with transparency
                        while (x < width) {
                            output[outPos + x] = CMD_LINE_END;
                            x++;
                        }
                        newLine = true;
                        break;
                    }
                    // 0xFE (254) = RLE run
                    if (cmd == CMD_RUN) {
                        if (inPos >= endPos) {
                            break;
                        }
                        int count = input[inPos++];
                        if (inPos >= endPos) {
                            break;
                        }
                        int v = input[inPos++];
                        while (count-- > 0) {
                            if (x < width) {
                                output[outPos + x] = (v == CMD_SPECIAL) ? CMD_LINE_END : static_cast<uint8_t>(v);
                            }
                            x++;
                        }
                    }
                    else {
                        // Single literal pixel (0xFD becomes 0xFF)
                        output[outPos + x] = (cmd == CMD_SPECIAL) ? CMD_LINE_END : static_cast<uint8_t>(cmd);
                        x++;
                    }
                }
            }
            
            // If line not terminated, skip to next 0xFF
            if (!newLine && inPos < endPos) {
                while (inPos < endPos && input[inPos++] != CMD_LINE_END) {
                    // Skip until line end marker
                }
            }
        }
    }
    catch (const std::exception& e) {
        throw std::runtime_error("RLE decoding failed: " + std::string(e.what()));
    }

    return output;
}

} // namespace Colonize