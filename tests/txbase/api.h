// Only private memory DCs. Compare geometry relative to the font selected
// on this machine. Pixel equality is between two operations on that font.
#include "../gdiscale/api.h"
typedef struct {
    U size;
    int tab, left, right;
    U used;
} Params;
typedef struct {
    int height, ascent, descent, internal, external, average, maximum, weight, overhang, dx, dy;
    W first, last, missing, space;
    Byte italic, underline, strike, pitch, charset;
} Metrics;
typedef struct {
    int height, ascent, descent, internal, external, average, maximum, weight, overhang, dx, dy;
    Byte first, last, missing, space, italic, underline, strike, pitch, charset;
} Narrow;
_Static_assert(sizeof(Params) == 20 && sizeof(Metrics) == 60 && sizeof(Narrow) == 56,
               "Win32 text ABI");
API int GetTextMetricsW(H, Metrics *);
API int GetTextMetricsA(H, Narrow *);
API int TextOutA(H, int, int, const char *, int);
API int TextOutW(H, int, int, const W *, int);
API int GetTextExtentPoint32W(H, const W *, int, Point *);
API int GetTextExtentPoint32A(H, const char *, int, Point *);
API int DrawTextA(H, const char *, int, Rect *, U);
API int DrawTextW(H, const W *, int, Rect *, U);
API int DrawTextExA(H, char *, int, Rect *, U, Params *);
API int DrawTextExW(H, W *, int, Rect *, U, Params *);
API int SetBkMode(H, int);
API U SetTextColor(H, U);
API U SetBkColor(H, U);
enum {
    Center = 1,
    Right = 2,
    Middle = 4,
    Bottom = 8,
    Wrap = 16,
    Single = 32,
    Tabs = 64,
    TabSize = 128,
    FreeClip = 256,
    Leading = 512,
    Measure = 1024,
    Literal = 2048,
    Partial = 8192,
    Hide = 0x100000,
    LineOnly = 0x200000
};
static Metrics metrics;
static inline int length(const W *text) {
    int n = 0;
    while (text[n])
        n++;
    return n;
}
static inline int extent(const W *text) {
    Point pt;
    CHECK(GetTextExtentPoint32W(D, text, length(text), &pt), 21);
    return pt.x;
}
static inline void prepare(void) {
    init(&dst, 128, -84, 32);
    CHECK(GetTextMetricsW(D, &metrics), 22);
    CHECK(metrics.height > 0 && metrics.average > 0, 23);
}
static inline void basic_metrics(void) {
    prepare();
    Narrow other;
    CHECK(GetTextMetricsA(D, &other), 24);
    note(metrics.height == other.height);
    note(metrics.ascent + metrics.descent == metrics.height);
    note(metrics.ascent == other.ascent && metrics.descent == other.descent);
    note(metrics.average == other.average && metrics.maximum == other.maximum);
    note(metrics.average <= metrics.maximum);
    note(metrics.space == ' ' && other.space == ' ');
    note(metrics.weight == other.weight && metrics.charset == other.charset);
    note(metrics.italic == other.italic && metrics.underline == other.underline);
    const char raw[4] = {'A', 'B', 'C', 'D'};
    const W wide[4] = {'A', 'B', 'C', 'D'};
    for (int n = 0; n <= 4; n++) {
        Point a = {-1, -1}, w = {-1, -1};
        OBS(GetTextExtentPoint32W(D, wide, n, &w));
        OBS(GetTextExtentPoint32A(D, raw, n, &a));
        note(a.x == w.x && a.y == w.y);
        note(!w.x);
        note(!w.y);
        note(w.y == metrics.height);
    }
    finish();
}
static inline void geometry(const W *text, const W *longest, int count, int width, int height,
                            U flags, int tabs, int left, int right) {
    prepare();
    int full = length(text);
    if (width == -1)
        width = extent(longest) + 1;
    CHECK(full < 60, 25);
    W wide[64];
    char ansi[64];
    for (int i = 0; i <= full; i++) {
        wide[i] = text[i];
        ansi[i] = (char)text[i];
    }
    int h = metrics.height;
    for (U i = 0; i < 4; i++) {
        int extra = i < 2 ? 0 : left + right;
        Rect r = {7, 9, 7 + width + extra, 9 + height * h};
        Params p = {sizeof p, tabs, left, right, 0x76543210};
        OBS(i == 0   ? DrawTextW(D, wide, count, &r, flags)
            : i == 1 ? DrawTextA(D, ansi, count, &r, flags)
            : i == 2 ? DrawTextExW(D, wide, count, &r, flags, &p)
                     : DrawTextExA(D, ansi, count, &r, flags, &p));
        // Normalize only metric-dependent distances. Distinguish heights
        // outside integral lines and record the original return in that case.
        U value = observations[used - 2];
        if (value % (U)h == 0)
            observations[used - 2] = value / h;
        else if (value % (U)h == (U)h / 2)
            observations[used - 2] = 0x10000 + value / h;
        else
            observations[used - 2] = 0x20000 + value;
        note(r.x);
        note(r.y);
        note(r.right == 7 + width + extra);
        note(r.right == 7 + extent(longest) + extra);
        note(r.right == 7 + extra);
        note((r.bottom - 9) / h);
        note((r.bottom - 9) % h);
        note(p.used);
        note(p.size == sizeof p && p.tab == tabs && p.left == left && p.right == right);
    }
    finish();
}
static inline void colors(H dc, U mode) {
    CHECK(SetTextColor(dc, 0x234567) != 0xffffffffu, 27);
    CHECK(SetBkColor(dc, 0xe1e2e3) != 0xffffffffu, 28);
    CHECK(SetBkMode(dc, mode), 29);
}
static inline void pixels(U flags, int columns, int rows, U mode, int left, int right) {
    // Top-down DWORDs avoid decoding each pixel byte-by-byte. Validate
    // the complete canvas, including every pixel outside the text box.
    enum { Stride = 104, Rows = 68 };
    init(&dst, Stride, -Rows, 32);
    init(&src, Stride, -Rows, 32);
    CHECK(GetTextMetricsW(D, &metrics), 22);
    U *actual_pixels = (U *)dst.data, *reference_pixels = (U *)src.data;
    colors(D, mode);
    colors(S, mode);
    int w = extent(L"X"), h = metrics.height;
    int start = 23, top = 7;
    int width = w * columns, height = h * rows;
    int x = start + left, y = top;
    if (flags & Center)
        x += (width - 3 * w) / 2;
    if (flags & Right)
        x += width - 3 * w;
    if (flags & Middle)
        y += (height - h) / 2;
    if (flags & Bottom)
        y += height - h;
    CHECK(w > 0 && x >= 0 && x + 3 * w <= Stride && y >= 0 && y + h <= Rows, 30);
    for (U k = 0; k < 2; k++) {
        flush();
        for (int i = 0; i < Stride * Rows; i++)
            actual_pixels[i] = reference_pixels[i] = 0x2345;
        Rect rect = {start, top, start + left + width + right, top + height};
        Params p = {sizeof p, 0, left, right, 0};
        W wide[] = L"XXX";
        char ansi[] = "XXX";
        OBS(k ? DrawTextExA(D, ansi, 3, &rect, flags, &p)
              : DrawTextExW(D, wide, -1, &rect, flags, &p));
        U ret = observations[used - 2];
        observations[used - 2] = ret == (U)(y - top + h);
        note(p.used);
        CHECK(k ? TextOutW(S, x, y, wide, 3) : TextOutA(S, x, y, ansi, 3), 31);
        flush();
        U diff = 0, ink = 0, escaped = 0;
        for (int yy = 0; yy < Rows; yy++)
            for (int xx = 0; xx < Stride; xx++) {
                U actual = actual_pixels[yy * Stride + xx] & 0xffffff;
                int inside = xx >= start + left && xx < start + left + width && yy >= top &&
                             yy < top + height;
                U expected = inside || (flags & FreeClip)
                                 ? reference_pixels[yy * Stride + xx] & 0xffffff
                                 : 0x2345;
                diff += actual != expected;
                ink += actual != 0x2345;
                escaped += !inside && actual != 0x2345;
            }
        note(!diff);
        note(!!ink);
        note(!!escaped);
    }
    finish();
}
