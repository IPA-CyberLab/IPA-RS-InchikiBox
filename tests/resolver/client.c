// Resolve a system function twice, by name and through PE export metadata.
// Only public, documented headers and Win32 functions are used.
typedef unsigned long U;
typedef unsigned short W;
typedef unsigned long long Q;
typedef unsigned char B;
typedef void *H;
typedef U (*Status)(U);
typedef U (*Pid)(void);
typedef int (*CheckWindow)(H);
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(U);
API U GetLastError(void);
API U GetCurrentProcessId(void);
API H GetModuleHandleW(const W *);
API H GetModuleHandleA(const char *);
API int GetModuleHandleExW(U, const W *, H *);
API int GetModuleHandleExA(U, const char *, H *);
API H LoadLibraryA(const char *);
API H LoadLibraryExW(const W *, H, U);
API int FreeLibrary(H);
API H GetProcAddress(H, const char *);
API U GetModuleFileNameW(H, W *, U);
API U GetModuleFileNameA(H, char *, U);
API Q VirtualQuery(H, Q *, Q);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static int match(const char *a, const char *b) {
    for (U i = 0; i < 64; i++) {
        if (a[i] != b[i])
            return 0;
        if (!a[i])
            return 1;
    }
    return 0;
}
static int suffix(const W *a, const W *b, U n) {
    while (n--)
        if ((*a++ | 32) != (*b++ | 32))
            return 0;
    return 1;
}
static H exported(B *base, const char *wanted) {
    CHECK(*(W *)base == 0x5a4d, 31);
    U pe = *(U *)(base + 60);
    CHECK(pe >= 64 && pe < 4096 && *(U *)(base + pe) == 0x4550, 32);
    B *opt = base + pe + 24;
    CHECK(*(W *)opt == 0x20b && *(U *)(opt + 108) >= 1, 33);
    U bytes = *(U *)(opt + 56), rva = *(U *)(opt + 112);
    CHECK(bytes >= 4096 && rva && rva <= bytes - 40, 34);
    U *dir = (U *)(base + rva);
    U *addresses = (U *)(base + dir[7]), *names = (U *)(base + dir[8]);
    W *ordinals = (W *)(base + dir[9]);
    CHECK(dir[6] && dir[6] <= 65535 && dir[5] <= 65535, 35);
    for (U i = 0; i < dir[6]; i++) {
        CHECK(names[i] < bytes, 36);
        if (match((const char *)(base + names[i]), wanted)) {
            U index = ordinals[i];
            CHECK(index < dir[5] && addresses[index] < bytes && addresses[index], 37);
            H function = base + addresses[index];
            CHECK(GetProcAddress(base, (const char *)(Q)(index + dir[4])) == function, 38);
            return function;
        }
    }
    ExitProcess(39);
}
void start(void) {
    H app = GetModuleHandleW(0), k = GetModuleHandleA("KERNEL32"),
      nt = GetModuleHandleW(L"NtDll.dll");
    CHECK(app && k && nt && app != k && nt != k, 1);
    CHECK(GetModuleHandleW(L"kernel32.dll") == k && GetModuleHandleA("NTDLL") == nt, 2);
    H owner = 0;
    CHECK(GetModuleHandleExW(6, (const W *)start, &owner) && owner == app, 3);
    CHECK(GetModuleHandleExA(0, "Kernel32.dll", &owner) && owner == k && FreeLibrary(owner), 4);
    CHECK(!GetModuleHandleW(L"InchikiBoxNoSuchSystemModule2026.dll") && GetLastError() == 126, 5);
    CHECK(!GetProcAddress(k, "getcurrentprocessid") && GetLastError() == 127, 6);
    CHECK(!GetProcAddress(k, "InchikiBoxNoSuchFunction2026") && GetLastError() == 127, 7);
    Pid pid = (Pid)GetProcAddress(k, "GetCurrentProcessId");
    CHECK(pid && pid() == GetCurrentProcessId(), 8);
    CHECK(GetModuleHandleExW(6, (const W *)pid, &owner) && owner, 9);
    Q info[6];
    CHECK(VirtualQuery((H)pid, info, 48) == 48 && info[1] == (Q)owner && (U)info[5] == 0x1000000,
          10);
    H fn = exported(nt, "RtlNtStatusToDosError");
    CHECK(fn == GetProcAddress(nt, "RtlNtStatusToDosError") && ((Status)fn)(0xc0000022) == 5, 11);
    CHECK(GetModuleHandleExA(6, (const char *)fn, &owner) && owner == nt, 12);
    W path[260];
    U length = GetModuleFileNameW(k, path, 260);
    CHECK(length > 12 && length < 260 && !path[length] &&
              suffix(path + length - 12, L"kernel32.dll", 12),
          13);
    CHECK(GetModuleHandleW(path) == k, 14);
    char ascii[260];
    length = GetModuleFileNameA(nt, ascii, 260);
    CHECK(length > 9 && length < 260 && !ascii[length], 15);
    CHECK(GetModuleHandleA(ascii) == nt, 16);
    CHECK(GetModuleFileNameW(k, path, 4) == 4 && !path[3] && GetLastError() == 122, 17);
    H ui = LoadLibraryExW(L"user32.dll", 0, 0x800);
    CHECK(ui && LoadLibraryA("USER32") == ui && GetModuleHandleW(L"User32") == ui, 18);
    CheckWindow check = (CheckWindow)GetProcAddress(ui, "IsWindow");
    CHECK(check && !check(0) && FreeLibrary(ui), 19);
    CHECK(GetModuleHandleW(L"USER32.dll") == ui && FreeLibrary(ui), 20);
    ExitProcess(0);
}
