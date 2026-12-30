// Runtime limits, transactional reads and nonzero stream offsets.
#include "../linkedit/api.h"
static void limits(void) {
    Link *held[16], *more;
    for (U i = 0; i < 16; i++)
        CHECK(!CoCreateInstance(&link_class, 0, 1, &link_iid, &held[i]) && held[i], 31);
    Persist *p;
    CHECK(!held[0]->v->query(held[0], &persist_iid, &p) && held[0]->v->release(held[0]) == 1, 32);
    more = (Link *)1;
    CHECK(CoCreateInstance(&link_class, 0, 1, &link_iid, &more) == 0x8007000e && !more, 33);
    CHECK(!p->v->release(p), 34);
    CHECK(!CoCreateInstance(&link_class, 0, 1, &link_iid, &held[0]), 35);
    for (U i = 0; i < 16; i++)
        CHECK(!held[i]->v->release(held[i]), 36);
}
static void transfer(void) {
    Stream *s = SHCreateMemStream("abc", 3);
    Link *l;
    CHECK(s && !CoCreateInstance(&link_class, 0, 1, &link_iid, &l), 40);
    Persist *p;
    CHECK(!l->v->query(l, &persist_iid, &p), 41);
    CHECK(!l->v->set_path(l, L"C:\\Inchiki\\note.exe") && !l->v->set_desc(l, L"最初") &&
              !p->v->dirty(p),
          42);
    CHECK(!s->v->seek(s, 65535, 0, 0) && p->v->save(p, s, 1) == 0x80030070, 43);
    Q pos;
    CHECK(!p->v->dirty(p) && !s->v->seek(s, 0, 1, &pos) && pos == 65535, 44);
    CHECK(!s->v->seek(s, 3, 0, 0) && !p->v->save(p, s, 1) && p->v->dirty(p) == 1, 45);
    Q second;
    CHECK(!s->v->seek(s, 0, 1, &second) && second > 3, 46);
    CHECK(!l->v->set_desc(l, L"最後") && !p->v->save(p, s, 0) && !p->v->dirty(p), 47);
    CHECK(!s->v->seek(s, 0, 0, 0), 48);
    char prefix[3];
    CHECK(!s->v->read(s, prefix, 3, 0) && prefix[0] == 'a' && prefix[1] == 'b' && prefix[2] == 'c',
          49);
    CHECK(!p->v->load(p, s) && p->v->dirty(p) == 1, 50);
    W text[260];
    CHECK(!l->v->desc(l, text, 260) && equal(text, L"最初"), 51);
    CHECK(!s->v->seek(s, 0, 1, &pos) && pos == second && !p->v->load(p, s), 52);
    CHECK(!l->v->desc(l, text, 260) && equal(text, L"最後"), 53);
    CHECK(!l->v->set_desc(l, L"未保存"), 54);
    CHECK(!s->v->resize(s, second - 1) && !s->v->seek(s, 3, 0, 0) && p->v->load(p, s) == 0x80004005,
          55);
    CHECK(!p->v->dirty(p) && !l->v->desc(l, text, 260) && equal(text, L"未保存"), 56);
    CHECK(!s->v->seek(s, 0, 1, &pos) && pos == 3, 57);
    CHECK(l->v->set_path(l, L"C:\\..\\bad.exe") == 0x80070057, 58);
    CHECK(!l->v->path(l, text, 260, 0, 4) && equal(text, L"C:\\Inchiki\\note.exe"), 59);
    CHECK(l->v->release(l) == 1 && !p->v->release(p) && !s->v->drop(s), 60);
}
void start(void) {
    CHECK(!CoInitializeEx(0, 2), 20);
    for (U i = 0; i < 10; i++)
        limits();
    transfer();
    CoUninitialize();
    U n;
    CHECK(WriteFile(GetStdHandle(-11), "LNK", 3, &n, 0) && n == 3, 61);
    ExitProcess(0);
}
