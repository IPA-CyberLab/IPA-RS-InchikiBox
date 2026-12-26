// Two clients exchange the foreground with real pointer messages. State is
// encoded as the red component of the client origin, never as host IPC.
#include "../editor/windows.h"
API H GetActiveWindow(void);
API H GetFocus(void);
API H SetFocus(H);
API int SetForegroundWindow(H);
API H GetForegroundWindow(void);
API H FindWindowW(const W *, const W *);
API int SetPixelV(H, int, int, U);
#define TEST(x, n)                                                                                 \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#ifdef _M_ARM64
enum { Leader = 0, X = 632 };
#define Name L"選択"
#else
enum { Leader = 1, X = 24 };
#define Name L"入力"
#endif
static U clicks, down, ups, acquired, lost, activated, system_key;
static void show(H h, U red) {
    H dc = GetDC(h);
    TEST(dc && SetPixelV(dc, 0, 0, red) && ReleaseDC(h, dc), 50);
}
static Word proc(H h, U msg, Word wp, Word lp) {
    switch (msg) {
    case 0x21:
        TEST((H)wp == h && lp == 0x2010001, 10);
        TEST(GetForegroundWindow() != h && GetActiveWindow() != h && GetFocus() != h, 11);
        clicks++;
        if (Leader)
            return 1;
        TEST(clicks <= 3, 12);
        return 5 - clicks;
    case 6:
        if ((wp & 65535) == 2)
            activated++;
        break;
    case 7:
        TEST(GetFocus() == h, 13);
        acquired++;
        break;
    case 8:
        TEST(GetFocus() == 0, 14);
        lost++;
        break;
    case 0x201:
        down++;
        return 0;
    case 0x202:
        ups++;
        TEST(clicks == ups, 15);
        if (!Leader) {
            TEST(down == (ups >= 2), 16);
            TEST((GetForegroundWindow() == h) == (ups == 3), 17);
            TEST((GetFocus() == h) == (ups == 3), 18);
            TEST(activated == (ups == 3), 19);
            show(h, 20 + ups);
        } else {
            TEST(ups == 1 && down == 1 && activated == 1, 20);
            TEST(acquired == 2 && lost == 1 && GetFocus() == h && GetForegroundWindow() == h, 21);
            TEST(SetFocus(0) == h && GetActiveWindow() == h && !GetFocus(), 22);
            show(h, 11);
        }
        return 0;
    case 0x104:
        TEST(Leader && wp == 'A' && !GetFocus() && !(lp & (1u << 29)), 23);
        system_key = 1;
        return 0;
    case 0x106: {
        TEST(system_key && wp == 'a' && !GetFocus(), 24);
        TEST(!SetFocus(h) && GetFocus() == h && acquired == 3 && lost == 2, 25);
        show(h, 12);
        return 0;
    }
    case 0x100:
        TEST(Leader && wp == 'B' && GetFocus() == h && system_key, 26);
        H other = FindWindowW(L"選択", 0);
        TEST(other && PostMessageW(other, 16, 0, 0), 27);
        TEST(DestroyWindow(h), 28);
        return 0;
    case 16:
        TEST(!Leader && acquired == 1 && lost == 1 && !GetActiveWindow() && !GetFocus(), 29);
        TEST(DestroyWindow(h), 30);
        return 0;
    case 2:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
void start(void) {
    static Class c;
    c.name = Name;
    c.instance = GetModuleHandleW(0);
    c.proc = proc;
    TEST(RegisterClassW(&c), 1);
    H h = CreateWindowExW(0, c.name, c.name, 0x80000000, X, 20, 80, 48, 0, 0, c.instance, 0);
    TEST(h, 2);
    ShowWindow(h, 8);
    if (Leader)
        TEST(SetForegroundWindow(h) && GetForegroundWindow() == h && GetFocus() == h, 3);
    show(h, Leader ? 10 : 20);
    Message m;
    int ok;
    while ((ok = GetMessageW(&m, 0, 0, 0)) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    ExitProcess(ok == 0 ? 0 : 4);
}
