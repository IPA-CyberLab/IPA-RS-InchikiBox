// An independent DIB receives ordinary output at explicit coordinates.
// ExtTextOut sees the same letters as a single, clipped run.
#include "../textspace/memory.h"
API U GetLastError(void);
enum { Ink = 0x643210, Back = 0x12429a, RawBack = 0x9a4212, High = 0x7fffffff };
static const Area bounds = {8, 20, 63, 35}, full = {0, 0, 96, 72};
static const char bytes[] = "A\x93\xfa\x96\x7b"
                            "B";
static const int x[] = {3, 16, 35, 58};
static const int y[] = {22, 18, 24, 26};
static const int cp932[] = {13, 4, 8, -3, 11, -3, 7, 1, 16, -3, 9, 0};
static const int wide[] = {13, 4, 19, -6, 23, -2, 9, 0};
static int at(H dc, int a, int b) {
    Point p;
    return GetCurrentPositionEx(dc, &p) && p.x == a && p.y == b;
}
static void check_surface(volatile U *got, volatile U *ref) {
    U drawn = 0;
    for (int j = 0; j < 72; j++)
        for (int i = 0; i < 96; i++) {
            U offset = 96 * j + i;
            U inside = i >= 8 && i < 63 && j >= 20 && j < 35;
            U expected = inside ? (ref[offset] ? ref[offset] : RawBack) : 0;
            CHECK(got[offset] == expected, 11);
            if (inside && ref[offset])
                drawn++;
        }
    CHECK(drawn > 15, 12);
}
static void reject(H dc, volatile U *raw) {
    CHECK(MoveToEx(dc, 1, 2, 0), 13);
    CHECK(!ExtTextOutW(dc, 0, 0, Opaque, 0, L"A", 1, 0) && GetLastError() == 87, 14);
    CHECK(!ExtTextOutW(dc, 0, 0, Opaque | 16, &full, L"A", 1, 0) && GetLastError() == 50, 15);
    CHECK(!ExtTextOutA(dc, 0, 0, Opaque, &full, "\x93", 1, 0) && GetLastError() == 1113, 16);
    static const W half[] = {0xd800};
    CHECK(!ExtTextOutW(dc, 0, 0, Opaque, &full, half, 1, 0) && GetLastError() == 1113, 17);
    CHECK(!ExtTextOutW(dc, 0, 0, Opaque, &full, L"", ~0u, 0) && GetLastError() == 87, 18);
    static const int huge[] = {High, 1};
    CHECK(!ExtTextOutW(dc, 0, 0, Opaque, &full, L"AB", 2, huge) && GetLastError() == 534, 19);
    static const int huge_y[] = {1, -High};
    CHECK(!ExtTextOutW(dc, 0, 0, Opaque | Pair, &full, L"A", 1, huge_y) && GetLastError() == 534,
          20);
    CHECK(at(dc, 1, 2), 21);
    for (int i = 0; i < 96 * 72; i++)
        CHECK(!raw[i], 22);
}
void start(void) {
    H dc = CreateCompatibleDC(0), other = CreateCompatibleDC(0);
    CHECK(dc && other, 1);
    void *a, *b;
    H image = memory(dc, &a), ref = memory(other, &b), old = SelectObject(dc, image),
      original = SelectObject(other, ref);
    CHECK(old && original && SetTextAlign(dc, Update) == 0, 2);
    CHECK(SetBkMode(dc, 1) && SetBkMode(other, 1) && SetBkColor(dc, Back) != ~0u, 3);
    CHECK(SetTextColor(dc, Ink) != ~0u && SetTextColor(other, Ink) != ~0u, 4);
    volatile U *raw = a;
    reject(dc, raw);
    for (int i = 0; i < 4; i++)
        CHECK(TextOutW(other, x[i], y[i], &L"A日本B"[i], 1), 5);
    for (int i = 0; i < 2; i++) {
        CHECK(MoveToEx(dc, 3, 22, 0), 6);
        if (i)
            CHECK(ExtTextOutW(dc, 0, 0, Pair | Opaque | Clip, &bounds, L"A日本B", 4, wide), 7);
        else
            CHECK(ExtTextOutA(dc, 0, 0, Pair | Opaque | Clip, &bounds, bytes, 6, cp932), 8);
        CHECK(at(dc, 67, 26), 9);
        check_surface(a, b);
        for (int j = 0; j < 96 * 72; j++)
            raw[j] = 0;
    }
    // Painting the opaque area overwrites the input text and advances.
    // The renderer must have read both before modifying the DIB.
    volatile W *str = (volatile W *)(raw + 16);
    str[0] = 'A';
    str[1] = 0x65e5;
    str[2] = 0x672c;
    str[3] = 'B';
    for (int i = 0; i < 8; i++)
        raw[i] = wide[i];
    CHECK(MoveToEx(dc, 3, 22, 0) &&
              ExtTextOutW(dc, 0, 0, Pair | Opaque, &full, (const W *)str, 4, (const int *)raw),
          23);
    CHECK(at(dc, 67, 26), 24);
    for (int j = 0; j < 96 * 72; j++) {
        U expected = ((volatile U *)b)[j];
        CHECK(raw[j] == (expected ? expected : RawBack), 25);
    }
    CHECK(SelectObject(dc, old) == image && SelectObject(other, original) == ref, 26);
    CHECK(DeleteObject(image) && DeleteObject(ref) && DeleteDC(dc) && DeleteDC(other), 27);
    ExitProcess(0);
}
