// Two unmodified Win64 guests on the same virtual monitor. Do not pump
// messages during an observation. The reader cannot use an owner's stack.
#include "../wpbase/api.h"
API const W *GetCommandLineW(void);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API U WaitForSingleObject(H, U);
API H MonitorFromWindow(H, U);
API int GetSystemMetrics(int);
API U GetDpiForWindow(H);
API U GetDpiForSystem(void);

static H changed, ack;
static const W title[] = L"作業中の窓";
static void rendezvous(void) {
    CHECK(SetEvent(changed) && !WaitForSingleObject(ack, 5000), 10);
}
static void writer(void) {
    setup(parent_name, basic, 0, 0);
    H h = CreateWindowExW(0, parent_name, title, 0x80000000, 12, 14, 128, 72, 0, 0, owner(), 0);
    CHECK(h, 11);
    rendezvous();
    CHECK(!ShowWindow(h, 8), 12);
    rendezvous();
    U p[11] = {sizeof p, 0, 8, 23, 42, ~0u, ~0u, -240, 17, -112, 89};
    CHECK(SetWindowPlacement(h, p), 13);
    rendezvous();
    const U cmds[] = {7, 3, 7, 9, 9, 0};
    for (U i = 0; i < COUNT(cmds); i++) {
        CHECK(ShowWindow(h, cmds[i]), 14 + i);
        rendezvous();
    }
    CHECK(DestroyWindow(h) && UnregisterClassW(parent_name, owner()), 21);
    rendezvous();
}
static void read_back(H h, U phase) {
    int visible = phase > 0 && phase != 8;
    int iconic = phase == 3 || phase == 5;
    int zoom = phase == 4 || phase == 6;
    int normalX = phase < 2 ? 12 : -240, normalY = phase < 2 ? 14 : 17;
    int x = zoom ? 0 : iconic ? -32000 : normalX;
    int y = zoom ? 0 : iconic ? -32000 : normalY;
    int width = zoom ? GetSystemMetrics(0) : iconic ? 160 : 128;
    int height = zoom ? GetSystemMetrics(1) : iconic ? 28 : 72;
    U info[15] = {sizeof info}, p[11] = {sizeof p};
    Rect r, c;
    CHECK(GetWindowInfo(h, info) && GetWindowPlacement(h, p), 32);
    CHECK(GetWindowRect(h, &r) && GetClientRect(h, &c), 33);
    CHECK(IsWindowVisible(h) == visible && !!IsIconic(h) == iconic && !!IsZoomed(h) == zoom, 34);
    CHECK(r.x == x && r.y == y && r.right == x + width && r.bottom == y + height, 35);
    CHECK(!c.x && !c.y && c.right == (iconic ? 0 : width) && c.bottom == (iconic ? 0 : height), 36);
    CHECK((int)info[1] == r.x && (int)info[2] == r.y && (int)info[3] == r.right &&
              (int)info[4] == r.bottom,
          37);
    CHECK((int)info[5] == x && (int)info[6] == y && (int)info[7] == x + c.right &&
              (int)info[8] == y + c.bottom,
          38);
    CHECK(info[9] == (0x84000000u | (visible ? 0x10000000 : 0) | (zoom ? 0x01000000 : 0) |
                      (iconic ? 0x20000000 : 0)),
          39);
    CHECK(info[10] == (visible ? 0x20000800u : 0) && info[11] == (U)(zoom || phase == 7), 40);
    CHECK(!info[12] && !info[13] && (W)info[14] && (info[14] >> 16) == 0x500, 41);
    CHECK(p[0] == sizeof p && p[1] == (zoom || phase == 5 ? 2u : 0u) &&
              p[2] == (iconic ? 2u
                       : zoom ? 3u
                              : 1u),
          42);
    CHECK((int)p[3] == (phase < 2    ? -1
                        : phase == 2 ? 23
                                     : -32000) &&
              (int)p[4] == (phase < 2    ? -1
                            : phase == 2 ? 42
                                         : -32000),
          43);
    CHECK((int)p[7] == normalX && (int)p[8] == normalY && (int)p[9] == normalX + 128 &&
              (int)p[10] == normalY + 72,
          44);
    CHECK(!!MonitorFromWindow(h, 0) == (zoom || phase < 2) && MonitorFromWindow(h, 2), 45);
    CHECK(GetDpiForWindow(h) == GetDpiForSystem() && GetDpiForWindow(h) == 96, 46);
    // A stricter local broker policy for foreign windows, tested only here.
    p[7] = 1;
    p[9] = 129;
    CHECK(!SetWindowPlacement(h, p) && GetLastError() == 5, 47);
    CHECK(GetWindowPlacement(h, p) && (int)p[7] == normalX, 48);
}
static void reader(void) {
    H h = 0;
    for (U i = 0; i < 10; i++) {
        CHECK(!WaitForSingleObject(changed, 5000), 30);
        H found = FindWindowW(parent_name, title);
        if (i < 9) {
            CHECK(found && (!h || h == found), 31);
            h = found;
            read_back(h, i);
        } else {
            U data[15] = {sizeof data};
            CHECK(!found && !GetWindowInfo(h, data) && GetLastError() == 1400, 49);
            CHECK(!GetWindowPlacement(h, data) && GetLastError() == 1400, 50);
        }
        CHECK(SetEvent(ack), 51);
    }
}
void start(void) {
    const W *s = GetCommandLineW();
    U n = 0;
    while (s[n])
        n++;
    CHECK(n > 2 && s[n - 2] == ' ' && (s[n - 1] == '1' || s[n - 1] == '2'), 52);
    changed = CreateEventW(0, 0, 0, L"窓を変更");
    ack = CreateEventW(0, 0, 0, L"窓を確認");
    CHECK(changed && ack, 53);
    if (s[n - 1] == '1')
        writer();
    else
        reader();
    CHECK(CloseHandle(changed) && CloseHandle(ack), 54);
    ExitProcess(0);
}
