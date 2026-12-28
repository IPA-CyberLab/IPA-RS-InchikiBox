#include "../msipkg/output.h"
typedef struct {
    Q first, last;
} Interface;
typedef struct Folder Folder;
typedef struct {
    D type;
    union {
        W *w;
        B ansi[260];
    } name;
} StrRet;
typedef struct {
    D (*query)(Folder *, const Interface *, Folder **);
    D (*add)(Folder *);
    D (*drop)(Folder *);
    D (*parse)(Folder *, Q, void *, const W *, D *, void **, D *);
    void *enumerate, *bind, *store;
    D (*compare)(Folder *, Q, const void *, const void *);
    void *view;
    D (*attributes)(Folder *, D, void *const *, D *);
    void *ui;
    D (*display)(Folder *, const void *, D, StrRet *);
    void *rename;
} Methods;
struct Folder {
    const Methods *m;
};
_Static_assert(sizeof(Methods) == 104 && sizeof(StrRet) == 272, "IShellFolder ABI");
static const Interface unknown = {0, 0x46000000000000c0ull};
static const Interface folder = {0x214e6, 0x46000000000000c0ull};
static const Interface cls = {0x21400, 0x46000000000000c0ull};
static const Interface unsupported = {0x4250444245443132ull, 0x1a29077bc0417e92ull};
API D CoCreateInstance(const Interface *, void *, D, const Interface *, Folder **);
API void CoTaskMemFree(void *);
API D SHGetDesktopFolder(Folder **);
API int SHGetPathFromIDListW(const void *, W *);
API D IUnknown_QueryService(Folder *, const Interface *, const Interface *, void **);
API int DeleteFileW(const W *);
API Q VirtualQuery(const void *, void *, Q);
static void private_test(Folder *f) {
    D region[12];
    CHECK(VirtualQuery(f, region, sizeof region) == 48 && region[9] == 2, 13);
    CHECK(VirtualQuery((const void *)f->m->add, region, sizeof region) == 48 && region[9] == 32,
          14);
    void *service = (void *)1;
    CHECK(IUnknown_QueryService(f, &unsupported, &unknown, &service) == 0x80004001 && !service, 15);
    const W *path = L"C:\\Inchiki\\資料.txt";
    create(path, "document", 8);
    void *a = 0, *b = 0;
    D used = 0, flags = 0x60000000;
    CHECK(!f->m->parse(f, 0, 0, path, &used, &a, &flags) && a &&
              used == sizeof(L"C:\\Inchiki\\資料.txt") / 2 - 1 && flags == 0x40000000,
          16);
    CHECK(!f->m->parse(f, 0, 0, L"C:\\Inchiki\\資料.TXT", 0, &b, 0) && b, 17);
    CHECK(!f->m->compare(f, 0, a, b), 18);
    void *list[] = {a, b};
    flags = 0x60040000;
    CHECK(!f->m->attributes(f, 2, list, &flags) && flags == 0x40000000, 19);
    W dest[260];
    CHECK(SHGetPathFromIDListW(a, dest) && same(dest, path), 20);
    StrRet name;
    CHECK(!f->m->display(f, a, 0x8000, &name) && !name.type && same(name.name.w, path), 21);
    CoTaskMemFree(name.name.w);
    CHECK(!f->m->display(f, a, 1, &name) && !name.type && same(name.name.w, L"資料.txt"), 22);
    CoTaskMemFree(name.name.w);
    W *raw = b;
    W cb = *raw;
    *raw = 3;
    CHECK(!SHGetPathFromIDListW(b, dest) && f->m->compare(f, 0, a, b) == 0x80070057, 23);
    *raw = cb;
    raw[cb / 2] = 1;
    CHECK(f->m->attributes(f, 2, list, &flags) == 0x80070057, 24);
    CoTaskMemFree(b);
    b = (void *)1;
    CHECK(f->m->parse(f, 0, 0, L"\\\\other\\share\\x", 0, &b, 0) == 0x80004001 && !b, 25);
    CHECK(f->m->parse(f, 0, 0, L"C:\\Inchiki\\..\\x", 0, &b, 0) && !b, 26);
    CHECK(DeleteFileW(path), 27);
    CHECK(f->m->attributes(f, 1, list, &flags) == 0x80070002, 28);
    CoTaskMemFree(a);
    Folder *p = 0;
    for (D i = 0; i < 272; i++) {
        CHECK(!SHGetDesktopFolder(&p) && p && !p->m->drop(p), 29);
    }
}
void start(void) {
    Folder *f = 0, *u = 0, *dupe = 0, *self = 0, *out = 0;
    CHECK(!CoInitializeEx(0, 2), 1);
    CHECK(!SHGetDesktopFolder(&f) && f && f->m, 2);
    CHECK(!f->m->query(f, &unknown, &u) && u, 3);
    CHECK(!f->m->query(f, &folder, &dupe) && dupe, 4);
    CHECK(!dupe->m->query(dupe, &unknown, &self) && self == u, 5);
    CHECK((int)f->m->query(f, &unsupported, &out) < 0 && !out, 6);
    self->m->drop(self);
    dupe->m->drop(dupe);
    u->m->drop(u);
    f->m->add(f);
    f->m->drop(f);
    D flags = 0x20000000;
    D status = f->m->attributes(f, 0, 0, &flags);
    append("attributes=");
    number(status);
    append(" folder=");
    number(!!(flags & 0x20000000));
    append(" activate=");
    status = CoCreateInstance(&cls, 0, 1, &folder, &out);
    number(status);
    if (!status) {
        CHECK(out, 7);
        out->m->drop(out);
    }
    if (private_profile())
        private_test(f);
    f->m->drop(f);
    CoUninitialize();
    finish(0);
}
