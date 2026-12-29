// Standalone lock table test on fresh caller-owned critical sections.
// Linux-only quota and invalid-lifetime checks use explicit suffixes.
typedef unsigned long D;
typedef unsigned long long Q;
typedef struct {
    Q opaque[5];
} Critical;
#define API __declspec(dllimport)
API int InitializeCriticalSectionEx(Critical *, D, D);
API int TryEnterCriticalSection(Critical *);
API void EnterCriticalSection(Critical *);
API void LeaveCriticalSection(Critical *);
API void DeleteCriticalSection(Critical *);
API unsigned short *GetCommandLineW(void);
API __declspec(noreturn) void ExitProcess(D);
enum { Count = 512 };
static Critical locks[Count + 1];
static void init(Critical *cs) {
    if (!InitializeCriticalSectionEx(cs, 0, 0x01000000))
        ExitProcess(1);
}
void start(void) {
    unsigned short *cmd = GetCommandLineW();
    D n = 0;
    while (cmd[n])
        n++;
    D mode = n ? cmd[n - 1] : 0;
    for (D i = 0; i < Count; ++i)
        init(&locks[i]);
    if (mode == '!')
        init(&locks[Count]);
    if (mode == '+')
        init(&locks[Count / 2]);
    for (D i = 0; i < Count; ++i)
        EnterCriticalSection(&locks[i]);
    if (mode == '-')
        DeleteCriticalSection(&locks[Count - 1]);
    for (D i = 0; i < Count; i += 2) {
        LeaveCriticalSection(&locks[i]);
        DeleteCriticalSection(&locks[i]);
    }
    for (D i = Count; i; i -= 2) {
        init(&locks[i - 2]);
        EnterCriticalSection(&locks[i - 2]);
    }
    for (D i = Count; i; --i) {
        Critical *cs = &locks[i - 1];
        if (!TryEnterCriticalSection(cs))
            ExitProcess(2);
        LeaveCriticalSection(cs);
        LeaveCriticalSection(cs);
        DeleteCriticalSection(cs);
    }
    ExitProcess(0);
}
