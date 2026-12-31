// Hidden, process-private window. The callback waits on both a timeout
// and an event that only another guest thread in this process can signal.
#include "../editor/windows.h"
API H CreateEventW(H, int, int, const W *);
API H CreateThread(H, Word, U (*)(H), H, U, U *);
API int SetEvent(H);
API U GetLastError(void);
API void SetLastError(U);
API U GetCurrentThreadId(void);
API U WaitForSingleObject(H, U);
API U WaitForMultipleObjects(U, const H *, int, U);
API void Sleep(U);
API Word SendMessageW(H, U, Word, Word);
API H GetStdHandle(U);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static H wake, quiet;
static U caller;
static U worker(H p) {
    CHECK(p == wake && GetCurrentThreadId() != caller, 20);
    SetLastError(7654);
    CHECK(SetEvent(p), 21);
    return 17;
}
static Word proc(H window, U msg, Word wp, Word lp) {
    if (msg != 0x8041 && msg != 0x8042)
        return DefWindowProcW(window, msg, wp, lp);
    CHECK(GetCurrentThreadId() == caller, 5);
    SetLastError(2345);
    CHECK(WaitForSingleObject(quiet, 1) == 258 && GetLastError() == 2345, 6);
    CHECK(WaitForSingleObject((H)0, 2000) == ~0u && GetLastError() == 6, 7);
    H thread = CreateThread(0, 0, worker, wake, 0, 0);
    CHECK(thread, 8);
    H pair[] = {quiet, wake};
    SetLastError(3456);
    CHECK(WaitForMultipleObjects(2, pair, 0, 3000) == 1 && GetLastError() == 3456, 9);
    CHECK(WaitForSingleObject(wake, 0) == 258, 10);
    CHECK(WaitForSingleObject(thread, 3000) == 0 && CloseHandle(thread), 11);
    Sleep(1);
    CHECK(GetCurrentThreadId() == caller, 12);
    return wp + lp;
}
void start(void) {
    static Class c;
    c.instance = GetModuleHandleW(0);
    c.name = L"IB.MessageWait.3D83";
    c.proc = proc;
    CHECK(RegisterClassW(&c), 1);
    caller = GetCurrentThreadId();
    quiet = CreateEventW(0, 0, 0, 0);
    wake = CreateEventW(0, 0, 0, 0);
    H w = CreateWindowExW(0, c.name, L"Wait", 0, 0, 0, 96, 64, 0, 0, c.instance, 0);
    CHECK(w && quiet && wake, 2);
    CHECK(SendMessageW(w, 0x8041, 0x100000001ull, 7) == 0x100000008ull, 3);
    CHECK(PostMessageW(w, 0x8042, 12, 13), 4);
    Message m;
    CHECK(GetMessageW(&m, w, 0x8042, 0x8042) == 1 && DispatchMessageW(&m) == 25, 13);
    CHECK(DestroyWindow(w) && CloseHandle(quiet) && CloseHandle(wake), 14);
    U written;
    CHECK(WriteFile(GetStdHandle(-11), "8,25", 4, &written, 0) && written == 4, 15);
    ExitProcess(0);
}
