// These controlled faults run only in a local interpreter test worker.
typedef unsigned long D;
typedef unsigned long long Q;
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(D);
API unsigned short *GetCommandLineW(void);
API void *AddVectoredExceptionHandler(D, int (*)(void *));
API void RaiseException(D, D, D, const Q *);
static int decline(void *info) {
    if (!info)
        ExitProcess(41);
    return 0;
}
void start(void) {
    unsigned short *cmd = GetCommandLineW();
    unsigned n = 0;
    while (cmd[n])
        ++n;
    if (!n || !AddVectoredExceptionHandler(1, decline))
        ExitProcess(42);
    Q fake[] = {0, 0x6677889910ull};
    switch (cmd[n - 1]) {
    case 'r':
        ExitProcess(*(volatile unsigned char *)fake[1]);
    case 'n':
        *(volatile unsigned char *)0x44 = 3;
        break;
    case 's':
        *(volatile unsigned char *)0x7ffe0008 = 1;
        break;
    case 'p':
        *(volatile unsigned char *)start = 0;
        break;
    case 'f':
        RaiseException(0xc0000005, 0, 2, fake);
        break;
    }
    ExitProcess(43);
}
