// Shared memory buffer ABI for the two self-authored clients.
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
static const W memory[] = L"Windows.Foundation.MemoryBuffer";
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
