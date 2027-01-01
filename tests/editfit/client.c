// Text, selection and history survive a font change, but a cached wrap must not.
#include "../editfont/api.h"
static void size(H h, H f) {
    SendMessageW(h, SetFont, (Word)f, 0);
    CHECK(current(h) == f, 3);
}
static void wraps(H p, H big, H small) {
    H c = child(p, 1, L"EDIT", L"日本日本日本", Multi | AutoV, 0, 0, 52, 73);
    size(c, small);
    CHECK(SendMessageW(c, Lines, 0, 0) == 2 && pos_at(c, 3) == 16u << 16, 4);
    size(c, big);
    CHECK(SendMessageW(c, Lines, 0, 0) == 3 && pos_at(c, 2) == 24u << 16 && area(c).bottom == 72,
          5);
    for (U i = 0; i < 6; i++) {
        int x = 24 * (i % 2), y = 24 * (i / 2);
        CHECK(pos_at(c, i) == (U)(x + (y << 16)), 6);
        CHECK(index_at(c, x + 11, y + 2) == i + ((i / 2) << 16), 7);
        CHECK(index_at(c, x + 12, y + 2) == i + 1 + ((i / 2) << 16), 8);
    }
    SendMessageW(c, Select, 1, 3);
    SendMessageW(c, Replace, 1, (Word)L"A");
    size(c, small);
    CHECK(SendMessageW(c, Undo, 0, 0), 9);
    W out[8];
    CHECK(GetWindowTextW(c, out, 8) == 6 && out[1] == 0x672c && out[2] == 0x65e5, 10);
    CHECK(!DeleteObject(small) && DestroyWindow(c), 12);
}
static void tabs(H p, H f) {
    H c = child(p, 2, L"EDIT", L"A\t日A\r\nA日", Multi | AutoV | AutoH, 0, 0, 104, 70);
    size(c, f);
    U every = 20;
    CHECK(SendMessageW(c, Tabs, 1, (Word)&every), 13);
    CHECK(pos_at(c, 2) == 40 && pos_at(c, 3) == 64 && pos_at(c, 7) == (24u << 16) + 12, 14);
    SendMessageA(c, Scroll, 1, 0);
    CHECK((short)pos_at(c, 0) == -12 && pos_at(c, 2) == 28, 15);
    CHECK(SendMessageW(c, Scroll, (Word)-1, 0) && pos_at(c, 2) == 40, 16);
    SendMessageW(c, Margins, 3, 0x20004);
    CHECK(pos_at(c, 2) == 44 && area(c).bottom == 48, 17);
    size(c, 0);
    CHECK(area(c).bottom == 64 && pos_at(c, 2) == 44, 18);
    CHECK(DestroyWindow(c), 19);
}
void start(void) {
    H p = root(DefWindowProcW), big = large_font();
    H small = CreateFontW(-16, 0, 0, 0, 400, 0, 0, 0, 128, 0, 0, 0, 0, L"IB16");
    CHECK(small && big, 20);
    wraps(p, big, small);
    tabs(p, big);
    H c = child(p, 7, L"EDIT", L"日A本", 32 | AutoH, 0, 0, 144, 28);
    size(c, big);
    CHECK(pos_at(c, 1) == 12 && pos_at(c, 2) == 24 && index_at(c, 18, 1) == 2, 21);
    H d = child(p, 8, L"EDIT", L"A日A", 2, 0, 0, 100, 18);
    size(d, big);
    CHECK(pos_at(d, 0) == 52 && pos_at(d, 2) == 88 && area(d).bottom == 18, 22);
    CHECK(DestroyWindow(p) && DeleteObject(big) && DeleteObject(small), 23);
    ExitProcess(0);
}
