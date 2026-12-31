// DefWindowProc must be able to deliver a full composition while
// WM_IME_ENDCOMPOSITION remains in the posted message queue.
#include "../caret/api.h"
API int ImmSetCompositionStringW(H, U, const void *, U, const void *, U);
API int ImmNotifyIME(H, U, U, U);
API int PeekMessageW(Message *, H, U, U, U);
API U GetLastError(void);
enum {
    Character = 0x102,
    Start = 0x10d,
    End = 0x10e,
    Comp = 0x10f,
    Notify = 0x282,
    Extra = 0x8100
};
static W text[64];
static H h, im;
static Message take(U msg) {
    Message m;
    CHECK(PeekMessageW(&m, h, Character, Extra, 1) && m.msg == msg, 4);
    return m;
}
static void start_reading(void) {
    CHECK(ImmSetCompositionStringW(im, 9, text, sizeof text, 0, 0), 5);
    take(Start);
    take(Comp);
    CHECK(ImmNotifyIME(im, 0x15, 1, 0), 6);
}
static void delivered(void) {
    for (U i = 0; i < 64; i++) {
        Message m;
        CHECK(PeekMessageW(&m, h, Character, Character, 1), 9);
        CHECK(m.wp == text[i] && m.lp == 1, 10);
    }
    Message m;
    CHECK(!PeekMessageW(&m, h, Character, Extra, 1), 11);
}
void start(void) {
    h = popup(10, 10);
    im = ImmGetContext(h);
    CHECK(im && ImmSetOpenStatus(im, 1), 7);
    take(Notify);
    for (U i = 0; i < 64; i++)
        text[i] = (i & 1) ? (W)('A' + i % 26) : (W)(0x3042 + i % 32);
    start_reading();
    Message m = take(Comp);
    CHECK(m.lp & 0x800, 8);
    DispatchMessageW(&m);
    take(End);
    delivered();

    // No partial delivery if the queue is already too full.
    start_reading();
    m = take(Comp);
    U n = 0;
    while (n < 4096 && PostMessageW(h, Extra, n, 0))
        n++;
    CHECK(n < 4096 && GetLastError() == 1816, 12);
    take(End);
    DispatchMessageW(&m);
    CHECK(GetLastError() == 1816, 13);
    Message spare;
    CHECK(!PeekMessageW(&spare, h, Character, Character, 1), 14);
    for (U i = 0; i < n; i++)
        CHECK(take(Extra).wp == i, 15);
    DispatchMessageW(&m);
    delivered();
    CHECK(ImmReleaseContext(h, im) && DestroyWindow(h), 16);
    ExitProcess(0);
}
