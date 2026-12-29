// Wavefront OBJ + MTL parser (bundled tinyobjloader).
#define TINYOBJLOADER_IMPLEMENTATION
#include "tiny_obj_loader.h"
#include <sstream>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    std::string text((const char *)data, size);
    {
        tinyobj::attrib_t attrib; std::vector<tinyobj::shape_t> shapes;
        std::vector<tinyobj::material_t> materials; std::string warn, err;
        std::istringstream in(text);
        tinyobj::MaterialStreamReader mtl(in);
        std::istringstream obj(text);
        tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err, &obj, &mtl, true);
    }
    {
        std::istringstream in(text); std::map<std::string, int> matMap;
        std::vector<tinyobj::material_t> mats; std::string warn, err;
        tinyobj::LoadMtl(&matMap, &mats, &in, &warn, &err);
    }
    return 0;
}
