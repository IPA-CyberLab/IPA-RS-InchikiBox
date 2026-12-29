// In-house immediate custom actions for disposable InchikiBox sessions.
// No static copy of the service program, no host calls and no file I/O.
typedef unsigned long D;
typedef unsigned long long Q;
typedef unsigned short W;
#define API __declspec(dllimport)
#define ACTION __declspec(dllexport) D __stdcall
API int IsWow64Process2(Q, W *, W *);
API Q GetCurrentProcess(void);
API D MsiSetPropertyW(D, const W *, const W *);
API D MsiGetPropertyW(D, const W *, W *, D *);
API D MsiDoActionW(D, const W *);
API D MsiCloseHandle(D);
#ifdef GUARDED_ACTION
#include "../msiguard/probe.h"
#else
#define query_machine IsWow64Process2
#endif
#ifdef THREADED_ACTION
#include "../msithread/probe.h"
#endif
static volatile D attached;
int __stdcall DllMain(void *module, D reason, void *reserved) {
    (void)reserved;
    if (!module)
        return 0;
#ifdef THREADED_ACTION
    if (!thread_notice(reason))
        return 0;
#endif
    if (reason == 1) {
        if (attached)
            return 0;
#ifdef GUARDED_ACTION
        if (!guarded_attach(module))
            return 0;
#endif
        attached = 1;
    } else if (!reason)
        attached = 0;
    return 1;
}
ACTION Machine(D session) {
#ifdef SLICED_ACTION
    // Cross two instruction boundaries inside one real custom action.
    volatile D seen = 0;
    for (D i = 0; i < 600000; ++i)
        seen ^= i;
    if (seen)
        return 1603;
#endif
#ifdef THREADED_ACTION
    if (!join_worker())
        return 1603;
#endif
    W machine = 0, guest = 0xffff;
    if (!attached || !query_machine(GetCurrentProcess(), &guest, &machine) || guest)
        return 1603;
    const W *name = machine == 0x8664 ? L"AMD64" : machine == 0xaa64 ? L"ARM64" : 0;
    if (!name || MsiSetPropertyW(session, L"PROBEDCPU", name))
        return 1603;
    return 0;
}
ACTION Carry(D session) {
#ifdef THREADED_ACTION
    if (!join_worker())
        return 1603;
#endif
    W value[48];
    D count = 48;
    if (!attached || MsiGetPropertyW(session, L"ORIGINAL", value, &count) || !count || count >= 48)
        return 1603;
    // InchikiBox protects the borrowed session and refuses nested actions.
    if (MsiCloseHandle(session) != 6 || MsiDoActionW(session, L"Carry") != 50)
        return 1603;
    value[0] = 'Z';
    return MsiSetPropertyW(session, L"COPIED", value) ? 1603 : 0;
}
ACTION Cancel(D session) {
    return attached && session ? 1602 : 1603;
}
