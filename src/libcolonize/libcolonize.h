#ifndef __LIB_COLONIZE__
#define __LIB_COLONIZE__

#include "FabDecompressor.h"
#include <iostream>
#include <cstdint>

namespace Colonize {
    void testFunction();

    template<typename T> inline T ReadLE(std::istream& inputstream) {
        char bytes[sizeof(T)];
        for (size_t i = sizeof(T); i > 0; i--) {
            bytes[i - 1] = inputstream.get();
        }
        return *reinterpret_cast<T*>(bytes);
    }


    template<typename T> inline T ReadLE(uint8_t* ptr) {
        char bytes[sizeof(T)];
        for (size_t i = sizeof(T); i > 0; i--) {
            bytes[i - 1] = *(ptr++);
        }
        return *reinterpret_cast<T*>(bytes);
    }
}

#endif