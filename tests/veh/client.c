// Self-contained, continuable software exceptions and one intentional guest
// breakpoint. The first and last handlers run entirely inside this PE.
typedef unsigned int U32;
typedef unsigned long long U64;
typedef struct Rec {
    U32 code, flags;
    struct Rec *parent;
    void *at;
    U32 n;
    U64 args[15];
} Rec;
typedef struct {
    Rec *record;
    U64 *context;
} Info;
typedef long (*Handler)(Info *);
__declspec(dllimport) void *AddVectoredExceptionHandler(U32, Handler);
__declspec(dllimport) U32 RemoveVectoredExceptionHandler(void *);
__declspec(dllimport) void RaiseException(U32, U32, U32, const U64 *);
__declspec(dllimport) __declspec(noreturn) void ExitProcess(U32);
#ifndef EXPECTED_FLAGS
#define EXPECTED_FLAGS 0
#endif
enum { Custom = 0xe1230042u, Break = 0x80000003u };
static const U64 args[] = {0x12345678abcdefULL, 0x54321, 0};
static volatile U32 trace;
static long first(Info *info) {
    if (info->record->code != Custom)
        return 0;
    trace = trace * 10 + 1;
    return 0;
}
static long last(Info *info) {
    Rec *r = info->record;
    if (r->code == Break) {
#if defined(__aarch64__)
        info->context[264 / 8] = (U64)r->at + 4;
#else
        info->context[248 / 8] = (U64)r->at + 1;
#endif
        trace = trace * 10 + 3;
        return -1;
    }
    if (r->code != Custom)
        return 0;
    if (r->flags != EXPECTED_FLAGS || !r->at || r->n != 3 || r->args[0] != args[0] ||
        r->args[1] != args[1] || r->args[2] != 0)
        ExitProcess(2);
    trace = trace * 10 + 2;
    return -1;
}
void start(void) {
    void *a = AddVectoredExceptionHandler(0, last);
    void *b = AddVectoredExceptionHandler(1, first);
    if (!a || !b || a == b)
        ExitProcess(1);
    RaiseException(Custom, 0, 3, args);
    if (trace != 12 || !RemoveVectoredExceptionHandler(b))
        ExitProcess(3);
    RaiseException(Custom, 0, 3, args);
    if (trace != 122)
        ExitProcess(4);
    __debugbreak();
    if (trace != 1223 || !RemoveVectoredExceptionHandler(a))
        ExitProcess(5);
    ExitProcess(0);
}
