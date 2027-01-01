// A slow WM_MOUSEACTIVATE cannot retain a broker foreground grant.
// Whether to eat the client click is still the window procedure's choice.
#include "../editor/windows.h"
API const W *GetCommandLineW(void);
API void Sleep(U);
API int SetForegroundWindow(H);
API H GetForegroundWindow(void);
API H FindWindowW(const W *, const W *);
API int SetPixelV(H, int, int, U);
#define TEST(x, n)                                                                                 \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static U right, decisions, downs, ups;
static void mark(H h, U red) {
    H dc = GetDC(h);
    TEST(dc && SetPixelV(dc, 0, 0, red) && ReleaseDC(h, dc), 20);
}
static Word procedure(H h, U msg, Word wp, Word lp) {
    switch (msg) {
    case 0x21:
        TEST(right && ++decisions <= 2 && (H)wp == h && lp == 0x2010001, 2);
        Sleep(180);
        TEST(GetForegroundWindow() != h, 3);
        return decisions; // MA_ACTIVATE, then MA_ACTIVATEANDEAT
    case 0x201:
        TEST(right && decisions == 1 && !downs++, 4);
        return 0;
    case 0x202:
        TEST(right && ++ups == decisions, 5);
        TEST(!SetForegroundWindow(h) && GetForegroundWindow() != h, 6);
        mark(h, downs == 1 ? 20 + ups : 99);
        return 0;
    case 0x100: {
        TEST(!right && wp == 'Z' && GetForegroundWindow() == h, 7);
        H other = FindWindowW(L"遅延", 0);
        TEST(other && PostMessageW(other, 16, 0, 0) && DestroyWindow(h), 8);
        return 0;
    }
    case 16:
        TEST(right && downs == 1 && ups == 2 && decisions == 2 && DestroyWindow(h), 9);
        return 0;
    case 2:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
void start(void) {
    const W *args = GetCommandLineW();
    U n = 0;
    while (args[n])
        ++n;
    TEST(n > 2 && args[n - 2] == ' ', 10);
    right = args[n - 1] - '1';
    TEST(right < 2, 11);
    static Class c;
    c.name = right ? L"遅延" : L"入力";
    c.instance = GetModuleHandleW(0);
    c.proc = procedure;
    TEST(RegisterClassW(&c), 12);
    H h = CreateWindowExW(0, c.name, c.name, 0x80000000, right ? 632 : 24, 20, 80, 48, 0, 0,
                          c.instance, 0);
    TEST(h, 13);
    ShowWindow(h, 8);
    if (!right)
        TEST(SetForegroundWindow(h) && GetForegroundWindow() == h, 14);
    mark(h, right ? 20 : 10);
    Message m;
    int ok;
    while ((ok = GetMessageW(&m, 0, 0, 0)) > 0)
        DispatchMessageW(&m);
    ExitProcess(ok == 0 ? 0 : 15);
}
