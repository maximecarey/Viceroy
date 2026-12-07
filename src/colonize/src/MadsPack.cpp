#include "colonize/MadsPack.h"
#include "colonize/FabDecompressor.h"
#include "colonize/utils.h"
#include <cstring>
#include <iostream>
#include <fstream>

namespace Colonize {



bool MadsPack::isCompressed(std::istream &stream)
{
    char buffer[12] = {};
    stream.seekg(0, std::ios_base::beg);
    if (!stream.read(buffer, 12) || stream.gcount() != 12) {
        return false;
    }
    if (!std::strncmp(buffer, "MADSPACK 2.0", 12)) {
        return true;
    }
    return false;
}

MadsPack::MadsPack(std::istream& stream) {
    this->initialize(stream);
}

MadsPack::MadsPack(const char* filename) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) {
        throw std::runtime_error(std::string("Cannot open file: ") + filename);
    }
    this->initialize(file);
}

void MadsPack::initialize(std::istream& stream) {
    if (!stream) {
        throw std::runtime_error("Invalid input stream for MadsPack");
    }

    if(!MadsPack::isCompressed(stream)) {
        throw std::runtime_error("Attempted to decompress a resource that was not MadsPacked");
    }

    stream.seekg(14, std::ios_base::beg);

    uint16_t count = ReadLE<uint16_t>(stream);
    constexpr size_t MAX_MADSPACK_ENTRIES = 16;
    if (count > MAX_MADSPACK_ENTRIES) {
        throw std::runtime_error("Invalid MadsPack header: count exceeds maximum entries (16)");
    }
    _items.resize(count);

    if (count == 0) {
        return;
    }

    constexpr size_t headerTableBytes = 160;
    std::vector<uint8_t> headerData(headerTableBytes);
    stream.read(reinterpret_cast<char*>(headerData.data()), headerTableBytes);
    if (stream.gcount() != static_cast<std::streamsize>(headerTableBytes)) {
        throw std::runtime_error("Incomplete MadsPack header data");
    }

    stream.seekg(176, std::ios_base::beg);

    for(size_t i = 0; i < count; i++) {
        // Calculate offset into header data
        size_t headerOffset = i * 10;
        if (headerOffset + 10 > headerData.size()) {
            throw std::runtime_error("MadsPack header entry offset out of bounds");
        }
        
        _items[i]._type = static_cast<CompressionType>(headerData[headerOffset]);
        _items[i]._priority = headerData[headerOffset + 1];
        _items[i]._size = ReadLE<uint32_t>(&headerData[headerOffset + 2]);
        _items[i]._compressedSize = ReadLE<uint32_t>(&headerData[headerOffset + 6]);

        // Read compressed data
        std::vector<uint8_t> sourceData(_items[i]._compressedSize);
        if (_items[i]._compressedSize > 0) {
            stream.read(reinterpret_cast<char*>(sourceData.data()), _items[i]._compressedSize);
            if (stream.gcount() != static_cast<std::streamsize>(_items[i]._compressedSize)) {
                throw std::runtime_error("Incomplete MadsPack item data");
            }
        }

        switch (_items[i]._type) {
            case COMPRESS_FAB: {
                FabDecompressor fab;
                _items[i]._data = fab.decompress(sourceData);
                break;
            }
            case COMPRESS_NONE:
            default:
                _items[i]._data = std::move(sourceData);
                break;
        }
    }
}

}