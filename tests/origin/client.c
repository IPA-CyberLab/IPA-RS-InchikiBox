// Capture only non-address fields. Read the record inside the callback,
// write one little-endian observation after RaiseException has returned.
typedef unsigned int U32;
typedef unsigned long long U64;
typedef struct {
    U32 code, flags;
    void *parent, *at;
    U32 n;
    U64 args[15];
} Record;
typedef struct {
    Record *record;
    void *context;
} Info;
typedef long (*Handler)(Info *);
#define API __declspec(dllimport)
API void *AddVectoredExceptionHandler(U32, Handler);
API U32 RemoveVectoredExceptionHandler(void *);
API void RaiseException(U32, U32, U32, const U64 *);
API void *GetStdHandle(U32);
API int WriteFile(void *, const void *, U32, U32 *, void *);
API __declspec(noreturn) void ExitProcess(U32);
static const U64 args[] = {0x12345678abcdefULL, 0x54321, 0};
static U64 report[8];
static long inspect(Info *info) {
    Record *r = info->record;
    if (r->code != 0xe1230042u)
        return 0;
    report[0] = r->code;
    report[1] = r->flags;
    report[2] = !!r->at;
    report[3] = r->n;
    report[4] = r->args[0];
    report[5] = r->args[1];
    report[6] = r->args[2];
    report[7] = !!info->context;
    return -1;
}
void start(void) {
    void *handler = AddVectoredExceptionHandler(1, inspect);
    if (!handler)
        ExitProcess(1);
    RaiseException(0xe1230042u, 0, 3, args);
    if (!RemoveVectoredExceptionHandler(handler))
        ExitProcess(2);
    U32 count;
    if (!WriteFile(GetStdHandle(-11), report, sizeof report, &count, 0) || count != sizeof report)
        ExitProcess(3);
    ExitProcess(0);
}
