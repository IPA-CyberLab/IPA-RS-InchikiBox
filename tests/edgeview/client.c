// Exercise a whole, operator-selected display without a native display
// server. The last argument gives the number of peers and our slot.
#include "../form/api.h"
API const W *GetCommandLineW(void);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API U WaitForMultipleObjects(U, const H *, int, U);
API int GetWindowPlacement(H, void *);
API int IsZoomed(H);
API int IsIconic(H);
API int GetSystemMetrics(int);
API U SetPixel(H, int, int, U);

static H signals[2][4];
static unsigned total = 1, self;
static void barrier(U phase) {
    CHECK(SetEvent(signals[phase][self]), 61);
    CHECK(!WaitForMultipleObjects(total, signals[phase], 1, 4000), 62);
}
static void setup(void) {
    const W *s = GetCommandLineW();
    U len = 0;
    while (s[len])
        len++;
    if (len > 3 && s[len - 3] == ' ') {
        total = s[len - 2] - '0';
        self = s[len - 1] - '1';
    }
    CHECK((total == 1 || total == 2 || total == 4) && self < total, 63);
    for (U k = 0; k < 2; k++)
        for (U i = 0; i < total; i++) {
            W name[] = L"描画１回１";
            name[2] += k;
            name[4] += i;
            signals[k][i] = CreateEventW(0, 1, 0, name);
            CHECK(signals[k][i], 64);
        }
}
static void check_box(H h, int x, int y) {
    Rect r;
    CHECK(GetClientRect(h, &r) && !r.x && !r.y && r.right == x && r.bottom == y, 65);
    U p[11];
    p[0] = sizeof p;
    CHECK(GetWindowPlacement(h, p) && p[7] == 7 && p[8] == 10 && p[9] == 116 && p[10] == 89, 66);
}
void start(void) {
    setup();
    static Class c;
    c.instance = GetModuleHandleW(0);
    c.proc = DefWindowProcW;
    c.name = L"画面の端";
    CHECK(RegisterClassW(&c), 67);
    H h = CreateWindowExW(0, c.name, c.name, 0x80000000, 7, 10, 109, 79, 0, 0, c.instance, 0);
    CHECK(h, 68);
    int w = GetSystemMetrics(0), hgt = GetSystemMetrics(1);
    CHECK(w >= 160 && hgt >= 96, 69);
    CHECK(!ShowWindow(h, 3) && IsZoomed(h) && !IsIconic(h), 70);
    check_box(h, w, hgt);
    H dc = GetDC(h);
    U ink = 0x123400 + self * 37;
    H brush = CreateSolidBrush(ink);
    Rect rect = {-2, -2, w + 1, hgt + 1};
    CHECK(dc && brush && FillRect(dc, &rect, brush) && DeleteObject(brush), 71);
    CHECK(SetPixel(dc, w - 1, hgt - 1, ink + 1) == ink + 1 &&
              SetPixel(dc, 0, hgt - 1, ink + 2) == ink + 2,
          72);
    CHECK(SetPixel(dc, w, 0, 0xf0c0c0) == ~0u && SetPixel(dc, 0, hgt, 0x1234) == ~0u, 73);
    barrier(0);
    CHECK(GetPixel(dc, 0, 0) == ink && GetPixel(dc, w - 1, 0) == ink &&
              GetPixel(dc, w / 2, hgt / 2) == ink && GetPixel(dc, w - 1, hgt - 1) == ink + 1 &&
              GetPixel(dc, 0, hgt - 1) == ink + 2,
          74);
    barrier(1);
    CHECK(ReleaseDC(h, dc), 75);
    CHECK(ShowWindow(h, 7) && IsIconic(h) && !IsZoomed(h), 76);
    CHECK(ShowWindow(h, 9) && IsZoomed(h) && !IsIconic(h), 77);
    check_box(h, w, hgt);
    CHECK(ShowWindow(h, 9) && !IsZoomed(h) && !IsIconic(h), 78);
    check_box(h, 109, 79);
    CHECK(DestroyWindow(h), 79);
    for (U k = 0; k < 2; k++)
        for (U i = 0; i < total; i++)
            CHECK(CloseHandle(signals[k][i]), 80);
    ExitProcess(0);
}
