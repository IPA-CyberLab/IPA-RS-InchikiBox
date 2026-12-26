// Only test-owned variable names are queried. Never output the environment.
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
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(U);
API H GetStdHandle(U);
API int WriteFile(H, const void *, U, U *, H);
API U GetLastError(void);
API void SetLastError(U);
API U GetACP(void);
API U GetEnvironmentVariableW(const W *, W *, U);
API int SetEnvironmentVariableW(const W *, const W *);
API U GetEnvironmentVariableA(const char *, char *, U);
API int SetEnvironmentVariableA(const char *, const char *);
API W *GetEnvironmentStringsW(void);
API int FreeEnvironmentStringsW(W *);
API U ExpandEnvironmentStringsW(const W *, W *, U);
API U ExpandEnvironmentStringsA(const char *, char *, U);
API W *GetCommandLineW(void);
API U GetModuleFileNameW(H, W *, U);
API int CreateProcessW(const W *, W *, H, H, int, U, H, const W *, Startup *, Child *);
API U ResumeThread(H);
API U WaitForSingleObject(H, U);
API int GetExitCodeProcess(H, U *);
API int CloseHandle(H);
#define CHECK(c, n)                                                                                \
    do {                                                                                           \
        if (!(c))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#define VAR L"IB_試験_3141"
#define SHORT L"IB_3141"
#define CHILD L"IB_CHILD 3141"
static U result[16];
static W buffer[128], command[] = CHILD;
static int same(const W *a, const W *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static int contains(const W *block, const W *entry) {
    while (*block) {
        if (same(block, entry))
            return 1;
        while (*block++) {
        }
    }
    return 0;
}
#if GROUP == 1
static W supplied[] = L"IB_3141=custom\0IB_試験_3141=明治\0";
#define EXPECTED L"custom"
#elif GROUP == 2
static char supplied[] = "IB_3141=ansi\0";
#define EXPECTED L"ansi"
#else
#define EXPECTED L"abc"
#define supplied 0
#endif
static void child(void) {
    CHECK(GetEnvironmentVariableW(SHORT, buffer, 128) && same(buffer, EXPECTED), 41);
#if GROUP == 2
    CHECK(!GetEnvironmentVariableW(VAR, buffer, 128) && GetLastError() == 203, 42);
#else
    CHECK(GetEnvironmentVariableW(VAR, buffer, 128), 42);
#if GROUP == 1
    CHECK(same(buffer, L"明治"), 43);
#else
    CHECK(same(buffer, L"日本語"), 43);
#endif
#endif
    CHECK(SetEnvironmentVariableW(SHORT, L"child"), 44);
    ExitProcess(0x87654321u);
}
void start(void) {
    if (same(GetCommandLineW(), CHILD))
        child();
    SetLastError(123);
    result[0] = GetEnvironmentVariableW(VAR, buffer, 128);
    result[1] = GetLastError();
    SetLastError(123);
    result[2] = SetEnvironmentVariableW(VAR, 0);
    result[3] = GetLastError();
    result[4] = SetEnvironmentVariableW(L"IB_bad=name", L"x");
    result[5] = GetLastError();
    CHECK(SetEnvironmentVariableW(VAR, L"日本語"), 1);
    SetLastError(123);
    result[6] = GetEnvironmentVariableW(VAR, 0, 0);
    result[7] = GetLastError();
    SetLastError(123);
    result[8] = GetEnvironmentVariableW(VAR, buffer, 3);
    result[9] = GetLastError();
    SetLastError(123);
    result[10] = GetEnvironmentVariableW(L"ib_試験_3141", buffer, 4);
    result[11] = GetLastError();
    CHECK(same(buffer, L"日本語"), 2);
    CHECK(SetEnvironmentVariableW(L"IB_3141_EMPTY", L""), 3);
    SetLastError(123);
    result[12] = GetEnvironmentVariableW(L"IB_3141_EMPTY", buffer, 4);
    result[13] = GetLastError();
    CHECK(!*buffer, 4);
    CHECK(SetEnvironmentVariableW(L"IB_3141_REF", L"%IB_3141%"), 5);
    CHECK(SetEnvironmentVariableA("IB_3141", "abc"), 6);
    static const W src[] = L"[%ib_試験_3141%]%IB_3141_REF%:%IB_3141_MISSING%";
    result[14] = ExpandEnvironmentStringsW(src, 0, 0);
    result[15] = ExpandEnvironmentStringsW(src, buffer, 128);
    CHECK(same(buffer, L"[日本語]%IB_3141%:%IB_3141_MISSING%"), 7);
    char narrow[32];
    CHECK(ExpandEnvironmentStringsA("%ib_3141%", narrow, 32) == 4 && narrow[1] == 'b' && !narrow[3],
          8);
    CHECK(GetEnvironmentVariableA("ib_3141", narrow, 32) == 3 && narrow[2] == 'c' && !narrow[3], 9);
    if (GetACP() == 932) {
        CHECK(GetEnvironmentVariableA("IB_\x8e\x8e\x8c\xb1_3141", narrow, 32) == 6, 10);
        CHECK((unsigned char)narrow[0] == 0x93 && (unsigned char)narrow[5] == 0xea && !narrow[6],
              11);
    }
    W *snapshot = GetEnvironmentStringsW();
    CHECK(snapshot && contains(snapshot, VAR L"=日本語"), 12);
    W path[260];
    U len = GetModuleFileNameW(0, path, 260);
    CHECK(len && len < 260, 13);
    Startup startup = {sizeof startup};
    Child info;
    CHECK(CreateProcessW(path, command, 0, 0, 0, 4 | (GROUP == 1 ? 0x400 : 0), supplied, 0,
                         &startup, &info),
          14);
    CHECK(SetEnvironmentVariableW(SHORT, L"after") && SetEnvironmentVariableW(VAR, 0), 15);
    CHECK(contains(snapshot, VAR L"=日本語") && contains(snapshot, SHORT L"=abc"), 16);
    W *now = GetEnvironmentStringsW();
    CHECK(now && !contains(now, VAR L"=日本語") && contains(now, SHORT L"=after"), 17);
    CHECK(FreeEnvironmentStringsW(snapshot) && FreeEnvironmentStringsW(now), 18);
    CHECK(ResumeThread(info.thread) == 1 && !WaitForSingleObject(info.process, 4000), 19);
    U code;
    CHECK(GetExitCodeProcess(info.process, &code), 20);
    if (code != 0x87654321u)
        ExitProcess(code ? code : 21);
    CHECK(CloseHandle(info.thread) && CloseHandle(info.process), 22);
    CHECK(GetEnvironmentVariableW(SHORT, buffer, 128) == 5 && same(buffer, L"after"), 23);
    U done;
    CHECK(WriteFile(GetStdHandle(-11), result, 64, &done, 0) && done == 64, 24);
    ExitProcess(0);
}
