// Private test desktop only. Address one known child by PID and by the
// exact class and caption of our notebook. No system-wide input injection.
typedef unsigned U;
typedef unsigned short W;
typedef unsigned long long Word;
typedef void *H;
#define API __declspec(dllimport)
API const W *GetCommandLineW(void);
API void Sleep(U);
API __declspec(noreturn) void ExitProcess(U);
API H FindWindowW(const W *, const W *);
API U GetWindowThreadProcessId(H, U *);
API int PostMessageW(H, U, Word, Word);
static U expected;
static int owned(H w) {
    U pid;
    return w && GetWindowThreadProcessId(w, &pid) && pid == expected;
}
static void send(H w, U code, U key, U value) {
    if (!owned(w) || !PostMessageW(w, code, key, value))
        ExitProcess(5);
}
void start(void) {
    const W *p = GetCommandLineW();
    int quoted = 0;
    while (*p && (quoted || (*p != ' ' && *p != '\t'))) {
        if (*p == '"')
            quoted = !quoted;
        p++;
    }
    while (*p == ' ' || *p == '\t')
        p++;
    while (*p >= '0' && *p <= '9') {
        Word next = 10ull * expected + *p++ - '0';
        if (next > 0xffffffffu)
            ExitProcess(1);
        expected = (U)next;
    }
    if (!expected || p[0] != ' ' || (p[1] != '1' && p[1] != '2') || p[2] != ' ')
        ExitProcess(2);
    int reopen = p[1] == '2';
    p += 3;
    U n = 0;
    while (p[n]) {
        if (p[n] < 32 || p[n] == '"' || n == 10)
            ExitProcess(3);
        n++;
    }
    if (!n)
        ExitProcess(3);
    H w = 0;
    for (U i = 0; i < 500; i++) {
        w = FindWindowW(L"文机 x64", L"文机 x64");
        if (owned(w))
            break;
        w = FindWindowW(L"文机 ARM64", L"文机 ARM64");
        if (owned(w))
            break;
        Sleep(5);
    }
    if (!owned(w))
        ExitProcess(4);
    if (reopen) {
        send(w, 0x201, 1, 38 + (100 << 16));
        send(w, 0x202, 0, 38 + (100 << 16));
    }
    for (U i = 0; i < n; i++)
        send(w, 0x102, p[i] == '|' ? 13 : p[i], 1);
    send(w, 0x100, 0x71, 1);
    send(w, 0x10, 0, 0);
    ExitProcess(0);
}
