#include "api.h"
API H GetModuleHandleW(const unsigned short *);
API H GetProcAddress(H, const char *);
static void query(Stream *s, Iid iid) {
    Stream *r = 0;
    note(s->v->query(s, &iid, &r));
    note(r == s);
    if (r)
        r->v->drop(r);
}
void start(void) {
    H dll = GetModuleHandleW(L"shlwapi.dll");
    CHECK(dll, 20);
    H named = GetProcAddress(dll, "SHCreateMemStream");
    note(named && GetProcAddress(dll, (const char *)12) == named);
    Byte data[7] = {'a', 'b', 'c', 0, 'd', 'e', 'f'};
    Stream *s = SHCreateMemStream(data, sizeof data);
    CHECK(s, 21);
    data[1] = '!';
    const Q tail = 0x46000000000000c0ull;
    query(s, (Iid){0, tail});
    query(s, (Iid){12, tail});
    query(s, (Iid){0x11ce2a1c0c733a30ull, 0x3d774400aa00e5adull});
    query(s, (Iid){0x91919191, tail});
    location(s);
    length(s);
    sample(s, 2);
    Stream *c = 0;
    note(s->v->clone(s, &c));
    CHECK(c, 22);
    note(c != s);
    location(c);
    sample(c, 3);
    location(s);
    U written = 0;
    note(s->v->write(s, "X\0Y", 3, &written));
    note(written);
    location(s);
    location(c);
    note(c->v->seek(c, 0, 0, 0));
    sample(c, 7);
    note(s->v->seek(s, -2, 2, 0));
    sample(s, 2);
    sample(s, 1);
    length(s);
    s->v->drop(s);
    note(c->v->seek(c, 0, 0, 0));
    sample(c, 7);
    c->v->drop(c);
    Stream *empty = SHCreateMemStream(0, 0);
    CHECK(empty, 23);
    length(empty);
    sample(empty, 1);
    note(empty->v->write(empty, "japan", 5, 0));
    length(empty);
    note(empty->v->seek(empty, 0, 0, 0));
    Byte bytes[5];
    note(empty->v->read(empty, bytes, 5, 0));
    for (U i = 0; i < 5; i++)
        note(bytes[i]);
    empty->v->drop(empty);
    finish();
}
