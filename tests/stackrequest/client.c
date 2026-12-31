// Measure requested and reported stack sizes without consuming the reserve.
#include "../threadnames/api.h"
API int SetThreadStackGuarantee(D *);
API void GetCurrentThreadStackLimits(Q *, Q *);
static void field(D n) {
    if (pos)
        append(",");
    number(n);
}
static void sample(D request, int relative) {
    D size = request;
    SetLastError(271);
    int ok = SetThreadStackGuarantee(&size);
    D last = GetLastError();
    field(!!ok);
    field(relative && size == request ? ~0u : size);
    field(last);
}
static D run(void *arg) {
    (void)arg;
    Q low, high, a, b;
    GetCurrentThreadStackLimits(&low, &high);
    CHECK(low < high && high - low < 0x40000000u, 11);
    static const D values[] = {0, 1, 0, 4096, 0, 8193, 0, 1, 0, 16384, 0};
    for (D i = 0; i < sizeof values / sizeof values[0]; i++)
        sample(values[i], 0);
    sample((D)(high - low) + 65536, 1);
    sample(0, 0);
    GetCurrentThreadStackLimits(&a, &b);
    field(low == a && high == b);
    return 57;
}
void start(void) {
    CHECK(run(0) == 57, 12);
    D status = 0;
    Q thread = CreateThread(0, 131072, run, 0, 0x10000, 0);
    CHECK(thread && !WaitForSingleObject(thread, 5000), 13);
    CHECK(GetExitCodeThread(thread, &status) && status == 57 && CloseHandle(thread), 14);
    sample(0, 0);
    finish(0);
}
