// Interpreter-only regression for one-shot overflow handling. The reference
// comparison uses stackrequest, which never attempts to exhaust a stack.
#include "../threadnames/api.h"
typedef unsigned char B;
typedef struct {
    D code, flags;
    Q nested, ip;
} Record;
typedef struct {
    Record *record;
    void *context;
} Info;
typedef struct {
    Q base, allocation;
    D initial, partition;
    Q bytes;
    D state, protect, type, pad;
} Region;
API Q AddVectoredExceptionHandler(D, long (*)(Info *));
API D RemoveVectoredExceptionHandler(Q);
API int SetThreadStackGuarantee(D *);
API void GetCurrentThreadStackLimits(Q *, Q *);
API int _resetstkoflw(void);
API const W *GetCommandLineW(void);
API Q VirtualQuery(const void *, Region *, Q);
static Q lo, hi;
static volatile D hits;
static volatile Q low_frame;
static D total;
enum { HandlerRoom = 16384 };
static long handle(Info *info) {
    CHECK(info && info->record && info->record->code == 0xc00000fdu, 11);
    // This frame and the exception record must fit on the same stack.
    volatile B scratch[1024];
    Q p = (Q)&scratch[0];
    CHECK(p >= lo && p + sizeof scratch < hi && (Q)info->record >= lo && (Q)info->record < hi, 12);
    for (D j = 0; j < 1024; j += 31)
        scratch[j] = (B)(j + 41);
    CHECK(scratch[31] == 72 && scratch[992] == 9, 13);
    hits++;
    return -1;
}
static __declspec(noinline) D walk(D remaining) {
    volatile B local[1024];
    local[0] = (B)remaining;
    local[1023] = (B)(remaining + 11);
    Q frame = (Q)&local[0];
    CHECK(frame >= lo && frame + sizeof local <= hi, 14);
    if (frame < low_frame)
        low_frame = frame;
    CHECK(remaining, 15);
    D frames = hits ? 1 : 1 + walk(remaining - 1);
    CHECK(local[0] == (B)remaining && local[1023] == (B)(remaining + 11), 16);
    return frames;
}
static D run(void *arg) {
    (void)arg;
    D requested = HandlerRoom;
    GetCurrentThreadStackLimits(&lo, &hi);
    CHECK(hi > lo && hi - lo <= 131072, 17);
    CHECK(SetThreadStackGuarantee(&requested) && !requested, 18);
    for (D pass = 0; pass < 2; pass++) {
        hits = 0;
        low_frame = hi;
        D frames = walk(160);
        CHECK(hits == 1 && frames >= 20 && low_frame - lo >= HandlerRoom, 19);
        total += hits;
        Region r;
        CHECK(VirtualQuery((const void *)low_frame, &r, sizeof r) == sizeof r, 20);
        CHECK(r.state == 0x1000 && r.protect == 4, 21);
        CHECK(_resetstkoflw(), 22);
        CHECK(VirtualQuery((const void *)low_frame, &r, sizeof r) == sizeof r, 23);
        CHECK(r.state == 0x1000 && r.protect == 0x104, 24);
        D n = 0;
        CHECK(SetThreadStackGuarantee(&n) && n == HandlerRoom, 25);
    }
    return 49;
}
void start(void) {
    (void)finish;
    (void)number;
    // Do not enter the deep call path on an ordinary command line.
    const W *cmd = GetCommandLineW();
    D n = 0;
    while (cmd[n])
        n++;
    static const W option[] = L" private";
    CHECK(n >= 8, 26);
    for (D i = 0; i < 8; i++)
        CHECK(cmd[n - 8 + i] == option[i], 27);
    Q token = AddVectoredExceptionHandler(1, handle);
    CHECK(token && run(0) == 49, 28);
    D code = 0;
    Q child = CreateThread(0, 131072, run, 0, 0x10000, 0);
    CHECK(child && !WaitForSingleObject(child, 5000), 29);
    CHECK(GetExitCodeThread(child, &code) && code == 49 && CloseHandle(child), 30);
    CHECK(total == 4 && RemoveVectoredExceptionHandler(token), 31);
    ExitProcess(0);
}
