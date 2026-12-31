// Use only the guest's input state. No global input settings are changed.
#include "../editor/windows.h"
#define CHECK(c, e)                                                                                \
    do {                                                                                           \
        if (!(c))                                                                                  \
            ExitProcess(e);                                                                        \
    } while (0)
API const W *GetCommandLineW(void);
API U GetCurrentThreadId(void);
API U GetLastError(void);
API H CreateThread(H, Word, U (*)(H), H, U, U *);
API U WaitForSingleObject(H, U);
API int GetExitCodeThread(H, U *);
API int ImmDisableIME(U);
API H ImmCreateContext(void);
API int ImmDestroyContext(H);
API H ImmAssociateContext(H, H);
API int ImmEnumInputContext(U, int (*)(H, Word), Word);
static W test;
static U called;
static int any(H ic, Word p) {
    CHECK(ic && p == 123, 2);
    called++;
    return 1;
}
static U worker(H arg) {
    CHECK(!arg, 3);
    H ic = ImmCreateContext();
    if (test == 'p')
        CHECK(!ic && GetLastError() == 50, 4);
    else
        CHECK(ic && ImmDestroyContext(ic), 5);
    return 72;
}
static Word procedure(H w, U m, Word wp, Word lp) {
    if (m == 129 && test == 'n')
        CHECK(ImmDisableIME(0), 6);
    if (m == 1 && test == 'c')
        CHECK(!ImmDisableIME(0) && GetLastError() == 170, 7);
    return DefWindowProcW(w, m, wp, lp);
}
void start(void) {
    const W *cmd = GetCommandLineW();
    U n = 0;
    while (cmd[n])
        n++;
    CHECK(n, 8);
    test = cmd[n - 1];
    CHECK(!ImmDisableIME(~1u) && GetLastError() == 87, 9);
    if (test == 'p')
        CHECK(ImmDisableIME(~0u), 10);
    else if (test == 'i')
        CHECK(ImmDisableIME(GetCurrentThreadId()), 11);
    else if (test == 't')
        CHECK(ImmDisableIME(0), 12);
    else if (test == 'b') {
        H x = ImmCreateContext();
        CHECK(x && !ImmDisableIME(~0u) && GetLastError() == 170 && ImmDestroyContext(x), 13);
        CHECK(ImmDisableIME(0), 14);
    } else
        CHECK(test == 'n' || test == 'c', 15);
    Class cls = {0, procedure, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"InchikiDisable"};
    CHECK(RegisterClassW(&cls), 16);
    H root = CreateWindowExW(0, cls.name, L"", 0x80000000, 0, 0, 96, 42, 0, 0, cls.instance, 0);
    CHECK(root, 17);
    H w = CreateWindowExW(0, cls.name, L"", 0x40000000, 2, 2, 80, 24, root, (H)1, cls.instance, 0);
    CHECK(w, 18);
    H d = ImmGetContext(w);
    if (test == 'c') {
        CHECK(d && ImmReleaseContext(w, d) && !ImmDisableIME(0) && GetLastError() == 170, 19);
    } else {
        CHECK(!d && !ImmGetContext(root), 20);
        CHECK(!ImmCreateContext() && GetLastError() == 50, 21);
        CHECK(!ImmAssociateContext(w, 0) && GetLastError() == 50, 22);
    }
    CHECK(ImmEnumInputContext(0, any, 123) && called == (test == 'c'), 23);
    CHECK(DestroyWindow(root), 24);
    H thread = CreateThread(0, 0, worker, 0, 0, 0);
    U code = 0;
    CHECK(thread && WaitForSingleObject(thread, 3000) == 0 && GetExitCodeThread(thread, &code) &&
              code == 72 && CloseHandle(thread),
          25);
    ExitProcess(0);
}
