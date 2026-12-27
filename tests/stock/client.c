// The exact same EXE runs as parent and child on the matching Windows CPU.
// In the Linux test we can give a different ISA to each role.
typedef unsigned U;
typedef unsigned short W;
typedef void *H;
typedef struct {
    U size;
    unsigned char zero[100];
} Startup;
typedef struct {
    H process, thread;
    U pid, tid;
} Child;
_Static_assert(sizeof(Startup) == 104 && sizeof(Child) == 24, "Windows startup ABI");
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(U);
API U GetLastError(void);
API void SetLastError(U);
API int CloseHandle(H);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API U WaitForMultipleObjects(U, const H *, int, U);
API W *GetCommandLineW(void);
API U GetModuleFileNameW(H, W *, U);
API H GetModuleHandleW(const W *);
API H LoadLibraryW(const W *);
typedef U (*Adjuster)(int);
API Adjuster GetProcAddress(H, const char *);
API int FreeLibrary(H);
API int CreateProcessW(const W *, W *, H, H, int, U, H, const W *, Startup *, Child *);
API int GetExitCodeProcess(H, U *);
API H Warehouse(U *, U *);
API U Adjust(int);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#define COMMAND L"depot.exe \"在庫確認\""
static W command[] = COMMAND;
static const W event[] = L"InchikiBox棚卸確認2026";

static int same(const W *a, const W *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static void check_image(H h, const W *file, U n, U step) {
    W path[512];
    U count = GetModuleFileNameW(h, path, 512);
    CHECK(count > n && count < 512 && path[count - n - 1] == '\\' && same(path + count - n, file),
          step);
    CHECK(GetModuleHandleW(file) == h, step + 1);
}
void start(void) {
    H lib = GetModuleHandleW(L"ibstock.dll");
    U arch, visits;
    CHECK(lib && Warehouse(&arch, &visits) == lib && visits == 1, 1);
#ifdef _M_ARM64
    CHECK(arch == 0xaa64, 2);
#else
    CHECK(arch == 0x8664, 2);
#endif
    check_image(lib, L"IBStock.dll", 11, 3);
    check_image(GetModuleHandleW(0), L"depot.exe", 9, 5);
    CHECK(Adjust(0) == 100, 7);
    H extra = LoadLibraryW(L"IBStock.dll");
    CHECK(extra == lib, 8);
    Adjuster adjust = GetProcAddress(extra, "Adjust");
    CHECK(adjust && adjust(55) == 155 && Adjust(0) == 155, 9);
    CHECK(FreeLibrary(extra) && Warehouse(&arch, &visits) == lib && visits == 1, 10);
    W *cmd = GetCommandLineW();
    CHECK(cmd && *cmd, 11);
    SetLastError(0);
    H ready = CreateEventW(0, 0, 0, event);
    U existing = GetLastError();
    CHECK(ready, 12);
    if (same(cmd, COMMAND)) {
        CHECK(existing == 183 && SetEvent(ready) && CloseHandle(ready), 13);
        // A legitimate guest exit code of 255 must reach the parent.
        ExitProcess(Adjust(100));
    }
    CHECK(existing == 0 && Adjust(-25) == 130, 14);
    Startup s = {.size = sizeof s};
    Child c;
    CHECK(CreateProcessW(L"depot.exe", command, 0, 0, 0, 0, 0, 0, &s, &c), 15);
    H pair[] = {ready, c.process};
    CHECK(WaitForMultipleObjects(2, pair, 1, 4000) == 0, 16);
    U code;
    CHECK(GetExitCodeProcess(c.process, &code) && code == 255, 17);
    CHECK(CloseHandle(c.thread) && CloseHandle(c.process) && CloseHandle(ready), 18);
    CHECK(Adjust(0) == 130, 19);
    ExitProcess(0);
}
