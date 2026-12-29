// Our own failed initialization. The later detach error must never hide
// the error in DllMain. The private module name must not be logged.
typedef unsigned long D;
typedef unsigned long long Q;
__declspec(dllimport) Q GetModuleHandleW(const unsigned short *);
__declspec(dllimport) Q GetProcAddress(Q, const char *);
int __stdcall DllMain(void *base, D reason, void *reserved) {
    (void)reserved;
    if (reason == 1)
        return base && GetModuleHandleW(L"NotInThisSession-Private.dll") != 0;
    if (reason == 0)
        GetProcAddress(0, "NotARealExport");
    return 1;
}
__declspec(dllexport) D __stdcall Machine(D session) {
    return session ? 1602 : 1603;
}
