// Known-answer tests for the second group of bundled parsers (laszip, shapelib .shp/.shx and .dbf, nanousd USDA/USDC,
// KTX/basisu), run on the committed fuzz seeds. Built with the project's NORMAL flags (no sanitizers);
// mayhem/test.sh runs it and maps its "PASS/FAIL" lines to CTRF.
#include <laszip/laszip_api.h>
#include "shapelib/shapefil.h"
#include "nanousd/usda_parser.h"
#include "nanousd/usdc_parser.h"
#include "ktx.h"
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

static int g_pass = 0, g_fail = 0;
#define CHECK(name, cond) do { if (cond) { g_pass++; printf("PASS %s\n", name); } \
    else { g_fail++; printf("FAIL %s (%s:%d)\n", name, __FILE__, __LINE__); } } while (0)

static std::string g_root = "/mayhem";
static std::string readFile(const std::string &rel)
{
    std::ifstream f(g_root + "/mayhem/" + rel, std::ios::binary);
    std::stringstream ss; ss << f.rdbuf(); return ss.str();
}
static std::string writeTmp(const std::string &name, const std::string &bytes)
{
    const char *t = getenv("TMPDIR");
    std::string p = std::string(t ? t : "/tmp") + "/osgverse_selftest_" + std::to_string(getpid()) + name;
    std::ofstream(p, std::ios::binary).write(bytes.data(), (std::streamsize)bytes.size());
    return p;
}

struct LasInfo { bool ok = false; bool compressed = false; unsigned long long n = 0; int got = 0; double x0 = 0, y0 = 0, z0 = 0, xl = 0, yl = 0, zl = 0; };
static LasInfo readLas(const std::string &bytes)
{
    LasInfo r; std::istringstream in(bytes);
    laszip_POINTER rd = nullptr; laszip_create(&rd);
    laszip_BOOL comp = 0;
    if (laszip_open_reader_stream(rd, in, &comp) == 0)
    {
        r.ok = true; r.compressed = comp != 0;
        laszip_header_struct *h = nullptr; laszip_get_header_pointer(rd, &h);
        r.n = h->number_of_point_records ? h->number_of_point_records : h->extended_number_of_point_records;
        laszip_point_struct *pt = nullptr; laszip_get_point_pointer(rd, &pt);
        for (unsigned long long i = 0; i < r.n && i < 100000; ++i)
        {
            if (laszip_read_point(rd)) break;
            if (i == 0) { double c[3]; laszip_get_coordinates(rd, c); r.x0 = c[0]; r.y0 = c[1]; r.z0 = c[2]; }
            { double c[3]; laszip_get_coordinates(rd, c); r.xl = c[0]; r.yl = c[1]; r.zl = c[2]; }
            r.got++;
        }
        laszip_close_reader(rd);
    }
    laszip_destroy(rd);
    return r;
}

int main(int argc, char **argv)
{
    if (argc > 1) g_root = argv[1];
    const bool show = argc > 2;
    { // LAS (uncompressed) and LAZ (compressed) must decode to the same points
        LasInfo las = readLas(readFile("fuzz_laszip/testsuite/fmt0.las"));
        LasInfo laz = readLas(readFile("fuzz_laszip/testsuite/fmt0.laz"));
        if (show) printf("las n=%llu last=%f %f %f | laz n=%llu last=%f %f %f\n", las.n, las.xl, las.yl, las.zl, laz.n, laz.xl, laz.yl, laz.zl);
        CHECK("las opens uncompressed", las.ok && !las.compressed);
        CHECK("laz opens compressed", laz.ok && laz.compressed);
        CHECK("las point count read", las.n > 0 && (unsigned long long)las.got == las.n);
        CHECK("laz decodes same count", laz.n == las.n && laz.got == las.got);
        CHECK("laz decodes same first point", laz.x0 == las.x0 && laz.y0 == las.y0 && laz.z0 == las.z0);
        CHECK("laz decodes same last point", laz.xl == las.xl && laz.yl == las.yl && laz.zl == las.zl && (las.xl != 0 || las.yl != 0 || las.zl != 0));
        std::istringstream bad(std::string("not a las file at all, just text bytes"));
        laszip_POINTER rd = nullptr; laszip_create(&rd); laszip_BOOL c = 0;
        CHECK("laszip rejects garbage", laszip_open_reader_stream(rd, bad, &c) != 0);
        laszip_destroy(rd);
    }
    { // dBASE table
        std::string p = writeTmp(".dbf", readFile("fuzz_dbf/testsuite/table.dbf"));
        DBFHandle d = DBFOpen(p.c_str(), "rb");
        CHECK("dbf opens", d != nullptr);
        if (d)
        {
            char name[16]; int w = 0, dec = 0;
            if (show) { DBFGetFieldInfo(d, 0, name, &w, &dec); printf("dbf fields=%d records=%d f0=%s w=%d rec0f0=%s\n", DBFGetFieldCount(d), DBFGetRecordCount(d), name, w, DBFReadStringAttribute(d, 0, 0)); }
            CHECK("dbf counts", DBFGetFieldCount(d) == 2 && DBFGetRecordCount(d) == 2);
            DBFGetFieldInfo(d, 0, name, &w, &dec);
            CHECK("dbf field name", strcmp(name, "NAME") == 0);
            CHECK("dbf record value", DBFReadStringAttribute(d, 0, 0) && strcmp(DBFReadStringAttribute(d, 0, 0), "alpha") == 0);
            DBFClose(d);
        }
        std::string g = writeTmp("g.dbf", "this is not a dbf file, only text");
        CHECK("dbf rejects garbage", DBFOpen(g.c_str(), "rb") == nullptr);
    }
    { // shapefile: framing is u32le length of .shp, then .shp, then .shx
        std::string in = readFile("fuzz_shapelib/testsuite/point.bin");
        size_t l = (unsigned char)in[0] | ((unsigned char)in[1] << 8) | ((unsigned char)in[2] << 16) | ((size_t)(unsigned char)in[3] << 24);
        std::string base = writeTmp("s", "");
        std::ofstream(base + ".shp", std::ios::binary).write(in.data() + 4, (std::streamsize)l);
        std::ofstream(base + ".shx", std::ios::binary).write(in.data() + 4 + l, (std::streamsize)(in.size() - 4 - l));
        SHPHandle s = SHPOpen(base.c_str(), "rb");
        CHECK("shp opens", s != nullptr);
        if (s)
        {
            int n = 0, type = 0; double mn[4], mx[4]; SHPGetInfo(s, &n, &type, mn, mx);
            if (show) { printf("shp n=%d type=%d min=%f %f max=%f %f\n", n, type, mn[0], mn[1], mx[0], mx[1]); for (int i = 0; i < n; i++) { SHPObject *o = SHPReadObject(s, i); if (o) { printf("obj%d type=%d nv=%d x=%f y=%f\n", i, o->nSHPType, o->nVertices, o->padfX[0], o->padfY[0]); SHPDestroyObject(o);} } }
            CHECK("shp info", n == 3 && type == SHPT_POINT && mx[0] == 2.0 && mx[1] == 4.0);
            SHPObject *o = SHPReadObject(s, 1);
            CHECK("shp object", o && o->nVertices == 1 && o->padfX[0] == 1.0 && o->padfY[0] == 2.0);
            if (o) SHPDestroyObject(o);
            SHPClose(s);
        }
        std::string g = writeTmp("gs", "");
        std::ofstream(g + ".shp").write("garbage garbage garbage garbage garbage garbage garbage garbage garbage", 64);
        std::ofstream(g + ".shx").write("garbage", 7);
        CHECK("shp rejects garbage", SHPOpen(g.c_str(), "rb") == nullptr);
    }
    { // nanousd USDA text
        std::string t = readFile("fuzz_nanousd_usda/testsuite/scene.usda");
        nanousd::UsdaParseResult r = nanousd::ParseUsda(t);
        CHECK("usda parses", r.success);
        CHECK("usda prims", r.layer.GetSpec("/World") != nullptr && r.layer.GetSpec("/World/Tri") != nullptr);
        CHECK("usda no phantom prim", r.layer.GetSpec("/World/Nope") == nullptr);
        CHECK("usda rejects garbage", !nanousd::ParseUsda("#usda 1.0\ndef Xform {{{ = =").success);
    }
    { // nanousd USDC crate
        std::string t = readFile("fuzz_nanousd_usdc/testsuite/scene.usdc");
        const uint8_t *d = reinterpret_cast<const uint8_t *>(t.data());
        CHECK("usdc magic", nanousd::IsUsdcFormat(d, t.size()));
        nanousd::UsdcParseResult r = nanousd::ParseUsdc(d, t.size());
        CHECK("usdc parses", r.success);
        CHECK("usdc prims", r.layer.GetSpec("/World") != nullptr && r.layer.GetSpec("/World/Tri") != nullptr);
        CHECK("usdc no phantom prim", r.layer.GetSpec("/World/Nope") == nullptr);
        std::string g = "PXR-USDC garbage garbage garbage garbage garbage garbage garbage garbage";
        CHECK("usdc rejects garbage", !nanousd::ParseUsdc(reinterpret_cast<const uint8_t *>(g.data()), g.size()).success);
    }
    { // KTX1 / KTX2 containers; BasisLZ and UASTC payloads transcoded to RGBA32 (8x8 gradient: px0 = 0,255,0,255)
        const char *seeds[] = {"rgba.ktx", "rgba.ktx2", "basislz.ktx2", "uastc.ktx2"};
        for (const char *s : seeds)
        {
            std::string t = readFile(std::string("fuzz_ktx/testsuite/") + s);
            ktxTexture *k = nullptr;
            KTX_error_code e = ktxTexture_CreateFromMemory((const ktx_uint8_t *)t.data(), t.size(), KTX_TEXTURE_CREATE_LOAD_IMAGE_DATA_BIT, &k);
            std::string n = std::string("ktx loads ") + s;
            CHECK(n.c_str(), e == KTX_SUCCESS && k != nullptr);
            if (!k) continue;
            n = std::string("ktx dims ") + s;
            if (show) printf("%s: %ux%u class=%d levels=%u\n", s, k->baseWidth, k->baseHeight, (int)k->classId, k->numLevels);
            CHECK(n.c_str(), k->baseWidth > 0 && k->baseWidth == k->baseHeight && k->numLevels >= 1);
            if (k->classId == ktxTexture2_c && ktxTexture2_NeedsTranscoding((ktxTexture2 *)k))
            {
                n = std::string("ktx transcodes ") + s;
                bool ok = ktxTexture2_TranscodeBasis((ktxTexture2 *)k, KTX_TTF_RGBA32, 0) == KTX_SUCCESS;
                CHECK(n.c_str(), ok);
                if (ok)
                {
                    const unsigned char *px = ktxTexture_GetData(k);
                    if (show) printf("px %d %d %d %d\n", px[0], px[1], px[2], px[3]);
                    n = std::string("ktx pixel ") + s;
                    CHECK(n.c_str(), k->baseWidth == 8 && px[0] < 64 && px[1] > 150 && px[3] == 255);
                }
            }
            ktxTexture_Destroy(k);
        }
        ktxTexture *k = nullptr;
        CHECK("ktx rejects garbage", ktxTexture_CreateFromMemory((const ktx_uint8_t *)"garbage garbage garbage garbage", 31, 0, &k) != KTX_SUCCESS);
    }
    printf("CTRFCOUNT %d %d\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
