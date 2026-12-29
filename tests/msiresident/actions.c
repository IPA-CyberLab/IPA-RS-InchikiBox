// A service-owned DLL has one persistent helper between distinct actions.
// Keep the helper blocked through process exit. A process detach marker
// proves that the final callback was delivered with a termination context.
typedef unsigned long D;
typedef unsigned long long Q;
typedef unsigned short W;
#define API __declspec(dllimport)
#define ACTION __declspec(dllexport) D __stdcall
API int IsWow64Process2(Q, W *, W *);
API Q GetCurrentProcess(void);
API Q GetStdHandle(D);
API int WriteFile(Q, const void *, D, D *, void *);
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API Q CreateEventW(void *, int, int, const W *);
API int SetEvent(Q);
API D WaitForSingleObject(Q, D);
API D MsiSetPropertyW(D, const W *, const W *);
API D MsiGetPropertyW(D, const W *, W *, D *);
API D MsiCloseHandle(D);
static volatile D phase;
static Q gate, ready, helper;
static D worker(void *p) {
    if (phase != 1)
        return 91;
    phase = 2;
    if (p)
        return MsiCloseHandle((D)(Q)p);
    if (!SetEvent(ready) || WaitForSingleObject(gate, ~0u))
        return 92;
    phase = 3;
    if (!SetEvent(ready))
        return 93;
    return WaitForSingleObject(gate, ~0u);
}
int __stdcall DllMain(void *module, D reason, void *reserved) {
    if (!module)
        return 0;
    if (reason == 1) {
        if (phase || reserved)
            return 0;
        phase = 1;
    } else if (!reason) {
        D n;
        char marker[] = "|detach=0";
        if (reserved && phase < 10)
            marker[8] += (char)phase;
        WriteFile(GetStdHandle(-11), marker, sizeof(marker) - 1, &n, 0);
    }
    return 1;
}
ACTION Machine(D session) {
    W cpu = 0, guest = 1, value[16];
    D n = 16;
    if (phase != 1 || !IsWow64Process2(GetCurrentProcess(), &guest, &cpu) || guest ||
        MsiGetPropertyW(session, L"ORIGINAL", value, &n) || n != 7)
        return 1603;
    gate = CreateEventW(0, 0, 0, 0);
    ready = CreateEventW(0, 0, 0, 0);
    if (!gate || !ready)
        return 1603;
    helper = CreateThread(0, 65536, worker, value[0] == 'x' ? (void *)(Q)session : 0, 0x10000, 0);
    if (!helper || WaitForSingleObject(ready, 2000) || phase != 2)
        return 1603;
    return MsiSetPropertyW(session, L"PROBEDCPU",
                           cpu == 0x8664   ? L"AMD64"
                           : cpu == 0xaa64 ? L"ARM64"
                                           : L"?");
}
ACTION Carry(D session) {
    if (phase != 2 || !SetEvent(gate) || WaitForSingleObject(ready, 2000) || phase != 3 ||
        WaitForSingleObject(helper, 0) != 258)
        return 1603;
    W value[16];
    D n = 16;
    if (MsiGetPropertyW(session, L"ORIGINAL", value, &n) || n != 7)
        return 1603;
    value[0] = 'Z';
    return MsiSetPropertyW(session, L"COPIED", value);
}
ACTION Cancel(D session) {
    return phase == 3 && session ? 1602 : 1603;
}
