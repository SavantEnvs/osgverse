// glTF 2.0 / GLB loader (bundled tinygltf), as used by readerwriter/LoadSceneGLTF.cpp.
#define TINYGLTF_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define TINYGLTF_NO_STB_IMAGE_WRITE
#include "tiny_gltf.h"

// Environment mock: no file system access, so each input's result depends only on its bytes.
static bool NoExists(const std::string &, void *) { return false; }
static std::string NoExpand(const std::string &p, void *) { return p; }
static bool NoRead(std::vector<unsigned char> *, std::string *err, const std::string &, void *)
{ if (err) *err = "fs disabled"; return false; }
static bool NoWrite(std::string *, const std::string &, const std::vector<unsigned char> &, void *)
{ return false; }
static bool NoSize(size_t *, std::string *, const std::string &, void *) { return false; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    tinygltf::FsCallbacks fs = {&NoExists, &NoExpand, &NoRead, &NoWrite, &NoSize, nullptr};
    {
        tinygltf::TinyGLTF loader; loader.SetFsCallbacks(fs);
        tinygltf::Model model; std::string err, warn;
        loader.LoadBinaryFromMemory(&model, &err, &warn, data, (unsigned int)size, "");
    }
    {
        tinygltf::TinyGLTF loader; loader.SetFsCallbacks(fs);
        tinygltf::Model model; std::string err, warn;
        loader.LoadASCIIFromString(&model, &err, &warn, (const char *)data, (unsigned int)size, "");
    }
    return 0;
}
