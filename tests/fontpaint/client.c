// Private monochrome font samples on a 32-bit top-down DIB. This PE is
// tested only with the project's own IB16 raster and Japanese code page.
#include "../fontapi/api.h"
typedef struct {
    U size;
    int width, height;
    W planes, bits;
    U compression, bytes, x, y, used, important;
} Header;
typedef struct {
    int left, top, right, bottom;
} Rect;
API U GetLastError(void);
API H CreateDIBSection(H, const Header *, U, void **, H, U);
API U SetTextColor(H, U);
API U SetBkColor(H, U);
API int SetBkMode(H, int);
API int TextOutW(H, int, int, const W *, int);
API int TextOutA(H, int, int, const char *, int);
API int DrawTextW(H, const W *, int, Rect *, U);
API int DrawTextA(H, const char *, int, Rect *, U);
static const char narrow[] = "A\x93\xfa\x96\x7b";
static const W wide[] = L"A日本";
static void size(H dc, int width, int height, int half, int full) {
    Point a, w;
    U m[15];
    CHECK(GetTextMetricsW(dc, m), 10);
    CHECK((int)m[0] == height && m[0] == m[1] + m[2] && (int)m[5] == half && (int)m[6] == full, 11);
    CHECK(GetTextExtentPoint32A(dc, narrow, 5, &a) && a.x == width && a.y == height, 12);
    CHECK(GetTextExtentPoint32W(dc, wide, 3, &w) && w.x == width && w.y == height, 13);
    Rect r = {7, 6, 150, 140};
    CHECK(DrawTextW(dc, wide, 3, &r, 0x420) == height && r.right == 7 + width &&
              r.bottom == 6 + height,
          14);
    r = (Rect){0, 0, 100, 101};
    CHECK(DrawTextW(dc, L"A\n日", 3, &r, 0x400) == 2 * height && r.right == full &&
              r.bottom == 2 * height,
          15);
}
static void verify_names(H dc, H font) {
    WideFont w;
    AnsiFont a;
    CHECK(GetObjectW(font, sizeof w, &w) == 92 && w.name[0] == 0x65e5 && w.name[1] == 0x672c &&
              !w.name[2],
          16);
    CHECK(GetObjectA(font, sizeof a, &a) == 60 && (Byte)a.name[0] == 0x93 &&
              (Byte)a.name[1] == 0xfa && (Byte)a.name[2] == 0x96 && (Byte)a.name[3] == 0x7b &&
              !a.name[4],
          17);
    W face[6] = {0, 0, 0, 0, 0, 55};
    CHECK(GetTextFaceW(dc, 0, 0) == 5 && GetTextFaceW(dc, 6, face) == 5 && face[0] == 'I' &&
              face[1] == 'B' && face[2] == '1' && face[3] == '6' && !face[4] && face[5] == 55,
          18);
}
void start(void) {
    static const Header hdr = {40, 192, -144, 1, 32, 0, 0, 0, 0, 0, 0};
    Byte *pixels = 0;
    H dc = CreateCompatibleDC(0);
    CHECK(dc, 2);
    H dib = CreateDIBSection(dc, &hdr, 0, (void **)&pixels, 0, 0);
    CHECK(dib && pixels, 3);
    H restore = SelectObject(dc, dib);
    H system = GetCurrentObject(dc, 6);
    CHECK(restore && system && SetTextColor(dc, 0x00643210) == 0 &&
              SetBkColor(dc, 0x0012429a) == 0xffffff,
          4);
    size(dc, 40, 16, 8, 16);
    CHECK(TextOutW(dc, 1, 2, wide, 3), 5);
    static const WideFont jp = {{-24, 0, 0, 0, 400, 0, 0, 0, 128, 0, 0, 0, 0}, L"日本"};
    H a = CreateFontIndirectW(&jp);
    CHECK(a && SelectObject(dc, a) == system && !DeleteObject(a), 6);
    size(dc, 60, 24, 12, 24);
    verify_names(dc, a);
    CHECK(TextOutA(dc, 3, 22, narrow, 5), 7);
    H b = CreateFontW(32, 10, 0, 0, 700, 0, 1, 0, 128, 0, 0, 0, 0, L"IB16");
    CHECK(b && SelectObject(dc, b) == a && DeleteObject(a) && !SelectObject(dc, a), 8);
    size(dc, 50, 32, 10, 20);
    Rect rect = {-5, 48, 41, 73};
    CHECK(DrawTextW(dc, L"日本A", 3, &rect, 0x20) == 32, 9);
    rect = (Rect){55, 48, 117, 87};
    CHECK(DrawTextA(dc, narrow, 5, &rect, 0x20) == 32, 19);
    static const AnsiFont styled = {{-17, 0, 0, 0, 0, 1, 0, 1, 128, 0, 0, 0, 0},
                                    "\x93\xfa\x96\x7b"};
    H c = CreateFontIndirectA(&styled);
    CHECK(c && SelectObject(dc, c) == b && DeleteObject(b), 20);
    size(dc, 43, 17, 9, 17);
    verify_names(dc, c);
    CHECK(SetBkMode(dc, 1) == 2 && TextOutW(dc, 21, 85, wide, 3), 21);
    H d = CreateFontA(64, 0, 0, 0, 0, 0, 0, 0, 128, 0, 0, 0, 0, 0);
    CHECK(d && SelectObject(dc, d) == c && DeleteObject(c), 22);
    size(dc, 160, 64, 32, 64);
    CHECK(SetBkMode(dc, 2) == 1 && TextOutW(dc, 120, 79, L"日", 1), 23);
    H e = CreateFontA(-1, 0, 0, 0, 400, 0, 0, 0, 1, 0, 0, 0, 0, "");
    CHECK(e && SelectObject(dc, e) == d && DeleteObject(d), 24);
    size(dc, 3, 1, 1, 1);
    CHECK(TextOutA(dc, 5, 113, narrow, 5), 25);
    CHECK(SelectObject(dc, system) == e && DeleteObject(e), 26);
    CHECK(!CreateFontW(65, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, L"IB16") && GetLastError() == 50,
          27);
    CHECK(!CreateFontA(16, 0, 900, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0) && GetLastError() == 50, 28);
    CHECK(!CreateFontA(16, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, "\x93") && GetLastError() == 1113,
          29);
    H output = GetStdHandle(-11);
#ifdef IB_COLOR_MAP
    // Only the three expected colors have an encoding. The fourth
    // byte of every pixel also participates in the comparison.
    static Byte map[192 * 144];
    const U *src = (const U *)pixels;
    for (U i = 0; i < sizeof map; ++i) {
        U color = src[i];
        CHECK(!color || color == 0x9a4212 || color == 0x103264, 32);
        map[i] = !color ? '0' : color == 0x9a4212 ? '1' : '2';
    }
    for (U pos = 0; pos < sizeof map;) {
        U used = 0, remaining = sizeof map - pos, n = remaining > 4096 ? 4096 : remaining;
        CHECK(WriteFile(output, map + pos, n, &used, 0) && used && used <= n, 33);
        pos += used;
    }
#else
    for (U pos = 0; pos < 192 * 144 * 4;) {
        U used = 0, remaining = 192 * 144 * 4 - pos, n = remaining > 4096 ? 4096 : remaining;
        CHECK(WriteFile(output, pixels + pos, n, &used, 0) && used && used <= n, 30);
        pos += used;
    }
#endif
    CHECK(SelectObject(dc, restore) == dib && DeleteObject(dib) && DeleteDC(dc), 31);
    ExitProcess(0);
}
