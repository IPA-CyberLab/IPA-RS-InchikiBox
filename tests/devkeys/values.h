// Independent Windows declarations for the synthetic bus. GUID fields
// are integers in the PE, including on Windows ARM64.
typedef struct {
    U a;
    W b, c;
    B tail[8];
    U id;
} Property;
_Static_assert(sizeof(Property) == 20 && __builtin_offsetof(Property, id) == 16, "DEVPROPKEY");
typedef struct {
    Property key;
    U type;
    const B *data;
    U size;
} Record;
#define KEY(n)                                                                                     \
    { 0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}, n }
#define INSTANCE                                                                                   \
    { 0x78c34fc8, 0x104a, 0x4aca, {0x9e, 0xa4, 0x52, 0x4d, 0x52, 0x99, 0x6e, 0x57}, 256 }
#define NAME_KEY                                                                                   \
    { 0xb725f130, 0x47ef, 0x101a, {0xa5, 0xf1, 2, 0x60, 0x8c, 0x9e, 0xeb, 0xac}, 10 }
#define PARENT_KEY                                                                                 \
    { 0x4340a6c5, 0x93fa, 0x4706, {0x97, 0x2c, 0x7b, 0x64, 0x80, 8, 0xa5, 0xa7}, 8 }
#define VAL(k, t, d)                                                                               \
    { k, t, (const B *)(d), sizeof(d) }
static const B class_bytes[] = {0x75, 0x6f, 0x7a, 0x40, 0xe0, 0x92, 0x75, 0x4c,
                                0xb1, 0xcd, 0xbe, 0x56, 0x29, 0x41, 0x26, 0xd7};
static const B exclusive[] = {0xff};
static const U kind[] = {0x22}, characteristics[] = {0x100};
static const W parent_name[] = L"HTREE\\ROOT\\0";
static const Record bus[] = {
    VAL(KEY(2), 18, L"InchikiBox 仮想メモリ装置"),
    VAL(KEY(3), 0x2012, L"ROOT\\INCHIKI\0"),
    VAL(KEY(4), 0x2012, L"INCHIKI\\Memory\0INCHIKI\\Virtual\0"),
    VAL(KEY(9), 18, L"InchikiBox"),
    VAL(KEY(10), 13, class_bytes),
    VAL(KEY(13), 18, L"InchikiBox"),
    VAL(KEY(14), 18, L"仮想メモリ装置 0"),
    VAL(KEY(15), 18, L"仮想バス 0"),
    VAL(KEY(24), 18, L"ROOT"),
    VAL(KEY(27), 7, kind),
    VAL(KEY(28), 17, exclusive),
    VAL(KEY(29), 7, characteristics),
    VAL(INSTANCE, 18, L"ROOT\\INCHIKI\\0000"),
    VAL(PARENT_KEY, 18, parent_name),
    VAL(NAME_KEY, 18, L"仮想メモリ装置 0"),
};
enum { Keys = sizeof bus / sizeof *bus };
static const Property absent = KEY(80), invalid = KEY(1);
static int match(const void *a, const void *b, U n) {
    const B *p = a, *q = b;
    for (U i = 0; i < n; ++i)
        if (p[i] != q[i])
            return 0;
    return 1;
}
