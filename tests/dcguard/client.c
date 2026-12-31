// InchikiBox-only restrictions, exercised solely on the virtual station.
#include "../dcself/display.h"
API D GetLastError(void);
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API D WaitForSingleObject(Q, D);
API int CloseHandle(Q);
API int GetExitCodeThread(Q, D *);
API D GetPixel(Q, int, int);
API D SetPixel(Q, int, int, D);
API int SetPixelV(Q, int, int, D);
API int GetClipBox(Q, D *);
API int PtVisible(Q, int, int);
API Q SelectObject(Q, Q);
API int BitBlt(Q, int, int, int, int, Q, int, int, D);
static Q common, retired, private;
static D worker(void *unused) {
    (void)unused;
    CHECK(!ReleaseDC(0, common) && GetLastError() == 5, 42);
    retired = CreateDCA("DISPLAY", 0, 0, 0);
    CHECK(retired && GetDeviceCaps(retired, 12) == 32, 43);
    private = CreateCompatibleDC(retired);
    CHECK(private, 44);
    return 88;
}
static void restricted(Q dc) {
    D box[4];
    CHECK(dc && GetClipBox(dc, box) == 2 && !box[0] && !box[1], 10);
    CHECK(box[2] == (D)GetDeviceCaps(dc, 8) && box[3] == (D)GetDeviceCaps(dc, 10), 11);
    CHECK(PtVisible(dc, box[2] - 1, box[3] - 1) && !PtVisible(dc, box[2], 0), 12);
    CHECK(GetPixel(dc, 0, 0) == ~0ul && GetLastError() == 5, 13);
    CHECK(SetPixel(dc, 0, 0, 0) == ~0ul && GetLastError() == 5, 14);
    CHECK(!SetPixelV(dc, 0, 0, 0) && GetLastError() == 5, 15);
    Q mem = CreateCompatibleDC(dc);
    Q image = CreateCompatibleBitmap(dc, 4, 4);
    CHECK(mem && image && !SelectObject(dc, image) && GetLastError() == 5, 16);
    Q old = SelectObject(mem, image);
    CHECK(old && SetPixel(mem, 0, 0, 0x563412) == 0x563412, 17);
    CHECK(!BitBlt(mem, 0, 0, 1, 1, dc, 0, 0, 0xcc0020), 18);
    CHECK(!BitBlt(dc, 0, 0, 1, 1, mem, 0, 0, 0xcc0020), 19);
    CHECK(GetPixel(mem, 0, 0) == 0x563412, 20);
    CHECK(SelectObject(mem, old) == image && DeleteObject(image) && DeleteDC(mem), 21);
}
void start(void) {
    common = GetDC(0);
    restricted(common);
    Q desktop = GetDesktopWindow();
    CHECK(desktop && !ReleaseDC(desktop, common) && !DeleteDC(common), 22);
    Q created = CreateDCW(L"\\\\.\\display1", L"\\\\.\\DISPLAY1", 0, 0);
    Q info = CreateICA("dIsPlAy", 0, 0, 0);
    restricted(created);
    restricted(info);
    CHECK(!ReleaseDC(0, created) && !ReleaseDC(0, info), 23);
    CHECK(DeleteDC(created) && DeleteDC(info) && !DeleteDC(info), 24);
    CHECK(!CreateDCA("DISPLAY2", 0, 0, 0) && GetLastError() == 50, 25);
    CHECK(!CreateICW(L"DISPLAY", L"Printer", 0, 0) && GetLastError() == 50, 26);
    CHECK(!CreateDCA("DISPLAY", 0, "port", 0) && !CreateICA("DISPLAY", 0, 0, &info), 27);
    Q t = CreateThread(0, 0, worker, 0, 0, 0);
    D result;
    CHECK(t && !WaitForSingleObject(t, 5000) && GetExitCodeThread(t, &result), 28);
    CHECK(CloseHandle(t) && result == 88 && !GetDeviceCaps(retired, 12), 29);
    CHECK(GetDeviceCaps(private, 12) == 32 && DeleteDC(private), 30);
    CHECK(ReleaseDC(0, common) && !ReleaseDC(0, common) && !GetDeviceCaps(common, 12), 31);
    Q many[8];
    for (unsigned i = 0; i < 8; ++i) {
        many[i] = GetDC(desktop);
        CHECK(many[i] && many[i] != common, 32);
    }
    CHECK(!GetDC(0) && GetLastError() == 8, 33);
    for (unsigned i = 0; i < 8; ++i)
        CHECK(ReleaseDC(desktop, many[i]), 34);
    append("guarded");
    number(result);
    finish(0);
}
