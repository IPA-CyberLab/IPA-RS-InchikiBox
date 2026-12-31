// Record device relationships only. Never read the reference screen,
// send any drawing operation to it or print workstation information.
#include "display.h"
typedef struct {
    D type, width, height, pitch;
    W planes, depth;
    Q pixels;
} Bitmap;
_Static_assert(sizeof(Bitmap) == 32, "BITMAP");
API D GetObjectType(Q);
API int GetObjectW(Q, int, void *);
API int GetTextExtentPoint32W(Q, const W *, int, D *);
API int GetTextMetricsW(Q, D *);
static void field(int value) {
    append(",");
    number(!!value);
}
static void inspect(Q dc, Q hwnd, int common) {
    if (pos)
        append("/");
    number(!!dc);
    field(dc && GetObjectType(dc) == 3);
    field(dc && GetDeviceCaps(dc, 2) == 1);
    field(dc && GetDeviceCaps(dc, 8) > 0 && GetDeviceCaps(dc, 10) > 0);
    field(dc && GetDeviceCaps(dc, 88) > 0 && GetDeviceCaps(dc, 90) > 0);
    D size[2], tm[15];
    field(dc && GetTextExtentPoint32W(dc, L"ABC", 3, size) && size[0] && size[1]);
    field(dc && GetTextMetricsW(dc, tm) && tm[0]);
    Q mem = dc ? CreateCompatibleDC(dc) : 0;
    field(mem && GetObjectType(mem) == 10);
    field(mem && GetDeviceCaps(mem, 12) == GetDeviceCaps(dc, 12));
    field(mem && DeleteDC(mem));
    Bitmap bm;
    Q image = dc ? CreateCompatibleBitmap(dc, 5, 3) : 0;
    int ok = image && GetObjectW(image, sizeof bm, &bm) == sizeof bm;
    field(ok && bm.width == 5 && bm.height == 3 && !bm.pixels);
    field(ok && bm.planes == GetDeviceCaps(dc, 14) && bm.depth == GetDeviceCaps(dc, 12));
    field(image && DeleteObject(image));
    field(dc && (common ? ReleaseDC(hwnd, dc) : DeleteDC(dc)));
}
void start(void) {
    Q desktop = GetDesktopWindow();
    inspect(GetDC(0), 0, 1);
    inspect(GetDC(desktop), desktop, 1);
    inspect(CreateDCA("DISPLAY", 0, 0, 0), 0, 0);
    inspect(CreateDCW(L"DISPLAY", 0, 0, 0), 0, 0);
    inspect(CreateICA("DISPLAY", 0, 0, 0), 0, 0);
    inspect(CreateICW(L"DISPLAY", 0, 0, 0), 0, 0);
    finish(0);
}
