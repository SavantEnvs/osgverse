// Known-answer tests for the 3rdparty parsers osgVerse's readers sit on. Built by build.sh with the
// project's NORMAL flags (no sanitizers); mayhem/test.sh runs it and maps "PASS/FAIL" lines to CTRF.
#define TINYGLTF_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define TINYGLTF_NO_STB_IMAGE_WRITE
#include "tiny_gltf.h"
#define TINYOBJLOADER_IMPLEMENTATION
#include "tiny_obj_loader.h"
#include "pmtiles.hpp"
#include "ufbx.h"
#include "SafeGltfInput.h"
#define TINYEXR_USE_MINIZ 1
#include "tinyexr.h"
#include <cstdio>
#include <cstring>
#include <sstream>

static int g_pass = 0, g_fail = 0;
#define CHECK(name, cond) do { if (cond) { g_pass++; printf("PASS %s\n", name); } \
    else { g_fail++; printf("FAIL %s (%s:%d)\n", name, __FILE__, __LINE__); } } while (0)

static void u32(std::vector<char> &v, size_t off, unsigned x)
{ for (int i = 0; i < 4; i++) v[off + i] = (char)((x >> (8 * i)) & 0xff); }

int main()
{
    { // glTF JSON: asset version, two nodes with names and a translation
        const char *js = "{\"asset\":{\"version\":\"2.0\",\"generator\":\"osgverse-test\"},"
            "\"scene\":0,\"scenes\":[{\"nodes\":[0,1]}],"
            "\"nodes\":[{\"name\":\"alpha\"},{\"name\":\"beta\",\"translation\":[1,2,3]}]}";
        tinygltf::TinyGLTF loader; tinygltf::Model m; std::string err, warn;
        bool ok = loader.LoadASCIIFromString(&m, &err, &warn, js, (unsigned)strlen(js), "");
        CHECK("gltf loads", ok);
        CHECK("gltf nodes", m.nodes.size() == 2 && m.nodes[1].name == "beta");
        CHECK("gltf translation", m.nodes[1].translation.size() == 3 && m.nodes[1].translation[2] == 3.0);
        CHECK("gltf generator", m.asset.generator == "osgverse-test");
        tinygltf::Model m2; std::string e2, w2;
        CHECK("gltf rejects garbage", !loader.LoadBinaryFromMemory(&m2, &e2, &w2, (const unsigned char *)"glTFxxxxxxxxxxxx", 16, ""));
    }
    { // OBJ: one triangle, normals, and an mtllib-less group
        const char *obj = "v 0 0 0\nv 1 0 0\nv 0 1 0\nvn 0 0 1\ng tri\nf 1//1 2//1 3//1\n";
        tinyobj::attrib_t a; std::vector<tinyobj::shape_t> s; std::vector<tinyobj::material_t> mt;
        std::string warn, err; std::istringstream in(obj); tinyobj::MaterialStreamReader r(in);
        std::istringstream in2(obj);
        bool ok = tinyobj::LoadObj(&a, &s, &mt, &warn, &err, &in2, &r, true);
        CHECK("obj loads", ok);
        CHECK("obj vertices", a.vertices.size() == 9 && a.vertices[3] == 1.0f);
        CHECK("obj faces", s.size() == 1 && s[0].mesh.indices.size() == 3 && s[0].name == "tri");
    }
    { // b3dm header: magic, version 1, 28-byte header + 12-byte feature table JSON
        std::vector<char> d(52, ' '); memcpy(&d[0], "b3dm", 4); memcpy(&d[40], "glTF", 4); d[44] = 2; d[48] = 12;
        u32(d, 4, 1); u32(d, 8, 52); u32(d, 12, 12); u32(d, 16, 0); u32(d, 20, 0); u32(d, 24, 0);
        osgVerse::ThreeDTileHeader h; std::string err;
        bool ok = osgVerse::parseThreeDTileHeader(d, h, &err);
        CHECK("b3dm parses", ok && h.kind == osgVerse::ThreeDTileHeader::B3DM);
        CHECK("b3dm layout", h.byteLength == 52 && h.payloadSize == 12 && h.featureJsonLength == 12 && h.featureJsonOffset == 28);
        d[0] = 'x'; CHECK("3dtiles bad magic", !osgVerse::parseThreeDTileHeader(d, h, &err));
        size_t n = 0; CHECK("content-length", osgVerse::parseContentLength("1234", n) && n == 1234);
    }
    { // PMTiles header: root dir offset 127 length 9; directory: 1 entry
        std::string hd(127, '\0'); hd.replace(0, 7, "PMTiles"); hd[7] = 3; hd[8] = 127; hd[16] = 9;
        pmtiles::headerv3 h = pmtiles::deserialize_header(hd);
        CHECK("pmtiles header", h.root_dir_offset == 127 && h.root_dir_bytes == 9);
        std::string dir("\x01\x00\x01\x05\x01", 5);   // 1 entry: tile_id 0, run 1, length 5, offset 1
        std::vector<pmtiles::entryv3> e = pmtiles::deserialize_directory(dir);
        CHECK("pmtiles dir", e.size() == 1 && e[0].length == 5 && e[0].run_length == 1);
        bool threw = false; try { pmtiles::deserialize_header("nope"); } catch (...) { threw = true; }
        CHECK("pmtiles bad magic", threw);
    }
    { // BMP 2x1 24-bit: pixels (255,0,0) and (0,255,0)
        unsigned char bmp[] = {'B','M', 62,0,0,0, 0,0,0,0, 54,0,0,0, 40,0,0,0, 2,0,0,0, 1,0,0,0, 1,0, 24,0,
            0,0,0,0, 8,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0,
            0,0,255, 0,255,0, 0,0};
        int w, h, c; unsigned char *img = stbi_load_from_memory(bmp, sizeof(bmp), &w, &h, &c, 3);
        CHECK("bmp loads", img != nullptr);
        if (img) {
            CHECK("bmp dims", w == 2 && h == 1);
            CHECK("bmp pixels", img[0] == 255 && img[1] == 0 && img[2] == 0 && img[3] == 0 && img[4] == 255);
            stbi_image_free(img);
        }
        CHECK("stbi rejects garbage", stbi_load_from_memory((const unsigned char *)"garbage!", 8, &w, &h, &c, 0) == nullptr);
    }
    { // EXR version word: magic 0x762f3101, version 2, flags 0
        const unsigned char hdr[8] = {0x76, 0x2f, 0x31, 0x01, 2, 0, 0, 0};
        EXRVersion v; int r = ParseEXRVersionFromMemory(&v, hdr, 8);
        CHECK("exr version", r == TINYEXR_SUCCESS && v.version == 2 && !v.tiled && !v.multipart);
        float *rgba; int w, h; const char *err = nullptr;
        CHECK("exr rejects garbage", LoadEXRFromMemory(&rgba, &w, &h, (const unsigned char *)"not an exr file", 15, &err) != TINYEXR_SUCCESS);
    }
    { // ASCII FBX with a single Model node named "Cube"
        const char *fbx = "; FBX 7.4.0 project file\nFBXHeaderExtension:  {\n\tFBXVersion: 7400\n}\n"
            "Objects:  {\n\tModel: 1000, \"Model::Cube\", \"Mesh\" {\n\t\tVersion: 232\n\t}\n}\n"
            "Connections:  {\n\tC: \"OO\",1000,0\n}\n";
        ufbx_load_opts opts = {}; ufbx_error error;
        ufbx_scene *sc = ufbx_load_memory(fbx, strlen(fbx), &opts, &error);
        CHECK("fbx loads", sc != nullptr);
        if (sc) {
            bool found = false;
            for (size_t i = 0; i < sc->nodes.count; i++)
                if (strcmp(sc->nodes.data[i]->name.data, "Cube") == 0) found = true;
            CHECK("fbx node name", found);
            ufbx_free_scene(sc);
        }
        CHECK("fbx rejects garbage", ufbx_load_memory("garbage", 7, &opts, &error) == nullptr);
    }
    printf("CTRFCOUNT %d %d\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
