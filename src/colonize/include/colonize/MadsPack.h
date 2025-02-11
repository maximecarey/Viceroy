#ifndef __MADS_PACK__
#define __MADS_PACK__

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
    public:
    CompressionType _type;
    uint8_t _priority;
    uint32_t _size;
    uint32_t _compressedSize;
    std::vector<uint8_t> _data;
};

class MadsPack {
 private:
     MadsPackEntry *_items;
     uint16_t _count;
     int _dataOffset;
 
     void initialize(std::istream &stream);
 public:
     static bool isCompressed(std::istream &stream);
     MadsPack(std::istream &stream);
     MadsPack(const char* filename);
 
     int getCount() const { return _count; }
     MadsPackEntry &getItem(int index) const {
         assert(index < _count);
         return _items[index]; }
     MadsPackEntry &operator[](int index) const {
         assert(index < _count);
         return _items[index];
     }
     int getDataOffset() const { return _dataOffset; }
};

}

#endif