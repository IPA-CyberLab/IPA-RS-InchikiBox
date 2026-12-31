// Open two local files written by our test MSI. Never invoke a target.
// This fixture is limited to the runtime's own volume and CP932 profile.
#include "api.h"
static const W launch[] = L"C:\\Inchiki\\Programs\\Launch utility.lnk";
static const W login[] = L"C:\\Inchiki\\StartUp\\Startup.lnk";
#ifndef BADGE_FILE
#define BADGE_FILE "Badge.ico"
#endif
static const W badge[] = L"C:\\Inchiki\\Installer\\" BADGE_FILE;
#ifndef LINK_PROGRAM
#define LINK_PROGRAM "job.exe"
#endif
#ifndef LINK_OPTIONS
#define LINK_OPTIONS (startup ? "--instance" : "")
#endif
static const W target[] = L"C:\\Inchiki\\GuestApp\\" LINK_PROGRAM;
static void read_link(FileLink *p, Link *w, Narrow *a, int startup) {
    const W *name = startup ? login : launch;
    CHECK(!p->v->load(p, name, startup ? 0x20 : 0) && p->v->dirty(p) == 1, 21);
    current(p, name, 0);
    W buf[260];
    char raw[260];
    int index = 99;
    CHECK(!w->v->path(w, buf, 260, 0, 0) && equal(buf, target), 22);
    CHECK(!a->v->path(a, raw, 260, 0, 4) && match(raw, "C:\\Inchiki\\GuestApp\\" LINK_PROGRAM), 23);
    CHECK(!w->v->desc(w, buf, 260) && equal(buf, startup ? L"" : L"Guest utility"), 24);
    CHECK(!a->v->args(a, raw, 260) && match(raw, LINK_OPTIONS), 25);
    CHECK(!w->v->dir(w, buf, 260) && equal(buf, L"C:\\Inchiki\\GuestApp"), 26);
    CHECK(!a->v->icon(a, raw, 260, &index) && !index &&
              match(raw, "C:\\Inchiki\\Installer\\" BADGE_FILE),
          27);
    CHECK(!w->v->show(w, &index) && index == (startup ? 7 : 1), 28);
    CHECK(!a->v->set_desc(a, "\x93\xfa\x96\x7b") && !p->v->dirty(p), 29);
    CHECK(!w->v->desc(w, buf, 260) && equal(buf, L"日本"), 30);
    CHECK(!w->v->set_args(w, L"--label 日本"), 31);
    CHECK(!a->v->args(a, raw, 260) && match(raw, "--label \x93\xfa\x96\x7b"), 32);
    raw[2] = '!';
    CHECK(!a->v->desc(a, raw, 2) && !raw[0] && raw[2] == '!', 33);
    raw[3] = '!';
    CHECK(!a->v->desc(a, raw, 3) && match(raw, "\x93\xfa") && raw[3] == '!', 34);
    // An unrelated file and an unsupported access mode must not replace
    // any previously committed fields or reset the in-memory edit.
    CHECK(p->v->load(p, badge, 0) == 0x80004005 && !p->v->dirty(p), 35);
    CHECK(p->v->load(p, name, 1) == 0x800300ff, 36);
    CHECK(p->v->load(p, L"C:\\Inchiki\\NoSuch.lnk", 0) == 0x80070002, 37);
    CHECK(p->v->load(p, L"relative.lnk", 0) == 0x80070057, 38);
    CHECK(!w->v->desc(w, buf, 260) && equal(buf, L"日本"), 39);
    current(p, name, 0);
    H handle = CreateFileW(name, 0x80000000, 0, 0, 3, 0, 0);
    CHECK(handle != (H) ~(Q)0, 40);
    CHECK(p->v->load(p, name, 0x40) == 0x80070020 && !p->v->dirty(p), 41);
    CHECK(CloseHandle(handle), 42);
    CHECK(!p->v->load(p, name, 0x10) && p->v->dirty(p) == 1, 43);
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 10);
    FileLink *p;
    CHECK(!CoCreateInstance(&link_class, 0, 1, &file_iid, &p), 11);
    current(p, L"*.lnk", 1);
    Link *w;
    Narrow *a;
    CHECK(!p->v->query(p, &link_iid, &w) && !p->v->query(p, &narrow_iid, &a), 12);
    read_link(p, w, a, 0);
    read_link(p, w, a, 1);
    Link *wa, *wb;
    CHECK(!w->v->query(w, &identity_iid, &wa) && !a->v->query(a, &identity_iid, &wb) && wa == wb,
          13);
    wa->v->release(wa);
    wb->v->release(wb);
    a->v->release(a);
    w->v->release(w);
    CHECK(!p->v->release(p), 14);
    CoUninitialize();
    U n;
    CHECK(WriteFile(GetStdHandle(-11), "AW2", 3, &n, 0) && n == 3, 15);
    ExitProcess(0);
}
