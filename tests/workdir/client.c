// This file starts itself on Windows. The two Linux PE slots may differ in ISA.
// Both directories are inside the test's private working directory.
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
typedef struct {
    U attributes;
    U time[6], high, length, pad[2];
    char name[260], alias[14];
} Entry;
_Static_assert(sizeof(Entry) == 320, "WIN32_FIND_DATAA");
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(U);
API int WriteFile(H, const void *, U, U *, H);
API U GetLastError(void);
API char *GetCommandLineA(void);
API W *GetCommandLineW(void);
API U GetModuleFileNameW(H, W *, U);
API U GetModuleFileNameA(H, char *, U);
API int CreateProcessW(const W *, W *, H, H, int, U, H, const W *, Startup *, Child *);
API int CreateProcessA(const char *, char *, H, H, int, U, H, const char *, Startup *, Child *);
API U ResumeThread(H);
API U WaitForSingleObject(H, U);
API int GetExitCodeProcess(H, U *);
API int CloseHandle(H);
API int CreateDirectoryA(const char *, H);
API int RemoveDirectoryA(const char *);
API U GetCurrentDirectoryA(U, char *);
API int SetCurrentDirectoryA(const char *);
API U GetFullPathNameA(const char *, U, char *, char **);
API U GetFullPathNameW(const W *, U, W *, W **);
API H CreateFileA(const char *, U, U, H, U, U, H);
API U GetFileAttributesA(const char *);
API int DeleteFileA(const char *);
API H FindFirstFileExA(const char *, U, Entry *, U, H, U);
API int FindNextFileA(H, Entry *);
API int FindClose(H);
#define CHECK(c, n)                                                                                \
    do {                                                                                           \
        if (!(c))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#define INVALID ((H) - 1)
static int same(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static char base[260], folder[260], exepath[260], text[] = "IB_CHILD_727";
static W image[260], wd[260], wide[] = L"IB_CHILD_727";
static Entry entry;
static void run_child(void) {
    U n = GetCurrentDirectoryA(260, folder);
    char *part = 0;
    CHECK(n > 6 && n < 260 && same(folder + n - 6, GROUP ? "Second" : "Parent"), 31);
    CHECK(GetCommandLineW()[3] == 'C' && GetCommandLineW()[12] == 0, 32);
    CHECK(GetFullPathNameA(".\\Data.bin", 260, exepath, &part) == n + 9 && same(part, "Data.bin"),
          33);
    H h = CreateFileA("Data.bin", 0x40000000, 0, 0, 1, 128, 0);
    U done;
    CHECK(h != INVALID && WriteFile(h, "ok", 2, &done, 0) && done == 2 && CloseHandle(h), 34);
    ExitProcess(72);
}
void start(void) {
    if (same(GetCommandLineA(), text))
        run_child();
    U n = GetCurrentDirectoryA(260, base);
    CHECK(n && n < 220 && GetCurrentDirectoryA(0, 0) == n + 1, 1);
    CHECK(CreateDirectoryA("Parent", 0) && CreateDirectoryA("Second", 0), 2);
    CHECK(GetFullPathNameW(L"Second", 260, wd, 0) && GetFullPathNameA("Second", 260, folder, 0), 3);
    CHECK(GetModuleFileNameW(0, image, 260) && GetModuleFileNameA(0, exepath, 260), 4);
    CHECK(SetCurrentDirectoryA("Parent"), 5);
    Startup s = {sizeof s};
    Child c;
#if GROUP == 2
    CHECK(CreateProcessA(exepath, text, 0, 0, 0, 4, 0, folder, &s, &c), 6);
#else
    CHECK(CreateProcessW(image, wide, 0, 0, 0, 4, 0, GROUP ? wd : 0, &s, &c), 7);
#endif
    CHECK(SetCurrentDirectoryA(base), 8);
    CHECK(ResumeThread(c.thread) == 1 && !WaitForSingleObject(c.process, 4000), 9);
    U code;
    CHECK(GetExitCodeProcess(c.process, &code), 10);
    if (code != 72)
        ExitProcess(code ? code : 11);
    CHECK(CloseHandle(c.thread) && CloseHandle(c.process), 12);
    const char *name = GROUP ? "Second\\data.bin" : "Parent\\data.bin";
    const char *other = GROUP ? "Parent\\data.bin" : "Second\\data.bin";
    CHECK(GetFileAttributesA(other) == ~0u && GetLastError() == 2, 13);
    H find = FindFirstFileExA(name, 1, &entry, 0, 0, 2);
    CHECK(find != INVALID && same(entry.name, "Data.bin") && !entry.alias[0] && entry.length == 2,
          14);
    CHECK(!FindNextFileA(find, &entry) && GetLastError() == 18 && FindClose(find), 15);
    CHECK(DeleteFileA(name) && RemoveDirectoryA("Parent") && RemoveDirectoryA("Second"), 16);
    ExitProcess(0);
}
