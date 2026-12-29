// Offline only. A handler cannot replace the CPU diagnosis with its
// own record or move the resume stack outside the current thread.
#include "../msirec/api.h"
typedef struct {
    D code, flags;
    Q nested, address;
    D count, pad;
    Q argument[2];
} Record;
typedef struct {
    Record *record;
    B *context;
} Info;
API Q AddVectoredExceptionHandler(D, long (*)(Info *));
static long resume(Info *info) {
    Record *r = info->record;
    CHECK(r->code == 0xc0000005u && r->count == 2 && r->argument[0] == 1 &&
              r->argument[1] == 0x7ffe0296, 8);
    r->argument[0] = 8;
    r->argument[1] = 0x7788991100ull;
#ifdef __aarch64__
    Q *sp = (Q *)(info->context + 256);
#else
    Q *sp = (Q *)(info->context + 152);
#endif
    CHECK(*sp, 9);
    *sp = 0;
    return -1;
}
void start(void) {
    CHECK(AddVectoredExceptionHandler(1, resume), 1);
    *(volatile B *)0x7ffe0296 = 3;
    ExitProcess(2);
}
