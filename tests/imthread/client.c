// Private runtime invariants: never surface a replacement through an
// existing enumeration. Also test nested and multi-threaded callbacks.
#include "../imenum/api.h"
API void SetLastError(U);
API H CreateThread(H, Word, U (*)(H), H, U, U *);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API U WaitForSingleObject(H, U);
API int GetExitCodeThread(H, U *);
API int ImmGetConversionStatus(H, U *, U *);
API int ImmDisableIME(U);

static H root, d, x, y, z, foreign, other_default, ready, resume;
static U seen, inside, tid;
static int collect(H ic, Word param) {
    CHECK(param == TAG && ic, 4);
    U b = ic == d               ? 1
          : ic == x             ? 2
          : ic == y             ? 4
          : ic == z             ? 8
          : ic == foreign       ? 16
          : ic == other_default ? 32
                                : 0;
    CHECK(b && !(seen & b), 5);
    seen |= b;
    U mode = 0;
    if (ic == foreign || ic == other_default) {
        CHECK(!ImmGetConversionStatus(ic, &mode, 0) && GetLastError() == 6, 6);
    } else {
        CHECK(ImmGetConversionStatus(ic, &mode, 0) && mode == 0x19, 7);
    }
    return 1;
}
static int change(H ic, Word param) {
    CHECK(param == (Word)root, 8);
    if (!inside) {
        CHECK(ic == d && ImmDestroyContext(y), 9);
        z = ImmCreateContext();
        CHECK(z && z != y, 10);
        CHECK(ImmEnumInputContext(0, collect, TAG) && seen == 11, 11);
    } else
        CHECK(inside == 1 && ic == x, 12);
    inside++;
    return 1;
}
static void expect(U owner, U expected) {
    seen = 0;
    CHECK(ImmEnumInputContext(owner, collect, TAG) && seen == expected, 13);
}
static int remember(H ic, Word param) {
    CHECK(ic && param == TAG, 30);
    if (!other_default) {
        CHECK(ic != foreign, 31);
        other_default = ic;
    } else
        CHECK(ic == foreign, 32);
    return 1;
}
static U worker(H w) {
    CHECK(w == root && GetCurrentThreadId() == tid, 14);
    foreign = ImmCreateContext();
    CHECK(foreign && ImmEnumInputContext(0, remember, TAG) && other_default && SetEvent(ready), 15);
    CHECK(WaitForSingleObject(resume, 3000) == 0 && ImmDestroyContext(foreign), 16);
    return 71;
}
void start(void) {
    root = popup(0, 0);
    d = ImmGetContext(root);
    CHECK(d && ImmReleaseContext(root, d), 17);
    x = ImmCreateContext();
    y = ImmCreateContext();
    CHECK(x && y && x != y, 18);
    CHECK(ImmEnumInputContext(0, change, (Word)root) && inside == 2, 19);
    U mode = 0;
    CHECK(!ImmGetConversionStatus(d, &mode, 0) && GetLastError() == 6, 20);
    CHECK(!ImmReleaseContext(root, d) && GetLastError() == 6, 21);
    CHECK(!ImmEnumInputContext(0, 0, 0) && GetLastError() == 87, 22);
    ready = CreateEventW(0, 0, 0, 0);
    resume = CreateEventW(0, 0, 0, 0);
    H thread = CreateThread(0, 0, worker, root, 0, &tid);
    CHECK(ready && resume && thread && WaitForSingleObject(ready, 3000) == 0, 23);
    expect(0, 11);
    expect(GetCurrentThreadId(), 11);
    expect(tid, 48);
    expect(~0u, 59);
    CHECK(!ImmDisableIME(~0u) && GetLastError() == 170, 24);
    expect(~0u, 59);
    CHECK(SetEvent(resume) && WaitForSingleObject(thread, 3000) == 0, 25);
    U code = 0;
    CHECK(GetExitCodeThread(thread, &code) && code == 71, 26);
    CHECK(CloseHandle(thread) && CloseHandle(ready) && CloseHandle(resume), 27);
    SetLastError(42);
    CHECK(!ImmEnumInputContext(tid, collect, TAG) && GetLastError() == 42, 28);
    expect(~0u, 11);
    CHECK(ImmDestroyContext(x) && ImmDestroyContext(z) && DestroyWindow(root), 29);
    ExitProcess(0);
}
