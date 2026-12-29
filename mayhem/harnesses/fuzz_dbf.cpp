// shapelib dBASE (.dbf) attribute table reader, served from memory through the library's SAHooks.
#include "shapelib/shapefil.h"
#include <cstring>
#include <cstdlib>

namespace {
struct MemFile { const unsigned char *p; size_t n; size_t pos; };
SAFile mopen(const char *name, const char *access, void *ud)
{
    if (access[0] != 'r') return nullptr;
    size_t l = strlen(name);
    if (l < 4 || strcmp(name + l - 4, ".dbf")) return nullptr;   // only the lower-case name exists
    MemFile *m = new MemFile(*static_cast<MemFile *>(ud));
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
    m->pos = base + off;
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
    MemFile f = {data, size, 0};
    SAHooks h;
    memset(&h, 0, sizeof(h));
    h.FOpen = mopen; h.FRead = mread; h.FWrite = mwrite; h.FSeek = mseek; h.FTell = mtell;
    h.FFlush = mflush; h.FClose = mclose; h.Remove = mremove; h.Error = merror; h.Atof = atof;
    h.pvUserData = &f;

    DBFHandle dbf = DBFOpenLL("mem.dbf", "rb", &h);
    if (!dbf) return 0;
    int nf = DBFGetFieldCount(dbf), nr = DBFGetRecordCount(dbf);
    for (int j = 0; j < nf; ++j)
    {
        char name[16];
        int w, d;
        DBFGetFieldInfo(dbf, j, name, &w, &d);
    }
    for (int i = 0; i < nr && i < 256; ++i)
        for (int j = 0; j < nf; ++j)
        {
            if (DBFIsAttributeNULL(dbf, i, j)) continue;
            (void)DBFReadStringAttribute(dbf, i, j);
        }
    DBFClose(dbf);
    return 0;
}
