// Font references held by controls must survive DC churn. The subclass
// changes the font during paint and can destroy its own window.
#include "../ctrlfont/api.h"
API Word SetWindowLongPtrW(H, int, Word);
API Word CallWindowProcW(Proc, H, U, Word, Word);
API U GetLastError(void);
static Proc original;
static U paints, mode;
static H swap;
static Word wrap(H h, U m, Word w, Word l) {
    if (m == 15) {
        paints++;
        if (mode == 1) {
            mode = 0;
            SendMessageA(h, SetFont, (Word)swap, 0);
        } else if (mode == 2) {
            mode = 0;
            CHECK(DestroyWindow(h), 10);
            return 0;
        }
    }
    return CallWindowProcW(original, h, m, w, l);
}
void start(void) {
    H p = root(DefWindowProcW);
    H a = child(p, 4, L"BUTTON", L"項目", 0x10000000, 1, 1, 74, 42);
    H b = child(p, 5, L"STATIC", L"説明", 0x10000000, 1, 48, 74, 44);
    H f = large_font();
    swap = GetStockObject(17);
    CHECK(a && b && f && swap, 3);
    ShowWindow(p, 5);
    CHECK(UpdateWindow(p), 4);
    original = (Proc)SetWindowLongPtrW(a, -4, (Word)wrap);
    CHECK(original, 5);
    SendMessageW(a, SetFont, (Word)f, 0x10000);
    SendMessageA(b, SetFont, (Word)f, 0);
    CHECK(!paints && current(a) == f && current(b) == f && !DeleteObject(f), 6);
    H dc = GetDC(a);
    CHECK(dc && GetCurrentObject(dc, 6) != f && ReleaseDC(a, dc), 7);
    SendMessageA(a, SetFont, (Word)dc, 1);
    CHECK(GetLastError() == 6 && !paints && current(a) == f, 8);
    mode = 1;
    SendMessageW(a, SetFont, (Word)f, 1);
    CHECK(!mode && paints == 1 && current(a) == swap && current(b) == f, 9);
    CHECK(!DeleteObject(f) && DestroyWindow(b) && DeleteObject(f), 12);
    SendMessageW(a, SetFont, (Word)f, 1);
    CHECK(current(a) == swap && paints == 1, 13);
    b = child(p, 7, L"STATIC", L"次", 0x10000000, 1, 48, 74, 44);
    CHECK(!current(b), 14);
    for (int i = 0; i < 64; i++) {
        H next = large_font();
        CHECK(next && next != f, 15);
        SendMessageW(b, SetFont, (Word)next, 0);
        CHECK(current(b) == next && !DeleteObject(next), 16);
        SendMessageW(b, SetFont, 0, 0);
        CHECK(!current(b) && DeleteObject(next), 17);
    }
    H last = large_font();
    CHECK(last, 18);
    mode = 2;
    SendMessageW(a, SetFont, (Word)last, 1);
    CHECK(!mode && paints == 2 && DeleteObject(last), 19);
    a = child(p, 9, L"BUTTON", L"再び", 0, 1, 1, 74, 42);
    CHECK(!current(a), 20);
    H parentFont = large_font();
    SendMessageW(a, SetFont, (Word)parentFont, 0);
    CHECK(parentFont && current(a) == parentFont && DestroyWindow(p) && DeleteObject(parentFont),
          21);
    ExitProcess(0);
}
