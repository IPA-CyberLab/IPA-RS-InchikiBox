// Original declarations for the 64-bit Windows ABI. Every DC belongs to
// a private bitmap. No capture from the system desktop.
#include "../raster/api.h"
typedef unsigned char Byte;
typedef struct {
    int x, y;
} Point;
typedef struct {
    Byte op, flags, opacity, format;
} Blend;
typedef struct {
    int x, y;
    W red, green, blue, alpha;
} Vertex;
_Static_assert(sizeof(Blend) == 4 && sizeof(Vertex) == 16 && sizeof(Point) == 8, "layout");
API int GetStretchBltMode(H);
API int SetStretchBltMode(H, int);
API int SetBrushOrgEx(H, int, int, Point *);
API int GetBrushOrgEx(H, Point *);
#define TRANSFER(name, type) API int name(H, int, int, int, int, H, int, int, int, int, type)
TRANSFER(StretchBlt, U);
TRANSFER(TransparentBlt, U);
TRANSFER(GdiTransparentBlt, U);
TRANSFER(AlphaBlend, Blend);
TRANSFER(GdiAlphaBlend, Blend);
API int GradientFill(H, Vertex *, U, U *, U, U);
API int GdiGradientFill(H, Vertex *, U, U *, U, U);

typedef struct {
    H dc, bm, old;
    Byte *data;
    U bytes, w, height, pitch;
    int top;
} Canvas;
static Canvas dst, src;
static U observations[96], used;
static inline void note(U value) {
    CHECK(used < 95, 90);
    observations[used++] = value;
}
#define OBS(call)                                                                                  \
    do {                                                                                           \
        SetLastError(0x12345678);                                                                  \
        U result = (call);                                                                         \
        U error = GetLastError();                                                                  \
        note(result);                                                                              \
        note(error);                                                                               \
    } while (0)
static inline void init(Canvas *p, int w, int h, U bits) {
    Header header = {40, w, h, 1, bits, 0, 0, 0, 0, 0, 0};
    p->w = w;
    p->height = h < 0 ? -h : h;
    p->top = h < 0;
    p->bytes = bits / 8;
    p->pitch = (p->bytes * w + 3) & ~3u;
    p->dc = CreateCompatibleDC(0);
    CHECK(p->dc, 10);
    p->bm = CreateDIBSection(p->dc, &header, 0, (void **)&p->data, 0, 0);
    CHECK(p->bm && p->data, 11);
    p->old = SelectObject(p->dc, p->bm);
    CHECK(p->old, 12);
}
static inline Byte *address(const Canvas *p, U x, U y) {
    CHECK(x < p->w && y < p->height, 13);
    return p->data + (p->top ? y : p->height - 1 - y) * p->pitch + x * p->bytes;
}
static inline void put(Canvas *p, U x, U y, U value) {
    Byte *a = address(p, x, y);
    for (U i = 0; i < p->bytes; i++) {
        a[i] = value;
        value >>= 8;
    }
}
static inline U get(const Canvas *p, U x, U y) {
    Byte *a = address(p, x, y);
    U value = 0;
    for (U i = p->bytes; i; --i)
        value = (value << 8) | a[i - 1];
    return value;
}
static inline void flush(void) {
    CHECK(GdiFlush(), 14);
}
static inline void clear(Canvas *p, U raw) {
    flush();
    for (U y = 0; y < p->height; y++)
        for (U x = 0; x < p->w; x++)
            put(p, x, y, raw);
}
static inline void dump(const Canvas *p) {
    flush();
    for (U y = 0; y < p->height; y++)
        for (U x = 0; x < p->w; x++)
            note(get(p, x, y));
}
static inline void numbered(Canvas *p) {
    flush();
    for (U i = 0; i < p->w * p->height; i++)
        put(p, i % p->w, i / p->w, (i + 1) * 0x01010101u);
}
static inline void setup(int dw, int dh, int sw, int sh) {
    init(&dst, dw, dh, 32);
    init(&src, sw, sh, 32);
    clear(&dst, 0xf1234567);
    numbered(&src);
}
static inline void close_dc(Canvas *p) {
    if (!p->dc)
        return;
    CHECK(SelectObject(p->dc, p->old) == p->bm, 15);
    CHECK(DeleteObject(p->bm), 16);
    CHECK(DeleteDC(p->dc), 17);
}
static inline void finish(void) {
    flush();
    close_dc(&dst);
    close_dc(&src);
    observations[95] = used;
    U out;
    CHECK(WriteFile(GetStdHandle(-11), observations, sizeof observations, &out, 0) &&
              out == sizeof observations,
          18);
    ExitProcess(0);
}
#define D dst.dc
#define S src.dc
#define SCALE(dx, dy, dw, dh, sx, sy, sw, sh) StretchBlt(D, dx, dy, dw, dh, S, sx, sy, sw, sh, Copy)
