// Both interfaces must share the process address wait queue. Recheck
// the word after each wake, including early wakeups on Windows.
#include "../msipkg/output.h"
API Q GetModuleHandleW(const W *);
API Q GetProcAddress(Q, const char *);
API D GetLastError(void);
API void SetLastError(D);
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API D WaitForSingleObject(Q, D);
API int GetExitCodeThread(Q, D *);
API void Sleep(D);
typedef D (*Wait)(volatile void *, const void *, Q, const Q *);
typedef int (*WinWait)(volatile void *, const void *, Q, D);
typedef void (*Wake)(void *);
static Wait ntwait;
static WinWait winwait;
static volatile D ready, word;
static D worker(void *p) {
    D same = 0;
    Q relative = (Q)-20000000;
    __atomic_store_n(&ready, 1, __ATOMIC_RELEASE);
    while (!__atomic_load_n(&word, __ATOMIC_ACQUIRE)) {
        SetLastError(77);
        if (p) {
            CHECK(!ntwait(&word, &same, 4, &relative), 31);
            CHECK(GetLastError() == 77, 32);
        } else {
            CHECK(winwait(&word, &same, 4, 2000), 33);
        }
    }
    return 43;
}
static void pair(Q native, Wake wake) {
    __atomic_store_n(&word, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&ready, 0, __ATOMIC_RELEASE);
    Q thread = CreateThread(0, 0, worker, (void *)native, 0, 0);
    CHECK(thread && wake, 10);
    D code;
    for (D n = 0; n < 1000 && !__atomic_load_n(&ready, __ATOMIC_ACQUIRE); n++)
        Sleep(1);
    CHECK(__atomic_load_n(&ready, __ATOMIC_ACQUIRE) == 1, 11);
    Sleep(5);
    __atomic_store_n(&word, 1, __ATOMIC_RELEASE);
    wake((void *)&word);
    CHECK(WaitForSingleObject(thread, 3000) == 0, 12);
    CHECK(GetExitCodeThread(thread, &code) && code == 43 && CloseHandle(thread), 13);
}
void start(void) {
    Q nt = GetModuleHandleW(L"ntdll.dll"), base = GetModuleHandleW(L"kernelbase.dll");
    ntwait = (Wait)GetProcAddress(nt, "RtlWaitOnAddress");
    winwait = (WinWait)GetProcAddress(base, "WaitOnAddress");
    CHECK(ntwait && winwait, 1);
    Q same = 1, other = 0, zero = 0, soon = (Q)-20000;
    SetLastError(66);
    for (D bytes = 1; bytes <= 8; bytes *= 2)
        CHECK(!ntwait(&same, &other, bytes, 0), 2);
    CHECK(ntwait(&same, &same, 8, &zero) == 258, 3);
    CHECK(ntwait(&same, &same, 8, &soon) == 258, 4);
    CHECK(GetLastError() == 66, 5);
    D invalid = ntwait(&same, &same, 3, &zero);
    pair(0, (Wake)GetProcAddress(nt, "RtlWakeAddressSingle"));
    pair(0, (Wake)GetProcAddress(nt, "RtlWakeAddressAll"));
    pair(1, (Wake)GetProcAddress(base, "WakeByAddressSingle"));
    append("sizes=4 timeout=258 wake=3 preserved=1 invalid=");
    number(invalid);
    finish(0);
}
