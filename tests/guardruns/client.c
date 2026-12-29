// Exhaust only the private test process's allowance of fresh loader guards.
typedef unsigned long D;
typedef unsigned short W;
#define API __declspec(dllimport)
API void *LoadLibraryW(const W *);
API int FreeLibrary(void *);
API W *GetCommandLineW(void);
API __declspec(noreturn) void ExitProcess(D);
void start(void) {
    const W *command = GetCommandLineW();
    D n = 0;
    while (command[n])
        ++n;
    D limit = n && command[n - 1] == '!' ? 26 : 25;
    for (D i = 0; i < limit; ++i) {
        void *a = LoadLibraryW(L"IBGuard.dll");
        void *b = LoadLibraryW(L"IBGuard.dll");
        if (!a || b != a || !FreeLibrary(b) || !FreeLibrary(a))
            ExitProcess(1 + i);
    }
    ExitProcess(0);
}
