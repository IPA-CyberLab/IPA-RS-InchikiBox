// Read Unicode Shell Links in memory on the runtime and reference Windows.
// No paths from the command line, target resolution, Save or launch.
#include "../msipkg/output.h"
typedef struct { D head; W mid, tail; B rest[8]; } Guid;
#define ID(n) {n, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}}
static const Guid cls = ID(0x21401), wide = ID(0x214f9), persist = ID(0x109);
typedef struct Com Com;
typedef struct {
    D (*query)(Com *, const Guid *, Com **);
    void *add;
    D (*drop)(Com *);
    D (*get)(Com *, W *, int, void *, D);
    void *ids, *set_ids;
    D (*description)(Com *, W *, int);
    void *set_description;
    D (*work)(Com *, W *, int);
    void *set_work;
    D (*args)(Com *, W *, int);
    void *set_args, *key, *set_key;
    D (*show)(Com *, int *);
    void *set_show;
    D (*icon)(Com *, W *, int, int *);
} Methods;
struct Com { const Methods *v; };
typedef struct {
    void *query, *add;
    D (*drop)(Com *);
    void *class_id, *dirty;
    D (*load)(Com *, Com *);
} Reader;
API D CoCreateInstance(const Guid *, Com *, D, const Guid *, Com **);
API Com *SHCreateMemStream(const B *, D);
static const B basic[] = {
#include "link.inc"
};
static const W path[] = L"C:\\Inchiki\\Launch\\client.exe";
static B sample[sizeof(basic) + 788];
static W text[1024];
static void put(D offset, D value) {
    for (D i = 0; i < 4; i++)
        sample[offset + i] = value >> (8 * i);
}
static D make(D mode) {
    // First read the exact fixture. Then compare the two environment
    // flags and a copy that relies only on the extra target block.
    for (D i = 0; i < sizeof(sample); i++)
        sample[i] = i < sizeof(basic) ? basic[i] : 0;
    if (!mode)
        return sizeof(basic);
    D n = sizeof(basic), flags = basic[20] | 0x200;
    if (mode & 2)
        flags |= 0x02000000;
    if (mode & 4) {
        D bytes = basic[76] + basic[77] * 256u;
        CHECK(bytes < n - 80, 10);
        n -= bytes;
        for (D i = 76; i < sizeof(sample); i++)
            sample[i] = i < n ? basic[i + bytes] : 0;
        flags &= ~2u;
    }
    put(20, flags);
    put(n - 4, 788);
    put(n, 0xa0000001);
    for (D i = 0; path[i]; i++) {
        sample[n + 4 + i] = path[i];
        sample[n + 264 + 2 * i] = path[i];
    }
    return n + 788;
}
static void report(D mode) {
    D n = make(mode);
    Com *link = 0, *p = 0, *stream = SHCreateMemStream(sample, n);
    CHECK(stream && !CoCreateInstance(&cls, 0, 1, &wide, &link) && link, 11);
    CHECK(!link->v->query(link, &persist, &p) && p, 12);
    const Reader *reader = (const Reader *)p->v;
    D status = reader->load(p, stream);
    CHECK(!status, 13);
    const Methods *v = link->v;
    int index = -1, cmd = 0;
    D fields = 0;
    if (!v->get(link, text, 1024, 0, 0) && same(text, path))
        fields |= 1;
    if (!v->get(link, text, 1024, 0, 4) && same(text, path))
        fields |= 2;
    if (!v->description(link, text, 1024) && same(text, L"試験用リンク"))
        fields |= 4;
    if (!v->work(link, text, 1024) && same(text, L"C:\\Inchiki\\Launch"))
        fields |= 8;
    if (!v->args(link, text, 1024) && same(text, L"--title \"日本語\""))
        fields |= 16;
    if (!v->icon(link, text, 1024, &index) && index == 0 &&
        same(text, L"C:\\Inchiki\\Icons\\badge.ico"))
        fields |= 32;
    if (!v->show(link, &cmd) && cmd == 1)
        fields |= 64;
    number(fields);
    reader->drop(p);
    link->v->drop(link);
    stream->v->drop(stream);
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 9);
    append("unicode=");
    report(0);
    for (D mode = 1; mode <= 6; mode++) {
        if (mode == 3 || mode == 4)
            continue;
        append(",");
        report(mode);
    }
    CoUninitialize();
    finish(0);
}
