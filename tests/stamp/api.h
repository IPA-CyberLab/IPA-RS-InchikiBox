// A tiny bitmap editor. The drawing functions use Win32 ABI types only.
#include "../form/api.h"
typedef unsigned char Byte;
typedef struct {
    U size;
    int width, height;
    W planes, bits;
    U compression, bytes, x, y, used, important;
} Dib;
typedef struct {
    int x, y;
    W red, green, blue, alpha;
} Vertex;
typedef struct {
    Byte op, flags, opacity, format;
} Blend;
_Static_assert(sizeof(Dib) == 40 && sizeof(Vertex) == 16 && sizeof(Blend) == 4, "GDI ABI");
API const W *GetCommandLineW(void);
API int InvalidateRect(H, const Rect *, int);
API H SetCapture(H);
API H GetCapture(void);
API int ReleaseCapture(void);
API H CreateCompatibleDC(H);
API int DeleteDC(H);
API H SelectObject(H, H);
API H CreateDIBSection(H, const Dib *, U, void **, H, U);
API int GdiFlush(void);
API int SetStretchBltMode(H, int);
API int StretchBlt(H, int, int, int, int, H, int, int, int, int, U);
API int TransparentBlt(H, int, int, int, int, H, int, int, int, int, U);
API int AlphaBlend(H, int, int, int, int, H, int, int, int, int, Blend);
API int GradientFill(H, Vertex *, U, U *, U, U);

#define DESK L"絵工房 " HERE
#define RECEIVER L"絵工房 " OTHER
#define ImagePath (compact ? L"絵見本.bmp" : HERE L"絵.bmp")
enum {
    Columns = 16,
    Rows = 12,
    Pixels = Columns * Rows,
    Bytes = 54 + 3 * Pixels,
    Left = 20,
    Top = 64,
    Cell = 16,
    Colors = 8,
    Paper = 0xfffbef,
    Kind = 0x53424d50,
    SourceCopy = 0xcc0020
};
static const U palette[Colors] = {Paper,    0x233752, 0x22655e, 0x77cbb4,
                                  0xf5c65c, 0xdc5f48, 0xf6b49b, 0x6e94bd};
typedef struct {
    H dc, handle, old;
    U *color;
} Sheet;
static Sheet page, mail;
static U before[Pixels], selected = 5;
static int can_undo, compact, available, live;
static H window;
static const W *status;
static void open_sheet(Sheet *p) {
    Dib info = {40, Columns, -Rows, 1, 32, 0, 0, 0, 0, 0, 0};
    p->dc = CreateCompatibleDC(0);
    CHECK(p->dc, 10);
    p->handle = CreateDIBSection(p->dc, &info, 0, (void **)&p->color, 0, 0);
    CHECK(p->handle && p->color, 11);
    p->old = SelectObject(p->dc, p->handle);
    CHECK(p->old, 12);
}
static void close_sheet(Sheet *p) {
    CHECK(SelectObject(p->dc, p->old) == p->handle, 13);
    CHECK(DeleteObject(p->handle) && DeleteDC(p->dc), 14);
}
static void start_image(void) {
    // Hand drawn on a 16 by 12 grid. A mountain in the morning and
    // a train by the water use the same palette.
#ifdef _M_ARM64
    static const char design[Rows][Columns + 1] = {
        "0000000000000000", "0000000000004400", "0000000000004400", "0000000000000000",
        "0055555555555000", "0500550055005500", "0500550055005000", "0555555555555000",
        "0011000000110000", "2222222222222222", "3333337733333333", "7777733333377777"};
#else
    static const char design[Rows][Columns + 1] = {
        "0000000000000000", "0055500000000000", "0055500001100000", "0055500010010000",
        "0000000100001000", "0000001770077100", "0000017777777710", "0022177777777771",
        "2222223333322222", "3333333333333333", "7777733377777333", "3333333333333333"};
#endif
    for (U y = 0; y < Rows; y++)
        for (U x = 0; x < Columns; x++) {
            U c = (U)(design[y][x] - '0');
            CHECK(c < Colors, 15);
            page.color[y * Columns + x] = palette[c];
        }
}
