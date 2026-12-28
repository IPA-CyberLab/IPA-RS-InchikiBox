// No CRT startup or library code. Only the named MSVCRT calls cross the IAT.
#include "../msipkg/output.h"
API void *malloc(Q);
API void *calloc(Q, Q);
API void *realloc(void *, Q);
API void free(void *);
API void *memcpy(void *, const void *, Q);
API void *memmove(void *, const void *, Q);
API void *memset(void *, int, Q);
API void abort(void);
API int *_errno(void);
typedef void (*Init)(void);
typedef int (*CheckInit)(void);
API void _initterm(Init *, Init *);
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API D WaitForSingleObject(Q, D);
API Q GetModuleHandleW(const W *);
API void *GetProcAddress(Q, const char *);
static volatile D trace;
static void first(void) {
    trace = trace * 10 + 1;
}
static void second(void) {
    trace = trace * 10 + 2;
}
static int success(void) {
    first();
    return 0;
}
static int failed(void) {
    second();
    return -7;
}
static D child(void *arg) {
    CHECK(_errno() != arg && !*_errno(), 50);
    *_errno() = 73;
    CHECK(*_errno() == 73, 51);
    return 0;
}
static void more(void) {
    Q module = GetModuleHandleW(L"msvcrt.dll");
    int (*geterr)(int *) = GetProcAddress(module, "_get_errno");
    int (*seterr)(int) = GetProcAddress(module, "_set_errno");
    int (*init)(CheckInit *, CheckInit *) = GetProcAddress(module, "_initterm_e");
    CHECK(module && geterr && seterr && init, 40);
    int n = 0;
    CHECK(!seterr(33) && !geterr(&n) && n == 33 && geterr(0) == 22, 41);
    CheckInit calls[] = {0, success, failed, success};
    trace = 0;
    CHECK(init(calls, calls + 4) == -7 && trace == 12, 42);
    CHECK(!init(calls, calls + 2) && trace == 121, 43);
    B *p = malloc(55);
    CHECK(p, 44);
    p[0] = 15;
    CHECK(!realloc(p, (Q)-1) && *_errno() == 12 && p[0] == 15, 45);
    CHECK(!calloc(((Q)1 << 63) + 2, 2) && *_errno() == 12, 46);
    CHECK(!realloc(p, 0), 47);
}
void start(void) {
    const W *line = GetCommandLineW();
    D n = 0;
    while (line[n])
        ++n;
    if (n >= 14 && same(line + n - 14, L" private-abort")) {
        abort();
        ExitProcess(99);
    }
    Init calls[] = {first, 0, second, first};
    _initterm(calls, calls + 3);
    CHECK(trace == 12, 10);
    B *p = calloc(5, 3);
    B *stop = malloc(5);
    CHECK(p && stop && p != stop && !((Q)p & 15), 11);
    for (D i = 0; i != 15; ++i)
        CHECK(!p[i], 12);
    CHECK(memset(stop, 0x153, 5) == stop, 13);
    CHECK(memcpy(p, stop, 5) == p && p[4] == 'S', 14);
    p[0] = 'A';
    p[1] = 'B';
    CHECK(memmove(p + 1, p, 5) == p + 1 && p[1] == 'A' && p[2] == 'B' && p[5] == 'S', 15);
    CHECK(memmove(p, p + 1, 5) == p && p[0] == 'A' && p[1] == 'B', 16);
    p = realloc(p, 192);
    CHECK(p && p[0] == 'A' && p[1] == 'B' && p[5] == 'S', 17);
    p = realloc(p, 3);
    CHECK(p && p[1] == 'B', 18);
    free(stop);
    free(p);
    free(0);
    p = realloc(0, 16);
    CHECK(p, 19);
    free(p);
    *_errno() = 42;
    Q t = CreateThread(0, 0, child, _errno(), 0, 0);
    CHECK(t && !WaitForSingleObject(t, 5000) && CloseHandle(t), 20);
    CHECK(*_errno() == 42, 21);
    if (private_profile())
        more();
    append("order=12 memory=1 errno=42");
    finish(0);
}
