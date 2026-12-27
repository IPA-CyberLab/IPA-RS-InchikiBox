#include "api.h"
static W reference[1024], path[1024];
static char bytes[2048], simple[2048];
static void compare(H me, U native) {
    U n = native ? K32GetProcessImageFileNameW(me, reference, COUNT(reference))
                 : GetModuleFileNameW(0, reference, COUNT(reference));
    U m = native ? K32GetProcessImageFileNameA(me, simple, COUNT(simple))
                 : GetModuleFileNameA(0, simple, COUNT(simple));
    CHECK(n && m && n + 1 < COUNT(reference) && m + 1 < COUNT(simple), 1);
    note(reference[n] == 0 && simple[m] == 0);
    note(native ? reference[0] == '\\' : reference[1] == ':');
    for (U i = 1; i <= 2; ++i) {
        U x = n + i, y = m + i;
        path[n] = path[n + 1] = bytes[m] = bytes[m + 1] = 'Q';
        OBS(!!QueryFullProcessImageNameW(me, native, path, &x));
        note(x == n);
        note(same_text(path, reference, 2 * (n + 1)));
        note(path[n + 1] == 'Q');
        OBS(!!QueryFullProcessImageNameA(me, native, bytes, &y));
        note(y == m);
        note(same_text(bytes, simple, m + 1));
        note(bytes[m + 1] == 'Q');
    }
}
void start(void) {
    H me = GetCurrentProcess();
    compare(me, 0);
    compare(me, 1);
    // Inspect only our own validated PE32+ optional header.
    const unsigned char *base = GetModuleHandleW(0);
    const unsigned char *opt = base + *(const U *)(base + 60) + 24;
    CHECK(*(const W *)opt == 0x20b, 2);
    U version = ((U) * (const W *)(opt + 48) << 16) | *(const W *)(opt + 50);
    OBS(GetProcessVersion(0) == version);
    OBS(GetProcessVersion(GetCurrentProcessId()) == version);
    OBS(GetProcessVersion(0xffffffffu) == 0);
    done();
}
