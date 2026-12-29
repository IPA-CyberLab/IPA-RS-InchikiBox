typedef unsigned long D;
typedef unsigned short W;
typedef void *H;
typedef D (*Verify)(D);
#define API __declspec(dllimport)
API H LoadLibraryW(const W *);
API int FreeLibrary(H);
API Verify GetProcAddress(H, const char *);
API W *GetCommandLineW(void);
API __declspec(noreturn) void ExitProcess(D);
void start(void) {
    W *cmd = GetCommandLineW();
    D n = 0;
    while (cmd[n])
        ++n;
    D local = n && cmd[n - 1] == '!' ? 2 : n && cmd[n - 1] == '+' ? 1 : 0;
    for (D i = 0; i < 2; ++i) {
        H lib = LoadLibraryW(L"IBProtect.dll");
        if (!lib)
            ExitProcess(1 + i);
        Verify check = GetProcAddress(lib, "Verify");
        if (!check)
            ExitProcess(3);
        D error = check(local);
        if (error)
            ExitProcess(error);
        if (!FreeLibrary(lib))
            ExitProcess(14);
    }
    ExitProcess(0);
}
