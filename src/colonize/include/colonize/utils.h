#pragma once

#include "FabDecompressor.h"
#include <iostream>
#include <cstdint>

namespace Colonize {
    template <typename T>
    T ReadLE(std::istream& stream) {
        T value = 0;
        char buffer[sizeof(T)];
        stream.read(buffer, sizeof(T));
        for (size_t i = 0; i < sizeof(T); ++i) {
            value |= static_cast<T>(static_cast<unsigned char>(buffer[i])) << (i * 8);
        }
        return value;
    }
    
    template <typename T>
    T ReadLE(const uint8_t* data) {
        T value = 0;
        for (size_t i = 0; i < sizeof(T); ++i) {
            value |= static_cast<T>(data[i]) << (i * 8);
        }
        return value;
    }
}
