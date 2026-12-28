// Each thread uses its initial fiber. No scheduler-specific fiber switch.
#include "../msipkg/output.h"
typedef D (*Start)(Q);
typedef void (*Release)(Q);
API D GetLastError(void);
API void SetLastError(D);
API D GetCurrentThreadId(void);
API Q CreateThread(void *, Q, Start, Q, D, D *);
API Q CreateEventW(void *, int, int, const W *);
API int SetEvent(Q);
API D WaitForSingleObject(Q, D);
API int GetExitCodeThread(Q, D *);
API int CloseHandle(Q);
API __declspec(noreturn) void ExitThread(D);
API D FlsAlloc(Release);
API Q FlsGetValue(D);
API int FlsSetValue(D, Q);
API int FlsFree(D);
API D TlsAlloc(void);
API int TlsSetValue(D, Q);
API int TlsFree(D);
API Q TlsGetValue(D);
static D slot, tls, main_id;
static Q ready, resume;
static volatile D calls, which, where, captured;
#define COOKIE 0x1234000000000000ull
static void dispose(Q data) {
    D bit = (D)data;
    if (data != COOKIE + bit || !bit || bit > 8)
        return;
    calls++;
    which |= bit;
    if (GetCurrentThreadId() == main_id)
        where |= bit;
}
static D run(Q bit) {
    if (FlsGetValue(slot) || TlsGetValue(tls))
        return 40;
    if (!FlsSetValue(slot, COOKIE + bit) || !TlsSetValue(tls, bit + 64))
        return 41;
    if (FlsGetValue(slot) != COOKIE + bit || TlsGetValue(tls) != bit + 64)
        return 42;
    if (bit == 8) {
        if (!SetEvent(ready) || WaitForSingleObject(resume, 4000))
            return 43;
        if (TlsGetValue(tls) != bit + 64)
            return 44;
        captured = which;
    }
    if (bit == 4)
        ExitThread(20 + bit);
    return 20 + bit;
}
static void join(Q h, D code) {
    D actual = 0;
    CHECK(h && !WaitForSingleObject(h, 5000) && GetExitCodeThread(h, &actual), 17);
    CHECK(actual == code && CloseHandle(h), 18);
}
static void logval(const char *s, D n) {
    append(s);
    number(n);
}
void start(void) {
    main_id = GetCurrentThreadId();
    slot = FlsAlloc(dispose);
    tls = TlsAlloc();
    D plain = FlsAlloc(0);
    CHECK(slot != ~0ul && plain != ~0ul && slot != plain && tls != ~0ul, 10);
    CHECK(FlsSetValue(plain, 91) && FlsGetValue(plain) == 91 && FlsFree(plain), 11);
    SetLastError(73);
    Q value = FlsGetValue(slot);
    D initial = GetLastError();
    CHECK(!value && FlsSetValue(slot, COOKIE + 7) && FlsSetValue(slot, 0) && !calls, 12);
    CHECK(TlsSetValue(tls, 61) && FlsSetValue(slot, COOKIE + 1), 13);
    SetLastError(73);
    value = FlsGetValue(slot);
    D valid = GetLastError();
    CHECK(value == COOKIE + 1 && TlsGetValue(tls) == 61, 14);
    join(CreateThread(0, 0, run, 2, 0, 0), 22);
    D returned = which;
    join(CreateThread(0, 0, run, 4, 0, 0), 24);
    D exited = which;
    CHECK(FlsGetValue(slot) == COOKIE + 1 && TlsGetValue(tls) == 61, 16);
    ready = CreateEventW(0, 1, 0, 0);
    resume = CreateEventW(0, 1, 0, 0);
    CHECK(ready && resume, 21);
    Q other = CreateThread(0, 0, run, 8, 0, 0);
    CHECK(other && !WaitForSingleObject(ready, 4000), 22);
    CHECK(FlsFree(slot) && SetEvent(resume), 23);
    join(other, 28);
    CHECK(CloseHandle(ready) && CloseHandle(resume), 24);
    CHECK(TlsGetValue(tls) == 61 && TlsFree(tls), 25);
    D fresh = FlsAlloc(dispose);
    CHECK(fresh != ~0ul && !FlsGetValue(fresh) && FlsFree(fresh), 26);
    logval("initial=", initial);
    logval(" valid=", valid);
    logval(" return=", returned);
    logval(" exit=", exited);
    logval(" all=", which);
    logval(" calls=", calls);
    logval(" caller=", where);
    logval(" observed=", captured);
    SetLastError(73);
    value = FlsGetValue(~0ul);
    logval(" invalid=", GetLastError());
    logval(",", !!value);
    SetLastError(73);
    D r = FlsSetValue(~0ul, 0);
    logval(",", GetLastError());
    logval(",", r);
    SetLastError(73);
    r = FlsFree(~0ul);
    logval(",", GetLastError());
    logval(",", r);
    finish(0);
}
