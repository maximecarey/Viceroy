#pragma once

#include "FabDecompressor.h"
#include <iostream>
#include <cstdint>
#include <type_traits>
#include <stdexcept>

namespace Colonize {
    template <typename T>
    T ReadLE(std::istream& stream) {
        static_assert(std::is_integral_v<T>, "ReadLE requires an integral type");
        using UnsignedT = std::make_unsigned_t<T>;
        UnsignedT value = 0;
        char buffer[sizeof(T)];
        stream.read(buffer, sizeof(T));
        if (stream.gcount() != static_cast<std::streamsize>(sizeof(T))) {
            throw std::runtime_error("Unexpected end of stream in ReadLE");
        }
        for (size_t i = 0; i < sizeof(T); ++i) {
            value |= static_cast<UnsignedT>(static_cast<unsigned char>(buffer[i])) << (i * 8);
        }
        return static_cast<T>(value);
    }
    
    template <typename T>
    T ReadLE(const uint8_t* data) {
        static_assert(std::is_integral_v<T>, "ReadLE requires an integral type");
        using UnsignedT = std::make_unsigned_t<T>;
        UnsignedT value = 0;
        for (size_t i = 0; i < sizeof(T); ++i) {
            value |= static_cast<UnsignedT>(data[i]) << (i * 8);
        }
        return static_cast<T>(value);
    }
}
