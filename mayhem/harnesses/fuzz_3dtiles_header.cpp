// 3D Tiles b3dm/i3dm header parser (readerwriter/SafeGltfInput.cpp), used by osgdb_3dtiles.
#include <cstdint>
#include <cstddef>
#include "SafeGltfInput.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    std::vector<char> buf((const char *)data, (const char *)data + size);
    osgVerse::ThreeDTileHeader header; std::string err;
    osgVerse::parseThreeDTileHeader(buf, header, &err);
    std::string value((const char *)data, size); size_t n = 0;
    osgVerse::parseContentLength(value, n);
    std::vector<unsigned char> out;
    osgVerse::appendRemoteChunk(out, (const char *)data, size, 1u << 20, &err);
    return 0;
}
