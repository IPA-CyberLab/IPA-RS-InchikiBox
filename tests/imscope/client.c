// Compare caller, explicit thread, and process selectors in the presence
// of a second private thread. Never record raw handles or thread IDs.
#include "../imenum/api.h"
typedef U D;
typedef H Q;
API void SetLastError(U);
API H CreateThread(H, Word, U (*)(H), H, U, U *);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API U WaitForSingleObject(H, U);
API int GetExitCodeThread(H, U *);
#include "../msipkg/report.h"
static H def, first, second, last, sibling, ready, resume;
static U count, mask, order;
static void field(U n) {
    if (pos)
        append(",");
    number(n);
}
static int each(H ic, Word arg) {
    CHECK(arg == TAG, 4);
    U bit = !ic             ? 0
            : ic == def     ? 1
            : ic == first   ? 2
            : ic == second  ? 3
            : ic == last    ? 4
            : ic == sibling ? 5
                            : 6;
    if (++count <= 9)
        order = order * 10 + bit;
    mask |= 1u << bit;
    return 1;
}
static void list(U tid) {
    count = mask = order = 0;
    SetLastError(42);
    int ret = ImmEnumInputContext(tid, each, TAG);
    U status = GetLastError();
    field(!!ret);
    field(status);
    field(count);
    field(mask);
    field(order);
}
static U worker(H p) {
    CHECK(!p, 5);
    sibling = ImmCreateContext();
    CHECK(SetEvent(ready) && !WaitForSingleObject(resume, 4000), 6);
    if (sibling)
        CHECK(ImmDestroyContext(sibling), 7);
    return 71;
}
void start(void) {
    H w = popup(0, 0);
    def = ImmGetContext(w);
    if (def)
        CHECK(ImmReleaseContext(w, def), 8);
    first = ImmCreateContext();
    second = ImmCreateContext();
    list(0);
    if (first)
        CHECK(ImmDestroyContext(first), 9);
    first = 0;
    last = ImmCreateContext();
    list(0);
    ready = CreateEventW(0, 0, 0, 0);
    resume = CreateEventW(0, 0, 0, 0);
    CHECK(ready && resume, 10);
    U tid = 0, status = 0;
    H t = CreateThread(0, 0, worker, 0, 0, &tid);
    CHECK(t && !WaitForSingleObject(ready, 4000), 11);
    list(0);
    list(GetCurrentThreadId());
    list(tid);
    list(1);
    list(~0u);
    CHECK(SetEvent(resume) && !WaitForSingleObject(t, 4000), 12);
    CHECK(GetExitCodeThread(t, &status) && status == 71, 13);
    CHECK(CloseHandle(t) && CloseHandle(ready) && CloseHandle(resume), 14);
    list(1);
    list(~0u);
    if (second)
        CHECK(ImmDestroyContext(second), 15);
    if (last)
        CHECK(ImmDestroyContext(last), 16);
    CHECK(DestroyWindow(w), 17);
    finish(0);
}
