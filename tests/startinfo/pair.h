// The child reuses the exact PE selected by the reference harness. The
// report consists of relations only. Paths and handles never leave it.
#include "api.h"
typedef struct {
    U size;
    H descriptor;
    int inherit;
} Security;
typedef struct {
    H process, thread;
    U pid, tid;
} Child;
API int CloseHandle(H);
API W *GetCommandLineW(void);
API U GetModuleFileNameW(H, W *, U);
API U GetModuleFileNameA(H, char *, U);
API int CreateProcessW(const W *, W *, H, H, int, U, H, const W *, Startup *, Child *);
API int CreateProcessA(const char *, char *, H, H, int, U, H, const char *, Startup *, Child *);
API U WaitForSingleObject(H, U);
API U ResumeThread(H);
API int GetExitCodeProcess(H, U *);
API int CreatePipe(H *, H *, Security *, U);
API int SetHandleInformation(H, U, U);
API int IsWindowVisible(H);

static int same_bytes(const char *a, const char *b) {
    if (!a || !b)
        return a == b;
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
static void observe_show(H hwnd, int cmd) {
    note(!!ShowWindow(hwnd, cmd));
    note(!!IsWindowVisible(hwnd));
}
static void child(void) {
    Startup w, a;
    snapshot(&w, 1);
    snapshot(&a, 0);
    note(w.flags & 0x101);
    note(w.show);
    note(a.flags == w.flags && a.show == w.show);
    note(equal(w.title, TITLE));
    note(same_bytes(a.title, TITLE_A));
    if (LOCAL_DESKTOP) {
        note(equal(w.desktop, L"WinSta0\\Default"));
        note(same_bytes(a.desktop, "WinSta0\\Default"));
    }
    for (U i = 0; i < 3; i++) {
        note(w.stream[i] == GetStdHandle(-10u - i));
        note(a.stream[i] == w.stream[i]);
    }
    H input = GetStdHandle(-10), out = GetStdHandle(-11);
    CHECK(input != out && SetStdHandle(-10, out), 10);
    GetStartupInfoW(&w);
    GetStartupInfoA(&a);
    note(GetStdHandle(-10) == out);
    note(w.stream[0] == out);
    note(a.stream[0] == out);
    CHECK(SetStdHandle(-10, input), 11);
    const W *name = L"Inchiki起動表示";
    setup(name, basic, 0, 0);
    H hwnd = make(name);
    CHECK(hwnd, 12);
    note(!IsWindowVisible(hwnd));
    observe_show(hwnd, SHOW ? 0 : 5);
    observe_show(hwnd, SHOW ? 0 : 5);
    observe_show(hwnd, 10);
    observe_show(hwnd, 0);
    GetStartupInfoW(&w);
    note(w.flags & 0x101);
    note(w.show);
    CHECK(DestroyWindow(hwnd) && UnregisterClassW(name, owner()), 13);
    done();
}
void start(void) {
    if (equal(GetCommandLineW(), L"ibox-start-child"))
        child();
    Startup s = {.size = sizeof s};
    Child c;
    Security sa = {sizeof sa, 0, 1};
    H writer, reader;
    CHECK(CreatePipe(s.stream, &writer, &sa, 0) && CreatePipe(&reader, s.stream + 1, &sa, 0), 20);
    CHECK(SetHandleInformation(writer, 1, 0) && SetHandleInformation(reader, 1, 0), 21);
    s.stream[2] = s.stream[1];
    s.flags = 0x101;
    s.show = SHOW;
#if WIDE
    W path[260], command[] = L"ibox-start-child", title[] = TITLE;
    U n = GetModuleFileNameW(0, path, COUNT(path));
    CHECK(n && n < COUNT(path), 22);
    s.title = title;
    CHECK(CreateProcessW(path, command, 0, 0, 1, 4, 0, 0, &s, &c), 23);
#else
    char path[260], command[] = "ibox-start-child", title[] = TITLE_A;
    U n = GetModuleFileNameA(0, path, COUNT(path));
    CHECK(n && n < COUNT(path), 22);
    s.title = title;
#if LOCAL_DESKTOP
    s.desktop = "Other";
    CHECK(!CreateProcessA(path, command, 0, 0, 1, 4, 0, 0, &s, &c) && GetLastError() == 50, 30);
    s.desktop = "WinSta0\\Default";
    s.show = 10;
    CHECK(!CreateProcessA(path, command, 0, 0, 1, 4, 0, 0, &s, &c) && GetLastError() == 87, 31);
    s.show = SHOW;
    s.flags |= 2;
    CHECK(!CreateProcessA(path, command, 0, 0, 1, 4, 0, 0, &s, &c) && GetLastError() == 50, 32);
    s.flags = 0x101;
    CHECK(!CreateProcessA(path, command, 0, 0, 0, 4, 0, 0, &s, &c) && GetLastError() == 87, 33);
#endif
    CHECK(CreateProcessA(path, command, 0, 0, 1, 4, 0, 0, &s, &c), 23);
#endif
    // Snapshot must not depend on the caller's later writes or handles.
    s.show ^= 5;
    title[0] = '!';
    CHECK(CloseHandle(s.stream[0]) && CloseHandle(s.stream[1]) && CloseHandle(writer), 24);
    CHECK(ResumeThread(c.thread) == 1 && !WaitForSingleObject(c.process, 4000), 25);
    U code;
    CHECK(GetExitCodeProcess(c.process, &code) && CloseHandle(c.thread) && CloseHandle(c.process),
          26);
    if (code)
        ExitProcess(code);
    for (U total = 0; total != sizeof output;) {
        U got;
        CHECK(ReadFile(reader, (char *)output + total, sizeof output - total, &got, 0) && got, 27);
        total += got;
    }
    CHECK(CloseHandle(reader), 28);
    used = output[95];
    CHECK(used > 0 && used <= 95, 29);
    done();
}
