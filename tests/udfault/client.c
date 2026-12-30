// Fixed, image-resident leaf functions. Neither handler writes to code.
// Only the Linux negative test supplies the trailing argument.
#include "../ucrtdll/api.h"
typedef struct {
    D code, flags;
    Q parent, address;
    D count, pad;
    Q args[15];
} Record;
typedef struct {
    Record *record;
    Q *context;
} Info;
_Static_assert(sizeof(Record) == 152 && sizeof(Info) == 16, "Win64 exception record");
typedef long (*Filter)(Info *);
API H AddVectoredExceptionHandler(D, Filter);
API H AddVectoredContinueHandler(D, Filter);
API D RemoveVectoredExceptionHandler(H);
API D RemoveVectoredContinueHandler(H);
API W *GetCommandLineW(void);
typedef D (*Call)(void);
extern D site0(void), site1(void), site2(void);
#if defined(__aarch64__)
enum { Value = 1, Sp = 32, Ip = 33, Stride = 4, Length = 4, Alignment = 0 };
__asm__(".text\n.p2align 2\n"
        ".globl site0\nsite0:\n udf #0\n ret\n"
        ".globl site1\nsite1:\n nop\n udf #0x3456\n ret\n"
        ".globl site2\nsite2:\n nop\n nop\n udf #0xffff\n ret\n");
#else
enum { Value = 15, Sp = 19, Ip = 31, Stride = 1, Length = 2, Alignment = 8 };
__asm__(".text\n.p2align 4\n"
        ".globl site0\nsite0:\n ud2\n ret\n"
        ".globl site1\nsite1:\n nop\n ud2\n ret\n"
        ".globl site2\nsite2:\n nop\n nop\n ud2\n ret\n");
#endif
static Q volatile fault;
static D volatile answer;
static long before(Info *i) {
    note(1);
    note(i->record->code);
    note(i->record->flags);
    note(!i->record->parent);
    note(i->record->count);
    note(i->record->address == fault);
    note(i->context[Ip] == fault);
    note(i->context[Sp] % 16 == Alignment);
    return 0;
}
static long resume(Info *i) {
    // Never resume an unrelated exception or a fault outside the test leaf.
    CHECK(i->record->address == fault && i->context[Ip] == fault, 7);
    note(2);
    note(i->record->code);
    note(i->record->count);
    i->context[Value] = answer;
    i->context[Ip] += Length;
    return -1;
}
static long after(Info *i) {
    note(3);
    note(i->context[Ip] == fault + Length);
    note(i->context[Value] == answer);
    return 0;
}
static void run(Call f, D prefix) {
    fault = (Q)f + prefix * Stride;
    answer = 0x75200000u + prefix;
    D result = f();
    note(result);
    CHECK(result == answer, 8);
}
static int unhandled(void) {
    static const W suffix[] = L" --unhandled";
    W *s = GetCommandLineW();
    D n = 0;
    while (s[n])
        n++;
    if (n < COUNT(suffix))
        return 0;
    for (D i = 0; i < COUNT(suffix); i++)
        if (s[n + 1 - COUNT(suffix) + i] != suffix[i])
            return 0;
    return 1;
}
void start(void) {
    if (unhandled()) {
        site1();
        ExitProcess(9);
    }
    H last = AddVectoredExceptionHandler(0, resume);
    H first = AddVectoredExceptionHandler(1, before);
    H done = AddVectoredContinueHandler(1, after);
    CHECK(first && last && done, 1);
    run(site0, 0);
    run(site1, 1);
    run(site2, 2);
    CHECK(RemoveVectoredExceptionHandler(first), 2);
    run(site0, 0);
    CHECK(RemoveVectoredContinueHandler(done), 3);
    run(site1, 1);
    CHECK(RemoveVectoredExceptionHandler(last), 4);
    finish();
}
