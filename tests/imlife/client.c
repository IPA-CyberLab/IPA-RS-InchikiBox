// When does a thread acquire its first input context? The two writers
// run in sequence. Only publish relative identities for our own process.
#include "../imenum/api.h"
typedef U D;
typedef H Q;
API void SetLastError(U);
API H CreateThread(H, Word, U (*)(H), H, U, U *);
API U WaitForSingleObject(H, U);
API int GetExitCodeThread(H, U *);
#include "../msipkg/report.h"
static H private_context, associated;
static U count, order;
static int each(H ic, Word arg) {
    CHECK(arg == TAG, 4);
    U kind = !ic ? 0 : ic == private_context ? 1 : ic == associated ? 3 : 2;
    if (++count <= 9)
        order = 10 * order + kind;
    return 1;
}
static void list(U tid) {
    count = order = 0;
    SetLastError(42);
    int result = ImmEnumInputContext(tid, each, TAG);
    U status = GetLastError();
    if (pos)
        append(",");
    number(!!result);
    append(",");
    number(status);
    append(",");
    number(count);
    append(",");
    number(order);
}
static void lifetime(void) {
    private_context = ImmCreateContext();
    list(0);
    if (private_context)
        CHECK(ImmDestroyContext(private_context), 5);
    private_context = 0;
    list(0);
}
static U worker(H p) {
    CHECK(!p, 6);
    list(0);
    lifetime();
    list(~0u);
    return 72;
}
void start(void) {
    list(0);
    list(GetCurrentThreadId());
    list(~0u);
    lifetime();
    U tid = 0, code = 0;
    H t = CreateThread(0, 0, worker, 0, 0, &tid);
    CHECK(t && !WaitForSingleObject(t, 5000), 7);
    CHECK(GetExitCodeThread(t, &code) && code == 72 && CloseHandle(t), 8);
    list(tid);
    list(~0u);
    H root = popup(0, 0);
    associated = ImmGetContext(root);
    if (associated)
        CHECK(ImmReleaseContext(root, associated), 9);
    list(0);
    list(~0u);
    CHECK(DestroyWindow(root), 10);
    list(0);
    finish(0);
}
