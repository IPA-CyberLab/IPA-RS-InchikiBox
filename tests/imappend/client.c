// An application-provided reading followed by physical key records.
// Each transition is complete before the next command reaches this window.
#include "../editor/windows.h"
API int ImmSetCompositionStringW(H, U, const void *, U, const void *, U);
API U ImmGetVirtualKey(H);
#define CHECK(c, n)                                                                                \
    do {                                                                                           \
        if (!(c))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static H im;
static U phase, started, ended, opened, closed, results;
static void check_text(U field, const W *expected) {
    W out[64];
    int size = ImmGetCompositionStringW(im, field, out, sizeof out);
    CHECK(size > 0 && size <= 128 && !(size & 1), 10);
    for (int i = 0; i < size / 2; i++)
        CHECK(expected[i] && out[i] == expected[i], 11);
    CHECK(!expected[size / 2], 12);
}
static Word procedure(H w, U msg, Word key, Word detail) {
    if (msg == 0x10d)
        started++;
    if (msg == 0x10e)
        ended++;
    if (msg == 0x10f && (detail & 0x800))
        results++;
    if (msg == 0x282 && key == 5)
        opened++;
    if (msg == 0x282 && key == 4)
        closed++;
    if (msg != 0x100)
        return DefWindowProcW(w, msg, key, detail);
    if (key == 0x71) {
        CHECK(phase++ == 0 && started == 1 && opened == 1, 20);
        check_text(1, L"にほん");
        check_text(8, L"日本");
    } else if (key == 0x72) {
        CHECK(phase++ == 1 && results == 1 && ended == 1 && closed == 1, 21);
        check_text(0x800, L"日本");
        CHECK(ImmSetCompositionStringW(im, 9, 0, 0, L"きょうは", 8), 22);
    } else if (key == 0x73) {
        CHECK(phase++ == 2 && started == 2, 23);
        check_text(1, L"きょう");
    } else if (key == 0x74) {
        CHECK(phase++ == 3 && opened == 2, 24);
        check_text(1, L"きょうはてんき");
        check_text(8, L"今日は天気");
        U edges[4];
        CHECK(ImmGetCompositionStringW(im, 32, edges, sizeof edges) == 16 && !edges[0] &&
                  edges[1] == 2 && edges[2] == 3 && edges[3] == 5,
              25);
    } else if (key == 0x77) {
        CHECK(phase++ == 4 && ended == 2 && results == 2 && closed == 2, 26);
        CHECK(ImmSetCompositionStringW(im, 9, L"て", 2, 0, 0), 27);
    } else if (key == 0x78) {
        CHECK(phase == 5 && started == 3 && ended == 3 && results == 3, 28);
        check_text(0x800, L"てん");
        CHECK(ImmReleaseContext(w, im), 29);
        ExitProcess(0);
    }
    return 0;
}
void start(void) {
    Class c = {0, procedure, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"追加入力"};
    CHECK(RegisterClassW(&c), 1);
    H h = CreateWindowExW(0, c.name, c.name, 0x80000000, 0, 0, 160, 96, 0, 0, c.instance, 0);
    CHECK(h, 2);
    ShowWindow(h, 5);
    im = ImmGetContext(h);
    CHECK(im && ImmSetOpenStatus(im, 1), 3);
    CHECK(ImmSetCompositionStringW(im, 9, 0, 0, L"にほ", 4), 4);
    Message msg;
    for (;;) {
        CHECK(GetMessageW(&msg, 0, 0, 0) > 0, 5);
        if (msg.msg == 0x100 && msg.wp == 0xe5) {
            CHECK(ImmGetVirtualKey(h) != 0xe5, 6);
            CHECK(TranslateMessage(&msg), 7);
        }
        DispatchMessageW(&msg);
    }
}
