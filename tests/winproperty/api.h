// Minimal WinRT calls for the self-authored scalar and array clients.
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
    D a;
    W b, c;
    Byte d[8];
} Iid;
typedef struct {
    long long value;
} Time;
typedef struct {
    float x, y;
} Pair;
typedef struct {
    float x, y, w, h;
} Rect;
_Static_assert(sizeof(Iid) == 16 && sizeof(Time) == 8 && sizeof(Pair) == 8 && sizeof(Rect) == 16,
               "ABI");
static const Iid statics = {
    0x629bdbc8, 0xd932, 0x4ff4, {0x96, 0xb9, 0x8d, 0x96, 0xc5, 0xc1, 0xe8, 0x58}};
static const Iid property = {
    0x4bd682dd, 0x7554, 0x40e9, {0x9a, 0x9b, 0x82, 0x65, 0x4e, 0xde, 0x7e, 0x62}};
static const W name[] = L"Windows.Foundation.PropertyValue";
#define LENGTH(p) (sizeof(p) / 2 - 1)
API D RoGetActivationFactory(Q, const Iid *, Q *);
typedef D (*Query)(Q, const Iid *, Q *);
typedef D (*Release)(Q);
typedef D (*Read)(Q, void *);
#define CALL(obj, slot, type) ((type)(*(Q **)(obj))[slot])
static void release(Q obj) {
    CHECK(obj, 1);
    CALL(obj, 2, Release)(obj);
}
static Q factory(void) {
    Q ref = 0, make = 0;
    Header header;
    CHECK(!RoInitialize(1), 2);
    CHECK(!WindowsCreateStringReference(name, LENGTH(name), &header, &ref), 3);
    CHECK(!RoGetActivationFactory(ref, &statics, &make) && make, 4);
    CHECK(!WindowsDeleteString(ref), 5);
    return make;
}
static Q value(Q obj, D expected, Byte numeric) {
    Q p = 0;
    CHECK(obj && !CALL(obj, 0, Query)(obj, &property, &p) && p, 6);
    release(obj);
    D type = ~0u;
    Byte bytes[4] = {2, 11, 22, 33};
    CHECK(!CALL(p, 6, Read)(p, &type) && type == expected, 7);
    CHECK(!CALL(p, 7, Read)(p, bytes) && bytes[0] == numeric && bytes[1] == 11 && bytes[2] == 22 &&
              bytes[3] == 33,
          8);
    return p;
}
static int same(const void *a, const void *b, D n) {
    const Byte *left = a, *right = b;
    for (D i = 0; i < n; i++)
        if (left[i] != right[i])
            return 0;
    return 1;
}
static void field(D v) {
    if (pos)
        append(",");
    number(v);
}
