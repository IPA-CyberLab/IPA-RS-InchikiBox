// Exercise owned memory, two live references, a shared stream buffer
// and an independent copy. Never report pointers or use a closed view.
#include "../winstring/api.h"
#define CHECK(c, e)                                                                                \
    do {                                                                                           \
        if (!(c))                                                                                  \
            ExitProcess(e);                                                                        \
    } while (0)
API int WriteFile(Q, const void *, D, D *, void *);
#include "../msipkg/report.h"
typedef unsigned char Byte;
typedef struct {
    D x;
    W y, z;
    Byte rest[8];
} Iid;
#define CALL(p, s, T) ((T)(*(Q **)(p))[s])
#define LENGTH(a) (sizeof(a) / 2 - 1)
API D RoGetActivationFactory(Q, const Iid *, Q *);
typedef D (*Query)(Q, const Iid *, Q *);
typedef D (*Unary)(Q);
typedef D (*Create)(Q, D, Q *);
typedef D (*Get)(Q, Q *);
typedef D (*Convert)(Q, Q, Q *);
typedef D (*Read)(Q, D *);
typedef D (*Put)(Q, D);
typedef D (*Bytes)(Q, Byte **);
typedef D (*Memory)(Q, Byte **, D *);
static const W stream[] = L"Windows.Storage.Streams.Buffer";
static const W memory[] = L"Windows.Foundation.MemoryBuffer";
static const Iid bufferFactory = {
    0x71af914d, 0xc10f, 0x484b, {0xbc, 0x50, 0x14, 0xbc, 0x62, 0x3b, 0x3a, 0x27}};
static const Iid bytes = {
    0x905a0fef, 0xbc53, 0x11df, {0x8c, 0x49, 0, 0x1e, 0x4f, 0xc6, 0x86, 0xda}};
static const Iid statics = {
    0xe901e65b, 0xd716, 0x475a, {0xa9, 0x0a, 0xaf, 0x72, 0x29, 0xb1, 0xe7, 0x41}};
static const Iid memoryFactory = {
    0xfbc4dd2b, 0x245b, 0x11e4, {0xaf, 0x98, 0x68, 0x94, 0x23, 0x26, 0x0c, 0xf8}};
static const Iid access = {
    0x5b0d3235, 0x4dba, 0x4d44, {0x86, 0x5e, 0x8f, 0x1d, 0x0e, 0x4f, 0xd0, 0x4d}};
static const Iid closable = {
    0x30d5a829, 0x7fa4, 0x4026, {0x83, 0xbb, 0xd7, 0x5b, 0xae, 0x4e, 0xa9, 0x9e}};
static void field(D v) {
    if (pos)
        append(",");
    number(v);
}
static void release(Q p) {
    CHECK(p, 1);
    CALL(p, 2, Unary)(p);
}
static Q factory(const W *s, D n, const Iid *id) {
    Q ref = 0, obj = 0;
    Header header;
    CHECK(!WindowsCreateStringReference(s, n, &header, &ref) && matches(ref, s, n), 2);
    CHECK(!RoGetActivationFactory(ref, id, &obj) && obj, 3);
    CHECK(!WindowsDeleteString(ref), 4);
    return obj;
}
static Q query(Q p, const Iid *id) {
    Q v = 0;
    CHECK(!CALL(p, 0, Query)(p, id, &v) && v, 5);
    return v;
}
static D close(Q p) {
    Q c = query(p, &closable);
    D hr = CALL(c, 6, Unary)(c);
    release(c);
    return hr;
}
static D read(Q p, D slot) {
    D n = ~0u;
    CHECK(!CALL(p, slot, Read)(p, &n), 6);
    return n;
}
static Q create(Q p, D n) {
    Q b = 0;
    CHECK(!CALL(p, 6, Create)(p, n, &b) && b, 7);
    return b;
}
static Q view(Q b) {
    Q p = 0;
    CHECK(!CALL(b, 6, Get)(b, &p) && p, 8);
    return p;
}
static Byte *data(Q ref, D n) {
    Q v = query(ref, &access);
    D size = ~0u;
    Byte *ptr = 0;
    CHECK(!CALL(v, 3, Memory)(v, &ptr, &size) && ptr && size == n, 9);
    release(v);
    return ptr;
}
static void status(Q ref) {
    D n = 99;
    field(CALL(ref, 6, Read)(ref, &n));
    field(n);
    Q v = query(ref, &access);
    n = 99;
    Byte *ptr = 0;
    field(CALL(v, 3, Memory)(v, &ptr, &n));
    field(n);
    field(!!ptr);
    release(v);
}
static void lifetime(Q make) {
    Q m = create(make, 32), a = view(m), b = view(m);
    CHECK(read(a, 6) == 32 && read(b, 6) == 32, 10);
    Byte *p = data(a, 32), *q = data(b, 32);
    for (D j = 0; j < 32; j++)
        p[j] = j * 3 + 1;
    for (D j = 0; j < 32; j++)
        CHECK(q[j] == j * 3 + 1, 11);
    field(close(a));
    status(a);
    field(close(a));
    release(a);
    CHECK(data(b, 32)[13] == 40, 12);
    field(close(m));
    status(b);
    Q more = 0;
    D hr = CALL(m, 6, Get)(m, &more);
    field(hr);
    field(!!more);
    if (!hr && more)
        release(more);
    field(close(m));
    field(close(b));
    release(m);
    release(b);
}
static void convert(Q make, Q functions) {
    Q src = create(make, 19);
    CHECK(!CALL(src, 8, Put)(src, 6), 13);
    Q srcAccess = query(src, &bytes);
    Byte *p = 0;
    CHECK(!CALL(srcAccess, 3, Bytes)(srcAccess, &p) && p, 14);
    for (D i = 0; i < 6; i++)
        p[i] = 31 + i;
    Q memory = 0;
    CHECK(!CALL(functions, 7, Convert)(functions, src, &memory) && memory, 15);
    Q r = view(memory);
    D n = read(r, 6);
    field(n);
    CHECK(n >= 6 && n <= 19, 16);
    Byte *q = data(r, n);
    field(p == q);
    CHECK(q[4] == 35, 17);
    q[4] = 55;
    CHECK(p[4] == 55, 18);
    CHECK(!CALL(src, 8, Put)(src, 9), 19);
    field(read(r, 6));
    Q copy = 0;
    CHECK(!CALL(functions, 6, Convert)(functions, memory, &copy) && copy, 20);
    field(read(copy, 6));
    field(read(copy, 7));
    Q other = query(copy, &bytes);
    Byte *copied = 0;
    CHECK(!CALL(other, 3, Bytes)(other, &copied) && copied && copied[4] == 55, 21);
    q[4] = 11;
    CHECK(copied[4] == 55 && p[4] == 11, 22);
    release(srcAccess);
    release(src);
    CHECK(data(r, n)[4] == 11, 23);
    field(close(r));
    release(r);
    field(close(memory));
    Q after = 0;
    D hr = CALL(functions, 6, Convert)(functions, memory, &after);
    field(hr);
    field(!!after);
    if (!hr && after)
        release(after);
    release(memory);
    CHECK(copied[4] == 55, 24);
    release(other);
    release(copy);
}
void start(void) {
    CHECK(!RoInitialize(1), 25);
    Q mf = factory(memory, LENGTH(memory), &memoryFactory);
    Q bf = factory(stream, LENGTH(stream), &bufferFactory);
    Q functions = query(bf, &statics);
    Q empty = 0;
    D hr = CALL(mf, 6, Create)(mf, 0, &empty);
    field(hr);
    field(!!empty);
    if (!hr && empty)
        release(empty);
    lifetime(mf);
    convert(bf, functions);
    release(functions);
    release(mf);
    release(bf);
    RoUninitialize();
    finish(0);
}
