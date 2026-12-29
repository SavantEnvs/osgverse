// PMTiles v3 header + directory decoder (bundled pmtiles.hpp), used by osgdb_pmtiles.
#include "pmtiles.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    // A serialized PMTiles v3 header is exactly 127 bytes (pmtiles.hpp deserialize_header).
    if (size < 127) return -1;
    std::string all((const char *)data, size);
    try { pmtiles::deserialize_header(all.substr(0, 127)); }
    catch (const pmtiles::pmtiles_magic_number_exception &) {}
    catch (const pmtiles::pmtiles_version_exception &) {}
    try { pmtiles::deserialize_directory(all.substr(127)); }
    catch (const pmtiles::malformed_directory_exception &) {}
    catch (const pmtiles::varint_too_long_exception &) {}
    catch (const pmtiles::end_of_buffer_exception &) {}
    return 0;
}
