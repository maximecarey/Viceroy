#include "colonize/MadsPack.h"
#include "colonize/FabDecompressor.h"
#include "colonize/utils.h"
#include <cstring>
#include <iostream>
#include <fstream>

namespace Colonize {



bool MadsPack::isCompressed(std::istream &stream)
{
    char buffer[12];
    stream.seekg(std::ios_base::beg);
    stream.read(buffer, 12);
    if(!std::strncmp(buffer, "MADSPACK 2.0", 12)) {
        return true;
    }
    return false;
}

MadsPack::MadsPack(std::istream& stream) {
    this->initialize(stream);
}

MadsPack::MadsPack(const char* filename) {
    std::ifstream file(filename);
    this->initialize(file);
}

void MadsPack::initialize(std::istream& stream) {
    if(!MadsPack::isCompressed(stream)) {
        throw std::runtime_error("Attempted to decompress a resource that was not MadsPacked");
    }

    stream.seekg(14, std::_Ios_Seekdir::_S_beg);

    _count = ReadLE<uint16_t>(stream);
    _items = new MadsPackEntry[_count];

    std::vector<uint8_t> headerData(0xA0);
    stream.read(reinterpret_cast<char*>(headerData.data()), 0xA0);

    for(int i = 0; i < _count; i++) {
        // Calculate offset into header data
        size_t headerOffset = i * 10;
        
        _items[i]._type = static_cast<CompressionType>(headerData[headerOffset]);
        _items[i]._priority = headerData[headerOffset + 1];
        _items[i]._size = ReadLE<uint32_t>(&headerData[headerOffset + 2]);
        _items[i]._compressedSize = ReadLE<uint32_t>(&headerData[headerOffset + 6]);

        // Read compressed data
        std::vector<uint8_t> sourceData(_items[i]._compressedSize);
        stream.read(reinterpret_cast<char*>(sourceData.data()), _items[i]._compressedSize);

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