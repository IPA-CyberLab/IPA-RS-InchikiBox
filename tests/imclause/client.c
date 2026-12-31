// Local input context only. A character in a CP932 reading may use
// two bytes. Its attribute must be repeated, never split by a boundary.
#include "../caret/api.h"
typedef unsigned char B;
API int ImmSetCompositionStringW(H, U, const void *, U, const void *, U);
API int ImmSetCompositionStringA(H, U, const void *, U, const void *, U);
API int ImmGetCompositionStringA(H, U, void *, U);
API int ImmNotifyIME(H, U, U, U);
API U ImmGetCandidateListW(H, U, void *, U);
API int PeekMessageW(Message *, H, U, U, U);
API U GetLastError(void);
static H h, im;
enum { Set = 9, Attributes = 18, Boundaries = 36, Update = 0x10f, Notify = 0x282 };
static void take(U msg, U key, U bits) {
    Message m;
    CHECK(PeekMessageW(&m, h, 0x10d, Notify, 1) && m.msg == msg && m.wp == key &&
              (m.lp & bits) == bits,
          4);
}
static void unchanged(void) {
    Message m;
    CHECK(!PeekMessageW(&m, h, 0x10d, Notify, 1), 5);
}
static void text(U kind, const W *s) {
    W out[16];
    int n = ImmGetCompositionStringW(im, kind, out, sizeof out);
    CHECK(n > 0 && n <= 32 && !(n & 1), 6);
    for (int i = 0; i < n / 2; i++)
        CHECK(s[i] && s[i] == out[i], 7);
    CHECK(!s[n / 2], 8);
}
static void edges(U a, U b, U c) {
    U out[4];
    CHECK(ImmGetCompositionStringW(im, 32, out, 16) == 16 && !out[0] && out[1] == a &&
              out[2] == b && out[3] == c,
          9);
    CHECK(ImmGetCompositionStringA(im, 32, out, 16) == 16 && !out[0] && out[1] == 2 * a &&
              out[2] == 2 * b && out[3] == 2 * c,
          10);
}
static void inspect(void) {
    // Only one target is valid. Both submitted arrays must agree.
    B last[] = {2, 2, 2, 1, 1}, reading[] = {2, 2, 2, 2, 1, 1, 1};
    B first[] = {1, 1, 2, 2, 2}, broken[] = {1, 2, 2, 2, 2}, two[] = {1, 1, 2, 1, 1};
    CHECK(!ImmSetCompositionStringW(im, Attributes, broken, sizeof broken, 0, 0) &&
              GetLastError() == 87,
          20);
    CHECK(!ImmSetCompositionStringW(im, Attributes, two, sizeof two, 0, 0) && GetLastError() == 87,
          21);
    CHECK(!ImmSetCompositionStringW(im, Attributes, first, sizeof first, reading, sizeof reading) &&
              GetLastError() == 87,
          22);
    CHECK(!ImmSetCompositionStringW(im, Attributes, last, sizeof last - 1, 0, 0) &&
              GetLastError() == 87,
          23);
    unchanged();
    CHECK(ImmGetCompositionStringW(im, 128, 0, 0) == 2, 24);
    CHECK(ImmSetCompositionStringW(im, Attributes, last, sizeof last, reading, sizeof reading), 25);
    take(Notify, 3, 1);
    take(Update, 0, 18);
    CHECK(ImmGetCompositionStringW(im, 128, 0, 0) == 5, 26);
    B out[14];
    CHECK(ImmGetCompositionStringA(im, 2, out, sizeof out) == 14, 27);
    for (U i = 0; i < 14; i++)
        CHECK(out[i] == reading[i / 2], 28);
    U list[32];
    CHECK(ImmGetCandidateListW(im, 0, list, sizeof list) && list[2] == 3 &&
              ((W *)((B *)list + list[6]))[0] == 0x5929,
          29);
    B bad[] = {1, 2, 1, 1, 2, 2, 2, 2, 2, 2};
    CHECK(!ImmSetCompositionStringA(im, Attributes, bad, 10, 0, 0) && GetLastError() == 87, 30);
    unchanged();
    CHECK(ImmGetCompositionStringW(im, 128, 0, 0) == 5, 31);
    bad[1] = 1;
    CHECK(ImmSetCompositionStringA(im, Attributes, bad, 10, 0, 0), 32);
    take(Notify, 3, 1);
    take(Update, 0, 18);
    CHECK(ImmGetCompositionStringW(im, 128, 0, 0) == 2, 33);
}
static void segment(void) {
    U wrong[] = {0, 6, 10, 14}, split[] = {0, 5, 8, 14}, two[] = {0, 2, 5, 7},
      first[] = {0, 2, 4, 7};
    U conflict[] = {0, 2, 3, 5}, zero[] = {0, 0, 4, 7}, end[] = {0, 3, 4, 8};
    CHECK(!ImmSetCompositionStringA(im, Boundaries, 0, 0, wrong, 16) && GetLastError() == 87, 34);
    CHECK(!ImmSetCompositionStringA(im, Boundaries, 0, 0, split, 16) && GetLastError() == 87, 35);
    CHECK(!ImmSetCompositionStringW(im, Boundaries, 0, 0, two, 16) && GetLastError() == 87, 36);
    CHECK(!ImmSetCompositionStringW(im, Boundaries, conflict, 16, first, 16) &&
              GetLastError() == 87,
          37);
    CHECK(!ImmSetCompositionStringW(im, Boundaries, 0, 0, zero, 16) && GetLastError() == 87, 38);
    CHECK(!ImmSetCompositionStringW(im, Boundaries, 0, 0, end, 16) && GetLastError() == 87, 39);
    unchanged();
    edges(2, 3, 5);
    CHECK(ImmSetCompositionStringW(im, Boundaries, 0, 0, first, 16), 40);
    take(Notify, 3, 1);
    take(Update, 0, 36);
    text(8, L"きょうは天気");
    text(1, L"きょうはてんき");
    edges(2, 4, 6);
    U restore[] = {0, 6, 8, 14}, written[] = {0, 4, 6, 10};
    CHECK(ImmSetCompositionStringA(im, Boundaries, written, 16, restore, 16), 41);
    take(Notify, 3, 1);
    take(Update, 0, 36);
    text(8, L"今日は天気");
    edges(2, 3, 5);
    unchanged();
}
void start(void) {
    h = popup(10, 10);
    im = ImmGetContext(h);
    CHECK(im && ImmSetOpenStatus(im, 1), 11);
    take(Notify, 8, 0);
    CHECK(ImmSetCompositionStringW(im, Set, 0, 0, L"きょうはてんき", 14), 12);
    take(0x10d, 0, 0);
    take(Update, 0, 9);
    B mark[] = {3, 3, 3, 3, 3, 3, 3};
    CHECK(ImmSetCompositionStringW(im, Attributes, 0, 0, mark, 7), 13);
    take(Update, 0, 18);
    B out[7];
    CHECK(ImmGetCompositionStringW(im, 16, out, 7) == 7 && out[0] == 3 && out[6] == 3, 14);
    CHECK(ImmNotifyIME(im, 0x15, 2, 0), 15);
    take(Notify, 5, 1);
    take(Update, 0, 36);
    text(8, L"今日は天気");
    edges(2, 3, 5);
    inspect();
    segment();
    CHECK(ImmNotifyIME(im, 0x15, 1, 0), 42);
    take(Notify, 4, 1);
    take(Update, 0, 0x800);
    take(0x10e, 0, 0);
    text(0x800, L"今日は天気");
    text(0x200, L"きょうはてんき");
    CHECK(ImmReleaseContext(h, im) && DestroyWindow(h), 43);
    ExitProcess(0);
}
