// Switch the stack explicitly. The TEB's system stack bounds must remain
// unchanged and an exception must resume in this same private allocation.
#include "../msipkg/output.h"
typedef struct {
    D code, flags;
    Q nested, address;
    D count, pad;
    Q value;
} Record;
typedef struct {
    Record *record;
    B *context;
} Info;
API Q AddVectoredExceptionHandler(D, long (*)(Info *));
API D RemoveVectoredExceptionHandler(Q);
API void RaiseException(D, D, D, const Q *);
API void GetCurrentThreadStackLimits(Q *, Q *);
API Q VirtualAlloc(Q, Q, D, D);
API D VirtualFree(Q, Q, D);
extern void switch_stack(Q top);
static Q lower, upper, first, end, rejected;
static volatile D events;
static long handler(Info *info) {
    Q lo, hi;
    GetCurrentThreadStackLimits(&lo, &hi);
    CHECK(lo == lower && hi == upper && (Q)&lo >= first && (Q)&lo < end, 10);
    Record *r = info->record;
    CHECK(r->code == 0xe1200155u && r->count == 1 && r->value == 917, 11);
#ifdef __aarch64__
    Q *sp = (Q *)(info->context + 256);
#else
    Q *sp = (Q *)(info->context + 152);
#endif
    CHECK(*sp >= first && *sp < end && !(*sp & 15), 12);
    if (rejected)
        *sp = rejected;
    events++;
    return -1;
}
void inner(void) {
    Q v = 917, lo, hi;
    CHECK((Q)&v >= first && (Q)&v < end, 20);
    GetCurrentThreadStackLimits(&lo, &hi);
    CHECK(lo == lower && hi == upper && ((Q)&v < lo || (Q)&v >= hi), 21);
    RaiseException(0xe1200155u, 0, 1, &v);
    CHECK(v == 917, 22);
}
void start(void) {
    GetCurrentThreadStackLimits(&lower, &upper);
    Q token = AddVectoredExceptionHandler(1, handler);
    CHECK(token && lower < upper, 30);
    if (private_profile()) {
        rejected = VirtualAlloc(0, 65536, 0x3000, 4);
        CHECK(rejected, 31);
        rejected += 65504;
    }
    for (D i = 0; i < 2; i++) {
        Q size = i ? 5 * 1024 * 1024 : 65536;
        first = VirtualAlloc(0, size, 0x3000, 4);
        CHECK(first && !(first & 15), 32);
        end = first + size;
        switch_stack(end - 32);
        CHECK(events == i + 1 && VirtualFree(first, 0, 0x8000), 33);
    }
    CHECK(RemoveVectoredExceptionHandler(token), 34);
    append("resumed=");
    number(events);
    finish(0);
}
