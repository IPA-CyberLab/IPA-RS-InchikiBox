// Only run on the interpreter's private consoles with explicit role
// names. No host window, terminal or shared title is required.
typedef unsigned long D;
typedef unsigned short W;
typedef struct {
    D size, pad;
    W *reserved, *desktop, *title;
    unsigned char tail[72];
} Startup;
_Static_assert(sizeof(Startup) == 104, "startup ABI");
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(D);
#define CHECK(v, n)                                                                                \
    do {                                                                                           \
        if (!(v))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
API const W *GetCommandLineW(void);
API D GetCurrentProcessId(void);
API void GetStartupInfoW(Startup *);
API D GetConsoleTitleW(W *, D);
API D GetConsoleOriginalTitleW(W *, D);
API D GetConsoleTitleA(char *, D);
API D GetConsoleOriginalTitleA(char *, D);
API int SetConsoleTitleW(const W *);
API int SetConsoleTitleA(const char *);
API int SetConsoleOutputCP(D);
API D GetLastError(void);
API D GetConsoleProcessList(D *, D);
API void Sleep(D);
static int match(const W *s, const W *t) {
    while (*s && *s == *t) {
        ++s;
        ++t;
    }
    return *s == *t;
}
static int equal(const char *s, const char *t) {
    while (*s && *s == *t) {
        ++s;
        ++t;
    }
    return *s == *t;
}
static int role(void) {
    const W *cmd = GetCommandLineW();
    D n = 0;
    while (cmd[n])
        ++n;
    static const W left[] = L" inchiki-left", right[] = L" inchiki-right";
    D a = sizeof left / sizeof *left - 1, b = sizeof right / sizeof *right - 1;
    if (n >= a && match(cmd + n - a, left))
        return 0;
    CHECK(n >= b && match(cmd + n - b, right), 10);
    return 1;
}
void start(void) {
    int second = role();
    D me = GetCurrentProcessId();
    D list[2] = {0, 0x7e7e7e7e};
    CHECK(GetConsoleProcessList(list, 2) == 1 && list[0] == me && list[1] == 0x7e7e7e7e, 11);
    CHECK(!GetConsoleProcessList(list, 0) && GetLastError() == 87, 12);
    CHECK(!GetConsoleProcessList(0, 1) && GetLastError() == 87, 13);
    static W original[300], title[300];
    static char a[600], b[600];
    Startup si;
    GetStartupInfoW(&si);
    D n = GetConsoleOriginalTitleW(original, 300);
    CHECK(si.title && n && n < 300 && match(original, si.title), 14);
    CHECK(GetConsoleTitleW(title, 300) == n && match(title, original), 15);
    CHECK(GetConsoleOriginalTitleA(a, 600) && GetConsoleTitleA(b, 600) && equal(a, b), 16);
    CHECK(SetConsoleTitleA("\x93\xfa\x96\x7b"), 17);
    CHECK(GetConsoleTitleW(title, 300) == 2 && match(title, L"日本"), 18);
    CHECK(GetConsoleTitleA(b, 600) == 4 && equal(b, "\x93\xfa\x96\x7b"), 19);
    CHECK(SetConsoleOutputCP(65001), 20);
    CHECK(GetConsoleTitleA(b, 600) == 6 && equal(b, "\xe6\x97\xa5\xe6\x9c\xac"), 21);
    CHECK(SetConsoleTitleA("\xe4\xbf\x9d\xe5\xad\x98"), 22);
    CHECK(GetConsoleTitleW(title, 300) == 2 && match(title, L"保存"), 23);
    CHECK(!SetConsoleTitleA("\xe6\x97") && GetLastError() == 1113, 24);
    CHECK(GetConsoleTitleW(title, 300) == 2 && match(title, L"保存"), 25);
    CHECK(SetConsoleTitleW(L"資料\xD83D\xDCD6") && GetConsoleTitleA(b, 600) == 10, 26);
    CHECK(equal(b, "\xe8\xb3\x87\xe6\x96\x99\xf0\x9f\x93\x96"), 27);
    const W *wanted = second ? L"発送先" : L"受信箱";
    CHECK(SetConsoleTitleW(wanted), 28);
    Sleep(5);
    title[2] = 0x7d7d;
    CHECK(GetConsoleTitleW(title, 2) == 3 && title[0] == wanted[0] && !title[1] &&
              title[2] == 0x7d7d,
          29);
    CHECK(GetConsoleTitleW(title, 300) == 3 && match(title, wanted), 30);
    CHECK(GetConsoleOriginalTitleW(title, 300) == n && match(title, original), 31);
    CHECK(SetConsoleTitleW(L""), 32);
    title[0] = 34;
    CHECK(!GetConsoleTitleW(title, 300) && !title[0], 33);
    ExitProcess(0);
}
