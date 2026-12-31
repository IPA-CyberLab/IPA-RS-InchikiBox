// Check queue capacity before any change, including candidate closure.
// A second thread may not operate on the same input context.
#include "../caret/api.h"
API int ImmSetCompositionStringW(H, U, const void *, U, const void *, U);
API int ImmNotifyIME(H, U, U, U);
API U ImmGetCandidateListW(H, U, void *, U);
API int PeekMessageW(Message *, H, U, U, U);
API U GetLastError(void);
API H CreateThread(H, Word, U (*)(H), H, U, U *);
API U WaitForSingleObject(H, U);
API int GetExitCodeThread(H, U *);
static H im, h;
static U observe(H arg) {
    CHECK(arg == im, 5);
    CHECK(!ImmSetCompositionStringW(arg, 9, L"別", 2, 0, 0) && GetLastError() == 6, 6);
    CHECK(ImmGetCompositionStringW(arg, 8, 0, 0) == -2 && GetLastError() == 6, 7);
    return 77;
}
static void take(U expected, U wp) {
    Message msg;
    CHECK(PeekMessageW(&msg, h, 0x10d, 0x282, 1) && msg.msg == expected && msg.wp == wp, 8);
}
static U fill(void) {
    U n = 0;
    while (n < 4096 && PostMessageW(h, 0x8100, n, 0))
        n++;
    CHECK(n >= 3 && n < 4096 && GetLastError() == 1816, 10);
    return n;
}
static void free_one(U index) {
    Message m;
    CHECK(PeekMessageW(&m, h, 0x8100, 0x8100, 1) && m.wp == index, 11);
}
static void busy(void) {
    CHECK(!ImmSetCompositionStringW(im, 9, L"別", 2, 0, 0) && GetLastError() == 1816, 12);
}
static void drain(U first, U n) {
    for (U i = first; i < n; i++)
        free_one(i);
    Message m;
    CHECK(!PeekMessageW(&m, h, 0x10d, 0x282, 1), 13);
}
void start(void) {
    h = popup(0, 0);
    im = ImmGetContext(h);
    CHECK(im && ImmSetOpenStatus(im, 1), 14);
    take(0x282, 8);
    U n = fill();
    busy();
    free_one(0);
    busy();
    CHECK(ImmGetCompositionStringW(im, 8, 0, 0) == -1, 15);
    drain(1, n);
    CHECK(ImmSetCompositionStringW(im, 9, L"にほん", 6, 0, 0), 16);
    take(0x10d, 0);
    take(0x10f, 0);
    U status = 0;
    H t = CreateThread(0, 0, observe, im, 0, 0);
    CHECK(t && WaitForSingleObject(t, 2000) == 0 && GetExitCodeThread(t, &status) && status == 77 &&
              CloseHandle(t),
          17);
    CHECK(ImmNotifyIME(im, 0x15, 2, 0), 18);
    take(0x282, 5);
    take(0x10f, 0);
    U list = ImmGetCandidateListW(im, 0, 0, 0);
    CHECK(list, 19);
    n = fill();
    free_one(0);
    busy();
    CHECK(ImmGetCandidateListW(im, 0, 0, 0) == list, 20);
    W text[2];
    CHECK(ImmGetCompositionStringW(im, 8, text, 4) == 4 && text[0] == 0x65e5 && text[1] == 0x672c,
          21);
    free_one(1);
    CHECK(ImmSetCompositionStringW(im, 9, L"別", 2, 0, 0), 22);
    take(0x282, 4);
    take(0x10f, 0);
    drain(2, n);
    CHECK(ImmReleaseContext(h, im) && DestroyWindow(h), 23);
    ExitProcess(0);
}
