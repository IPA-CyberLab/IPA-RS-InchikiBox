// Use a tiny popup without activation and observe state inside callbacks.
#include "../editor/windows.h"
API H GetStdHandle(U);
API int GetWindowLongW(H, int);
API int IsWindowEnabled(H);
API int EnableWindow(H, int);
API int IsWindowVisible(H);
API H GetAncestor(H, U);
API H GetDesktopWindow(void);
API H GetWindow(H, U);
API int IsWindow(H);
API int GetWindowRect(H, Rect *);
API int SetWindowPos(H, H, int, int, int, int, U);
static U output[96], used, events, trace;
static void note(U v) {
    if (used >= 95)
        ExitProcess(99);
    output[used++] = v;
}
static Word proc(H h, U msg, Word wp, Word lp) {
    if (msg == 0x1f || msg == 10 || msg == 24) {
        // Record WM_CANCELMODE, WM_ENABLE, WM_SHOWWINDOW and state.
        U ev = (msg == 0x1f ? 1
                : msg == 10 ? 2
                            : 3) +
               4 * !!wp + 8 * !!IsWindowEnabled(h) + 16 * !!IsWindowVisible(h);
        events = (events << 8) | ev;
    }
    if (msg == 0x46 || msg == 0x47 || msg == 24 || msg == 3 || msg == 5 || msg == 0x83)
        trace = trace * 10 + (msg == 0x46   ? 1
                              : msg == 0x47 ? 2
                              : msg == 24   ? 3
                              : msg == 3    ? 4
                              : msg == 5    ? 5
                                            : 6);
    return DefWindowProcW(h, msg, wp, lp);
}
static void observe(H h, int result) {
    note(!!result);
    note(events);
    note(trace);
    note(!!IsWindowEnabled(h));
    note(!!IsWindowVisible(h));
    note(GetWindowLongW(h, -16));
    events = trace = 0;
}
void start(void) {
    static Class c;
    c.name = L"状態";
    c.instance = GetModuleHandleW(0);
    c.proc = proc;
    if (!RegisterClassW(&c))
        ExitProcess(1);
    for (unsigned i = 0; i < 2; i++) {
        H h = CreateWindowExW(0, c.name, L"表示", 0x80000000 | (i ? 0x08000000 : 0), 11, 14, 61, 33,
                              0, 0, c.instance, 0);
        if (!h)
            ExitProcess(4);
        observe(h, IsWindow(h));
        note(GetDesktopWindow() != 0);
        note(!!IsWindow(GetDesktopWindow()));
        note(GetAncestor(h, 1) == GetDesktopWindow());
        note(GetWindow(h, 4) == 0);
        note(GetWindow(h, 5) == 0);
        observe(h, EnableWindow(h, 0));
        observe(h, EnableWindow(h, 0));
        observe(h, EnableWindow(h, 1));
        observe(h, EnableWindow(h, 1));
        if (!i) {
            observe(h, ShowWindow(h, 8));
            observe(h, ShowWindow(h, 8));
            observe(h, ShowWindow(h, 0));
        }
        if (!DestroyWindow(h))
            ExitProcess(5);
        note(!!IsWindow(h));
        note(!!IsWindowEnabled(h));
        note(!!IsWindowVisible(h));
        events = trace = 0;
    }
    output[95] = used;
    U n;
    ExitProcess(
        WriteFile(GetStdHandle(-11), output, sizeof output, &n, 0) && n == sizeof output ? 0 : 2);
}
