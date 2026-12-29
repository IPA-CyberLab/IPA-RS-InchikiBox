// Observe only the guest privilege level or the exception for this read.
// No system state is written, and the handler accepts only this one site.
#include "../msipkg/output.h"
extern Q query(void);
extern void read_level(void), after(void);
typedef struct {
    D code, flags;
    void *next;
    Q address;
    D count;
} Record;
typedef struct {
    Record *record;
    B *context;
} Info;
API void *AddVectoredExceptionHandler(D, long (*)(Info *));
API D RemoveVectoredExceptionHandler(void *);
static volatile D seen, code, count, flags;
static long observe(Info *info) {
    Record *r = info->record;
    if (r->address != (Q)read_level || seen || (r->code != 0xc000001d && r->code != 0xc0000096))
        return 0;
#ifdef __aarch64__
    Q *pc = (Q *)(info->context + 264);
    CHECK(*(Q *)(info->context + 8 + 16 * 8) == 85, 10);
#else
    Q *pc = (Q *)(info->context + 248);
#endif
    CHECK(*pc == (Q)read_level, 11);
    code = r->code;
    count = r->count;
    flags = r->flags;
    ++seen;
    *pc = (Q)after;
    return -1;
}
void start(void) {
    void *handler = AddVectoredExceptionHandler(1, observe);
    CHECK(handler, 1);
    Q value = query();
    CHECK(RemoveVectoredExceptionHandler(handler) && value < 256, 2);
    append("value=");
    number(value);
    append(" exceptions=");
    number(seen);
    append(" code=");
    number(code);
    append(" args=");
    number(count);
    append(" flags=");
    number(flags);
    finish(0);
}
