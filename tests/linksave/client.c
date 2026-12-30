// Private volume only. The link target is a name, never opened or invoked.
#include "../linkfile/api.h"
API const W *GetCommandLineW(void);
static const W first[] = L"C:\\Inchiki\\案内.lnk";
static const W second[] = L"C:\\Inchiki\\別.lnk";
static const W locked[] = L"C:\\Inchiki\\保護.lnk";
static const W target[] = L"C:\\Inchiki\\Private\\notes.exe";
static const W label[] = L"日本語の案内";
static void check_file(FileLink *p, Link *w, Narrow *a, const W *path, const W *caption) {
    CHECK(!p->v->load(p, path, 0) && p->v->dirty(p) == 1, 21);
    current(p, path, 0);
    W text[260];
    char ansi[260];
    int show;
    CHECK(!w->v->path(w, text, 260, 0, 0) && equal(text, target), 22);
    CHECK(!w->v->desc(w, text, 260) && equal(text, caption), 23);
    CHECK(!a->v->args(a, ansi, 260) && match(ansi, "--label \x93\xfa\x96\x7b"), 24);
    CHECK(!w->v->show(w, &show) && show == 7, 25);
}
static void edit(FileLink *p, Link *w, Narrow *a) {
    CHECK(p->v->save(p, 0, 0) == 0x800300fc, 31);
    CHECK(p->v->save(p, first, 1) == 0x80004005, 32);
    current(p, L"*.lnk", 1);
    CHECK(!w->v->set_path(w, target) && !w->v->set_desc(w, label), 33);
    CHECK(!a->v->set_args(a, "--label \x93\xfa\x96\x7b") && !w->v->set_show(w, 7), 34);
    CHECK(p->v->save(p, L"relative.lnk", 1) == 0x80070057, 35);
    CHECK(!p->v->dirty(p) && !p->v->save(p, first, 1) && p->v->dirty(p) == 1, 36);
    current(p, first, 0);
    CHECK(p->v->save(p, second, 0) == 0x80030005, 37);
    CHECK(!p->v->complete(p, first), 38);
    CHECK(!a->v->set_desc(a, "\x93\xfa\x96\x7b"), 39);
    CHECK(!p->v->save(p, second, 0) && !p->v->dirty(p), 40);
    current(p, first, 0);
    H h = CreateFileW(first, 0x80000000, 0, 0, 3, 0, 0);
    CHECK(h != (H) ~(Q)0, 41);
    CHECK(p->v->save(p, 0, 1) == 0x80070020 && !p->v->dirty(p), 42);
    CHECK(CloseHandle(h), 43);
    current(p, first, 0);
    h = CreateFileW(locked, 0x40000000, 0, 0, 1, 1, 0);
    CHECK(h != (H) ~(Q)0 && CloseHandle(h), 44);
    CHECK(p->v->save(p, locked, 1) == 0x80070005 && !p->v->dirty(p), 45);
    current(p, first, 0);
    check_file(p, w, a, first, label);
    CHECK(!w->v->set_desc(w, L"新") && !p->v->save(p, 0, 0), 46);
    CHECK(p->v->dirty(p) == 1 && !p->v->complete(p, 0), 47);
}
void start(void) {
    const W *arg = GetCommandLineW();
    const W *tail = arg;
    while (*arg) {
        if (*arg++ == ' ')
            tail = arg;
    }
    int write = equal(tail, L"write");
    CHECK(write || equal(tail, L"read"), 10);
    CHECK(!CoInitializeEx(0, 2), 11);
    FileLink *p;
    Link *w;
    Narrow *a;
    CHECK(!CoCreateInstance(&link_class, 0, 1, &file_iid, &p), 12);
    CHECK(!p->v->query(p, &link_iid, &w) && !p->v->query(p, &narrow_iid, &a), 13);
    if (write)
        edit(p, w, a);
    check_file(p, w, a, first, L"新");
    check_file(p, w, a, second, L"日本");
    CHECK(p->v->load(p, locked, 0) == 0x80004005, 14);
    current(p, second, 0);
    a->v->release(a);
    w->v->release(w);
    CHECK(!p->v->release(p), 15);
    CoUninitialize();
    U n;
    CHECK(WriteFile(GetStdHandle(-11), write ? "SAV" : "GET", 3, &n, 0) && n == 3, 16);
    ExitProcess(0);
}
