// shapelib ESRI Shapefile reader (.shp + .shx), served from memory through the library's SAHooks.
// Input framing: u32le length of the .shp part, then the .shp bytes, then the .shx bytes.
#include "shapelib/shapefil.h"
#include <cstring>
#include <cstdlib>
#include <string>

namespace {
struct MemFile { const unsigned char *p; size_t n; size_t pos; };
struct Files { MemFile shp, shx; };

SAFile mopen(const char *name, const char *access, void *ud)
{
    if (access[0] != 'r') return nullptr;
    Files *f = static_cast<Files *>(ud);
    size_t l = strlen(name);
    if (l < 4) return nullptr;
    const char *ext = name + l - 4;
    const MemFile *src = nullptr;
    if (!strcmp(ext, ".shp") || !strcmp(ext, ".SHP")) src = &f->shp;
    else if (!strcmp(ext, ".shx") || !strcmp(ext, ".SHX")) src = &f->shx;
    if (!src) return nullptr;
    // Only the lower-case names exist, so that the result is independent of the case-fallback order.
    if (ext[1] >= 'A' && ext[1] <= 'Z') return nullptr;
    MemFile *m = new MemFile(*src);
    m->pos = 0;
    return reinterpret_cast<SAFile>(m);
}
SAOffset mread(void *p, SAOffset size, SAOffset nmemb, SAFile file)
{
    MemFile *m = reinterpret_cast<MemFile *>(file);
    if (size == 0 || nmemb == 0) return 0;
    size_t avail = m->pos < m->n ? m->n - m->pos : 0, cnt = nmemb;   // pos may be past the end after a seek
    if (cnt > avail / size) cnt = avail / size;
    memcpy(p, m->p + m->pos, cnt * size);
    m->pos += cnt * size;
    return cnt;
}
SAOffset mwrite(const void *, SAOffset, SAOffset, SAFile) { return 0; }
SAOffset mseek(SAFile file, SAOffset off, int whence)
{
    MemFile *m = reinterpret_cast<MemFile *>(file);
    size_t base = whence == 0 ? 0 : whence == 1 ? m->pos : m->n;
    m->pos = base + off;   // like fseek, may point past the end; reads then return 0
    return 0;
}
SAOffset mtell(SAFile file) { return reinterpret_cast<MemFile *>(file)->pos; }
int mflush(SAFile) { return 0; }
int mclose(SAFile file) { delete reinterpret_cast<MemFile *>(file); return 0; }
int mremove(const char *, void *) { return -1; }
void merror(const char *) {}
}

extern "C" int LLVMFuzzerTestOneInput(const unsigned char *data, size_t size)
{
    if (size < 4) return -1;   // framing needs the 4-byte length
    size_t shpLen = data[0] | (data[1] << 8) | (data[2] << 16) | ((size_t)data[3] << 24);
    if (shpLen > size - 4) return -1;
    Files f = {{data + 4, shpLen, 0}, {data + 4 + shpLen, size - 4 - shpLen, 0}};

    SAHooks h;
    memset(&h, 0, sizeof(h));
    h.FOpen = mopen; h.FRead = mread; h.FWrite = mwrite; h.FSeek = mseek; h.FTell = mtell;
    h.FFlush = mflush; h.FClose = mclose; h.Remove = mremove; h.Error = merror; h.Atof = atof;
    h.pvUserData = &f;

    SHPHandle shp = SHPOpenLL("mem", "rb", &h);
    if (!shp) return 0;
    int n = 0, type = 0;
    double mn[4], mx[4];
    SHPGetInfo(shp, &n, &type, mn, mx);
    for (int i = 0; i < n; ++i)
    {
        SHPObject *o = SHPReadObject(shp, i);
        if (o)
        {
            SHPComputeExtents(o);
            SHPDestroyObject(o);
        }
    }
    SHPClose(shp);
    return 0;
}
