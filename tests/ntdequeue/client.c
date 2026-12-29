// NtRemoveIoCompletion reports the dequeue result separately from the
// status posted to the port. Only synthetic, private completion tokens.
#include "../msipkg/output.h"
API Q GetModuleHandleW(const W *);
API Q GetProcAddress(Q, const char *);
API Q CreateIoCompletionPort(Q, Q, Q, D);
API int PostQueuedCompletionStatus(Q, D, Q, Q);
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API D WaitForSingleObject(Q, D);
API Q CreateEventW(void *, int, int, const W *);
API void SetLastError(D);
API D GetLastError(void);
API void Sleep(D);
typedef struct {
    D status, padding;
    Q information;
} Result;
typedef D (*Remove)(Q, Q *, Q *, Result *, const Q *);
typedef D (*Create)(Q *, D, void *);
typedef D (*Associate)(Q, Q, Q, Q, Q, D, Q, B *);
static Q port;
static const Q key = 0x123456789abcdef0ull, context = 0x78abcdeffedcba01ull;
static D producer(void *p) {
    (void)p;
    Sleep(5);
    CHECK(PostQueuedCompletionStatus(port, 789, key, context), 12);
    return 0;
}
void start(void) {
    Q nt = GetModuleHandleW(L"ntdll.dll");
    Remove pop = (Remove)GetProcAddress(nt, "NtRemoveIoCompletion");
    Create make = (Create)GetProcAddress(nt, "NtCreateWaitCompletionPacket");
    Associate link = (Associate)GetProcAddress(nt, "NtAssociateWaitCompletionPacket");
    CHECK(pop && make && link, 1);
    port = CreateIoCompletionPort(~(Q)0, 0, 0, 1);
    CHECK(port, 2);
    Q k = 1, ctx = 2, zero = 0, soon = (Q)-20000, later = (Q)-20000000;
    Result r = {3, 0, 4};
    SetLastError(0x4321);
    CHECK(pop(port, &k, &ctx, &r, &zero) == 258 && GetLastError() == 0x4321, 3);
    CHECK(pop(port, &k, &ctx, &r, &soon) == 258 && GetLastError() == 0x4321, 4);
    append("unchanged=");
    number(k == 1 && ctx == 2 && r.status == 3 && r.information == 4);
    CHECK(PostQueuedCompletionStatus(port, 456, key, context), 5);
    CHECK(!pop(port, &k, &ctx, &r, 0) && k == key && ctx == context && !r.status &&
              r.information == 456,
          6);
    Q t = CreateThread(0, 0, producer, 0, 0, 0);
    CHECK(t, 7);
    SetLastError(123);
    CHECK(!pop(port, &k, &ctx, &r, &later) && GetLastError() == 123, 8);
    CHECK(k == key && ctx == context && !r.status && r.information == 789, 9);
    CHECK(WaitForSingleObject(t, 2000) == 0 && CloseHandle(t), 10);
    Q packet = 0, event = CreateEventW(0, 0, 1, 0);
    CHECK(event && !make(&packet, 0x1f0001, 0) && packet, 11);
    CHECK(!link(packet, port, event, context, key, 0xc0000022, 987, 0), 13);
    CHECK(!pop(port, &k, &ctx, &r, &zero) && k == context && ctx == key, 14);
    CHECK(r.status == 0xc0000022 && r.information == 987, 15);
    CHECK(CloseHandle(event) && CloseHandle(packet) && CloseHandle(port), 16);
    CHECK(pop(port, &k, &ctx, &r, &zero) == 0xc0000008, 17);
    append(" poll=258 timer=258 posts=2 status=separate closed=1");
    finish(0);
}
