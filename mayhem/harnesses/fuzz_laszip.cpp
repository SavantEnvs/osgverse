// LASzip LAS/LAZ point-cloud reader (osgVerse's point cloud loader), fed from an in-memory istream.
#include <laszip/laszip_api.h>
#include <sstream>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const unsigned char *data, size_t size)
{
    std::istringstream in(std::string(reinterpret_cast<const char *>(data), size));
    laszip_POINTER reader = nullptr;
    if (laszip_create(&reader)) return 0;
    laszip_BOOL compressed = 0;
    if (laszip_open_reader_stream(reader, in, &compressed) == 0)
    {
        laszip_header_struct *header = nullptr;
        laszip_get_header_pointer(reader, &header);
        // Read a bounded number of points: a crafted header can claim billions.
        for (int i = 0; i < 4096; ++i)
            if (laszip_read_point(reader)) break;
        laszip_close_reader(reader);
    }
    laszip_destroy(reader);
    return 0;
}
