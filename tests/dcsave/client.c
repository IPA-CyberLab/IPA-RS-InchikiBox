// Only compare our own DC attributes and reference relationships.
// The bitmap is already allocated before SaveDC, but its content changes
// after that call. Restoring the handle should preserve the pixel write.
#include "api.h"
typedef H Q;
typedef U D;
#include "../msipkg/report.h"
static void field(U value) {
    if (pos)
        append(",");
    number(value);
}
static U values(H dc, U color, U back, int mode, int stretch, int x, int y) {
    Point p;
    return GetTextColor(dc) == color && GetBkColor(dc) == back && GetBkMode(dc) == mode &&
           GetStretchBltMode(dc) == stretch && GetBrushOrgEx(dc, &p) && p.x == x && p.y == y;
}
static void paint(H dc, U color, U back, int mode, int stretch, int x, int y) {
    CHECK(SetTextColor(dc, color) != ~0u && SetBkColor(dc, back) != ~0u && SetBkMode(dc, mode) &&
              SetStretchBltMode(dc, stretch) && SetBrushOrgEx(dc, x, y, 0),
          5);
}
void start(void) {
    H dc = CreateCompatibleDC(0), peer = CreateCompatibleDC(0);
    CHECK(dc && peer, 1);
    H oldfont = GetCurrentObject(dc, 6), oldbrush = GetCurrentObject(dc, 2),
      oldimage = GetCurrentObject(dc, 7);
    H image = dib(dc), brush = CreateSolidBrush(0x31594e), font = GetStockObject(17);
    CHECK(image && brush && font && oldfont && oldbrush && oldimage, 2);
    paint(dc, 0x334411, 0x719284, 2, 1, 1, 2);
    int first = SaveDC(dc);
    field(first);
    field(SaveDC(peer));
    field(!!RestoreDC(peer, 2));
    field(SelectObject(dc, image) == oldimage);
    field(SelectObject(dc, font) == oldfont);
    field(SelectObject(dc, brush) == oldbrush);
    paint(dc, 0x889, 0x112233, 1, 3, 4, -7);
    field(SaveDC(dc));
    field(!!PatBlt(dc, 1, 1, 2, 2, 0x00f00021));
    field(SelectObject(dc, oldimage) == image);
    field(SelectObject(dc, oldfont) == font);
    field(SelectObject(dc, oldbrush) == brush);
    paint(dc, 6, 7, 2, 1, 8, 9);
    field(SaveDC(dc));
    paint(dc, 7, 11, 1, 2, -1, -5);
    field(!!RestoreDC(dc, -4));
    field(values(dc, 7, 11, 1, 2, -1, -5));
    field(!!RestoreDC(dc, -2));
    field(values(dc, 0x889, 0x112233, 1, 3, 4, -7));
    field(GetCurrentObject(dc, 6) == font);
    field(GetCurrentObject(dc, 2) == brush);
    field(GetCurrentObject(dc, 7) == image);
    Rect r;
    field(GetClipBox(dc, &r) == 2 && !r.left && !r.top && r.right == 9 && r.bottom == 7);
    field(GetPixel(dc, 1, 1) == 0x31594e);
    field(!!RestoreDC(dc, 2));
    field(!!RestoreDC(dc, 3));
    field(SaveDC(dc));
    field(!!RestoreDC(dc, first));
    field(GetCurrentObject(dc, 6) == oldfont);
    field(GetCurrentObject(dc, 2) == oldbrush);
    field(GetCurrentObject(dc, 7) == oldimage);
    field(values(dc, 0x334411, 0x719284, 2, 1, 1, 2));
    field(!!RestoreDC(dc, -1));
    field(!!RestoreDC(peer, -1));
    field(!!RestoreDC(peer, 0));
    field(SaveDC(dc));
    field(!!DeleteObject(image));
    field(!!DeleteObject(brush));
    field(!!DeleteDC(dc));
    field(!!DeleteDC(peer));
    finish(0);
}
