// Limits of this runtime only. No native baseline for the local quotas.
#include "../memstream/api.h"
static U write_shared(H arg) {
    Stream *s = arg;
    U wrote;
    CHECK(!s->v->seek(s, 4095, 0, 0), 41);
    CHECK(!s->v->write(s, "ABCD", 4, &wrote) && wrote == 4, 42);
    s->v->drop(s);
    return 47;
}
static void pages(void) {
    Stream *s = SHCreateMemStream("hi", 2), *t;
    CHECK(s && !s->v->clone(s, &t), 15);
    H h = CreateThread(0, 0, write_shared, t, 0, 0);
    CHECK(h && WaitForSingleObject(h, 3000) == 0, 16);
    U status;
    CHECK(GetExitCodeThread(h, &status) && status == 47, 17);
    drop(h);
    Byte buf[8];
    U n;
    CHECK(!s->v->read(s, buf, 4, &n) && n == 4 && buf[0] == 'h' && buf[1] == 'i' && !buf[2] &&
              !buf[3],
          18);
    CHECK(!s->v->seek(s, 4094, 0, 0), 19);
    CHECK(!s->v->read(s, buf, 8, &n) && n == 5 && !buf[0] && buf[1] == 'A' && buf[4] == 'D', 20);
    CHECK(!s->v->resize(s, 1) && !s->v->resize(s, 65536), 21);
    CHECK(!s->v->seek(s, 4094, 0, 0) && !s->v->read(s, buf, 8, &n), 22);
    for (U i = 0; i < 8; i++)
        CHECK(!buf[i], 23);
    CHECK(!s->v->seek(s, 65535, 0, 0), 24);
    CHECK(s->v->write(s, "ab", 2, &n) == 0x80030070 && !n, 25);
    Q position;
    CHECK(!s->v->seek(s, 0, 1, &position) && position == 65535, 26);
    CHECK(s->v->resize(s, 0x100000001ull) == 0x80030001, 27);
    CHECK(s->v->seek(s, 0x100000000ull, 1, 0) == 0x80030001, 28);
    CHECK(!s->v->read(s, buf, 1, &n) && n == 1 && !buf[0], 29);
    CHECK(!s->v->drop(s), 30);
}
static void partial(void) {
    Stream *s = SHCreateMemStream("abc", 3), *dst = SHCreateMemStream(0, 0);
    CHECK(s && dst, 51);
    U got = 0;
    char b[4] = {0, 0, 0, '!'};
    CHECK(!s->v->read(s, b, 4, &got) && got == 3 && b[2] == 'c' && b[3] == '!', 52);
    CHECK(s->v->read(s, b, 1, &got) == 1 && !got, 53);
    CHECK(s->v->seek(s, 0, 7, 0) == 0x80030057 && s->v->seek(s, -4, 1, 0) == 0x80030001, 54);
    Q pos = 0, read = 0, wrote = 0;
    CHECK(!s->v->seek(s, -1, 1, &pos) && pos == 2, 55);
    CHECK(!s->v->copy(s, dst, 2, &read, &wrote) && read == 1 && wrote == 1, 56);
    CHECK(!dst->v->seek(dst, 0, 0, 0) && !dst->v->read(dst, b, 4, &got) && got == 1 && b[0] == 'c',
          57);
    CHECK(!dst->v->drop(dst) && !s->v->drop(s), 58);
}
static void capacity(void) {
    Stream *a[16];
    CHECK(!SHCreateMemStream(0, 1), 31);
    for (U i = 0; i < 16; i++)
        CHECK((a[i] = SHCreateMemStream("s", 1)), 32);
    CHECK(!SHCreateMemStream(0, 0), 34);
    Stream *c;
    CHECK(!a[0]->v->clone(a[0], &c), 35);
    CHECK(!a[0]->v->drop(a[0]) && !SHCreateMemStream(0, 0), 36);
    CHECK(!c->v->drop(c), 37);
    a[0] = SHCreateMemStream(0, 0);
    CHECK(a[0], 38);
    for (U i = 0; i < 16; i++)
        CHECK(!a[i]->v->drop(a[i]), 39);
}
void start(void) {
    for (U i = 0; i < 18; i++)
        capacity();
    pages();
    partial();
    U n;
    CHECK(WriteFile(GetStdHandle(-11), "MEM", 3, &n, 0) && n == 3, 40);
    ExitProcess(0);
}
