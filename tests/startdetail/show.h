// Two PE subsystems and two styles. One suspended child per invocation.
// Only the last digit of the parent's own command line selects a case.
#include "../startinfo/api.h"
typedef struct {
    H process, thread;
    U pid, tid;
} Child;
API W *GetCommandLineW(void);
API U GetModuleFileNameW(H, W *, U);
API int CreateProcessW(const W *, W *, H, H, int, U, H, const W *, Startup *, Child *);
API U WaitForSingleObject(H, U);
API U ResumeThread(H);
API int GetExitCodeProcess(H, U *);
API int IsWindowVisible(H);
static W path[512], command[] = L"ibox-start-test-0";
static U state;
static void bit(int flag) {
    state = (state << 1) | !!flag;
}
static void read_info(U show) {
    Startup w;
    GetStartupInfoW(&w);
    bit(w.flags & 1);
    bit(w.show == show);
}
static void inspect(H window, U cmd, U show) {
    bit(ShowWindow(window, cmd));
    bit(IsWindowVisible(window));
    read_info(show);
}
static void run_child(U mode, U show) {
    const W *name = L"起動表示の比較";
    read_info(show);
    setup(name, basic, 0, 0);
    U style = (mode & 1) ? 0x00cf0000 : 0x80000000u;
    H window = CreateWindowExW(0, name, L"Show", style, 20, 24, 240, 118, 0, 0, owner(), 0);
    CHECK(window, 11);
    bit(IsWindowVisible(window));
    static const U commands[] = {5, 0, 1, 10};
    U cmd = commands[mode >> 1];
    inspect(window, cmd, show);
    inspect(window, cmd, show);
    inspect(window, 10, show);
    inspect(window, 0, show);
    CHECK(DestroyWindow(window) && UnregisterClassW(name, owner()), 12);
    ExitProcess(0x31000000 | state);
}
void start(void) {
    W *line = GetCommandLineW();
    U count = 0;
    while (line[count])
        ++count;
    CHECK(count && line[count - 1] >= '0' && line[count - 1] <= '7', 1);
    U mode = line[count - 1] - '0';
    command[COUNT(command) - 2] = line[count - 1];
    U show = (mode >> 1) == 1 ? 5 : 0;
    if (equal(line, command))
        run_child(mode, show);
    U n = GetModuleFileNameW(0, path, COUNT(path));
    CHECK(n && n < COUNT(path), 2);
    Startup s = {.size = sizeof s, .flags = 1, .show = (W)show};
    Child c;
    CHECK(CreateProcessW(path, command, 0, 0, 0, 4, 0, 0, &s, &c), 3);
    CHECK(ResumeThread(c.thread) == 1 && !WaitForSingleObject(c.process, 4000), 4);
    U code;
    CHECK(GetExitCodeProcess(c.process, &code) && CloseHandle(c.thread) && CloseHandle(c.process),
          5);
    if ((code & 0xfff80000) != 0x31000000)
        ExitProcess(code ? code : 6);
    note(mode);
    for (U i = 19; i; --i)
        note((code >> (i - 1)) & 1);
    done();
}
