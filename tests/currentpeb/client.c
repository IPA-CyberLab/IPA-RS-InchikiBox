// Compare the current process only. No address is returned to the caller.
#include "../msipkg/output.h"
API Q GetCurrentProcess(void);
API Q GetModuleHandleW(const W *);
API Q GetProcAddress(Q, const char *);
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API D WaitForSingleObject(Q, D);
API int GetExitCodeThread(Q, D *);
API D GetLastError(void);
API void SetLastError(D);
typedef Q (*CurrentPeb)(void);
typedef D (*QueryProcess)(Q, D, Q *, D, D *);
static CurrentPeb current;
static QueryProcess query;
static Q observe(void) {
    Q info[6];
    D n = 0;
    CHECK(!query(GetCurrentProcess(), 0, info, sizeof info, &n) && n == sizeof info, 10);
    SetLastError(0x1357);
    Q p = current();
    CHECK(GetLastError() == 0x1357 && p && p == info[1], 11);
    const Q *fields = (const Q *)p;
    CHECK(fields[2] == GetModuleHandleW(0) && fields[3] && fields[4], 12);
    return p;
}
static D child(void *parent) {
    return observe() == (Q)parent ? 41 : 42;
}
void start(void) {
    Q nt = GetModuleHandleW(L"ntdll.dll");
    CHECK(nt, 1);
    current = (CurrentPeb)GetProcAddress(nt, "RtlGetCurrentPeb");
    query = (QueryProcess)GetProcAddress(nt, "NtQueryInformationProcess");
    CHECK(current && query, 2);
    Q before = observe();
    D code = 0;
    Q worker = CreateThread(0, 0, child, (void *)before, 0, 0);
    CHECK(worker && WaitForSingleObject(worker, 4000) == 0, 3);
    CHECK(GetExitCodeThread(worker, &code) && code == 41 && CloseHandle(worker), 4);
    CHECK(observe() == before, 5);
    append("current=");
    number(code == 41);
    append(" image=1 threads=2 error=preserved");
    finish(0);
}
