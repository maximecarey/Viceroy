#pragma once

#include <cstdint>
#include <iostream>
#include <cassert>
#include <vector>
    
namespace Colonize {

enum CompressionType : uint8_t {
    COMPRESS_NONE = 0,
    COMPRESS_FAB = 1
};
  
struct MadsPackEntry {
    CompressionType _type = COMPRESS_NONE;
    uint8_t _priority = 0;
    uint32_t _size = 0;
    uint32_t _compressedSize = 0;
    std::vector<uint8_t> _data;
};

class MadsPack {
 private:
     std::vector<MadsPackEntry> _items;
     int _dataOffset = 0;
 
     void initialize(std::istream &stream);
 public:
     static bool isCompressed(std::istream &stream);
     MadsPack(std::istream &stream);
     MadsPack(const char* filename);
 
     int getCount() const { return static_cast<int>(_items.size()); }
     const MadsPackEntry &getItem(int index) const {
         assert(index >= 0 && static_cast<size_t>(index) < _items.size());
         return _items[index];
     }
     MadsPackEntry &getItem(int index) {
         assert(index >= 0 && static_cast<size_t>(index) < _items.size());
         return _items[index];
     }
     const MadsPackEntry &operator[](int index) const {
         assert(index >= 0 && static_cast<size_t>(index) < _items.size());
         return _items[index];
     }
     MadsPackEntry &operator[](int index) {
         assert(index >= 0 && static_cast<size_t>(index) < _items.size());
         return _items[index];
     }
     int getDataOffset() const { return _dataOffset; }
};

}