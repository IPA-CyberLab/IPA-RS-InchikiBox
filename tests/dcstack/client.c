// Private resource limits, object lifetime and owner exit. No window,
// host files or external input are needed for this test.
#include "../dcsave/api.h"
API H CreateThread(H, Word, U (*)(H), H, U, U *);
API U WaitForSingleObject(H, U);
API int CloseHandle(H);
static H abandoned;
static U worker(H brush) {
    abandoned = CreateCompatibleDC(0);
    CHECK(abandoned && SelectObject(abandoned, brush) && SaveDC(abandoned) == 1, 31);
    return 0;
}
static void retained(H d, H other) {
    H image = dib(d);
    H brush = CreateSolidBrush(0x332211);
    H font = CreateFontW(24, 0, 0, 0, 700, 0, 0, 0, 128, 0, 0, 0, 0, L"IB16");
    CHECK(image && brush && font, 1);
    H mono = SelectObject(d, image);
    H white = SelectObject(d, brush);
    H stock = SelectObject(d, font);
    CHECK(mono && white && stock && SaveDC(d) == 1 && SaveDC(d) == 2, 2);
    CHECK(SelectObject(d, mono) == image && SelectObject(d, white) == brush &&
              SelectObject(d, stock) == font,
          3);
    CHECK(!DeleteObject(image) && !DeleteObject(brush) && !DeleteObject(font), 4);
    CHECK(!SelectObject(other, image), 5);
    CHECK(!RestoreDC(d, 0) && !RestoreDC(d, 3) && !RestoreDC(d, (int)0x80000000u) &&
              GetLastError() == 87,
          6);
    CHECK(GetCurrentObject(d, 7) == mono && GetCurrentObject(d, 2) == white &&
              GetCurrentObject(d, 6) == stock,
          7);
    CHECK(RestoreDC(d, -1) && GetCurrentObject(d, 7) == image && GetCurrentObject(d, 2) == brush &&
              GetCurrentObject(d, 6) == font,
          8);
    Point p;
    CHECK(GetTextExtentPoint32W(d, L"A日", 2, &p) && p.x == 36 && p.y == 24, 9);
    CHECK(SelectObject(d, mono) == image && !DeleteObject(image), 10);
    CHECK(RestoreDC(d, 1) && !RestoreDC(d, 1), 11);
    CHECK(SelectObject(d, mono) == image && SelectObject(d, white) == brush &&
              SelectObject(d, stock) == font,
          12);
    CHECK(SelectObject(other, image) == mono && !SelectObject(d, image), 13);
    CHECK(SelectObject(other, mono) == image && DeleteObject(image) && DeleteObject(brush) &&
              DeleteObject(font),
          14);
}
static void fill(H d, H other) {
    for (int i = 1; i <= 32; i++) {
        CHECK(SetTextColor(d, i) != (U)-1 && SaveDC(d) == i, 15);
        CHECK(SetTextColor(other, 100 + i) != (U)-1 && SaveDC(other) == i, 16);
    }
    CHECK(!SaveDC(other) && GetLastError() == 8 && !SaveDC(d) && GetLastError() == 8, 17);
    CHECK(RestoreDC(other, 6) && GetTextColor(other) == 106, 18);
    CHECK(RestoreDC(d, -31) && GetTextColor(d) == 2, 19);
    for (int i = 2; i <= 59; i++)
        CHECK(SaveDC(d) == i, 20);
    CHECK(!SaveDC(d) && GetLastError() == 8, 21);
    CHECK(DeleteDC(d) && !RestoreDC(d, 1) && GetLastError() == 6, 22);
    CHECK(RestoreDC(other, 1) && GetTextColor(other) == 101, 23);
}
void start(void) {
    H d = CreateCompatibleDC(0), other = CreateCompatibleDC(0);
    CHECK(d && other, 24);
    retained(d, other);
    fill(d, other);
    H brush = CreateSolidBrush(0x222111);
    CHECK(brush, 25);
    H th = CreateThread(0, 0, worker, brush, 0, 0);
    CHECK(th && !WaitForSingleObject(th, 5000) && CloseHandle(th), 26);
    CHECK(!RestoreDC(abandoned, 1) && GetLastError() == 6 && DeleteObject(brush), 27);
    for (int i = 1; i <= 64; i++)
        CHECK(SaveDC(other) == i, 28);
    CHECK(RestoreDC(other, -64) && !RestoreDC(other, -1) && DeleteDC(other), 29);
    ExitProcess(0);
}
