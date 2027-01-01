#include "../fontapi/api.h"
typedef struct {
    int left, top, right, bottom;
} Rect;
typedef struct {
    U size;
    int width, height;
    W planes, bits;
    U fields[6];
} Header;
_Static_assert(sizeof(Header) == 40, "BITMAPINFOHEADER");
API U GetLastError(void);
API H CreateSolidBrush(U);
API H CreateDIBSection(H, const Header *, U, void **, H, U);
API int GetClipBox(H, Rect *);
API int SaveDC(H);
API int RestoreDC(H, int);
API U SetTextColor(H, U);
API U GetTextColor(H);
API U SetBkColor(H, U);
API U GetBkColor(H);
API int SetBkMode(H, int);
API int GetBkMode(H);
API int SetStretchBltMode(H, int);
API int GetStretchBltMode(H);
API int SetBrushOrgEx(H, int, int, Point *);
API int GetBrushOrgEx(H, Point *);
API int PatBlt(H, int, int, int, int, U);
API U GetPixel(H, int, int);
static inline H dib(H dc) {
    static const Header h = {40, 9, -7, 1, 32, {0}};
    void *bits = 0;
    H b = CreateDIBSection(dc, &h, 0, &bits, 0, 0);
    CHECK(b && bits, 43);
    return b;
}
