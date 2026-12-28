#include "../wsa/api.h"
typedef struct {
    D size;
    W *scheme;
    D scheme_len, kind;
    W *host;
    D host_len;
    W port;
    W *user;
    D user_len;
    W *password;
    D password_len;
    W *path;
    D path_len;
    W *extra;
    D extra_len;
} Parts;
typedef struct {
    D flags, methods;
    const W *url;
    H reserved;
    D more;
    int autologon;
} Discover;
typedef struct {
    D access;
    W *proxy, *bypass;
} Info;
typedef struct {
    int detect;
    W *pac, *proxy, *bypass;
} Config;
_Static_assert(sizeof(Parts) == 104 && __builtin_offsetof(Parts, path) == 72, "URL_COMPONENTS");
_Static_assert(sizeof(Discover) == 32 && sizeof(Info) == 24 && sizeof(Config) == 32, "proxy");
API D GetLastError(void);
API H GlobalFree(H);
API H WinHttpOpen(const W *, D, const W *, const W *, D);
API int WinHttpCloseHandle(H);
API int WinHttpSetTimeouts(H, int, int, int, int);
API int WinHttpQueryOption(H, D, H, D *);
API int WinHttpGetDefaultProxyConfiguration(Info *);
API int WinHttpGetIEProxyConfigForCurrentUser(Config *);
API int WinHttpDetectAutoProxyConfigUrl(D, W **);
API int WinHttpGetProxyForUrl(H, const W *, Discover *, Info *);
API int WinHttpCrackUrl(const W *, D, D, Parts *);
static const W url[] = L"https://localhost:8443/desk/日本?q=3";
static W host[64];
static int eq(const W *a, const W *b) {
    for (D i = 0; i < 64; i++) {
        if (a[i] != b[i])
            return 0;
        if (!a[i])
            return 1;
    }
    return 0;
}
static void crack(void) {
    Parts c = {sizeof c};
    c.scheme_len = c.path_len = c.extra_len = (D)-1;
    c.host = host;
    c.host_len = 64;
    CHECK(WinHttpCrackUrl(url, 0, 0, &c), 1);
    CHECK(c.kind == 2 && c.port == 8443 && c.scheme_len == 5 && c.scheme == url, 2);
    CHECK(c.host_len == 9 && eq(host, L"localhost"), 3);
    CHECK(c.path_len == 8 && c.path[0] == '/' && c.path[6] == L'日' && c.path[7] == L'本', 4);
    CHECK(c.extra_len == 4 && eq(c.extra, L"?q=3"), 5);
    Parts limited = {sizeof limited};
    limited.host = host;
    limited.host_len = 2;
    CHECK(!WinHttpCrackUrl(url, 0, 0, &limited) && GetLastError() == 122, 6);
}
static void private_checks(H session) {
    Parts c = {sizeof c};
    c.user_len = c.password_len = c.host_len = c.path_len = (D)-1;
    CHECK(WinHttpCrackUrl(L"http://ab:c@127.0.0.1/a?b", 0, 0, &c), 20);
    CHECK(c.kind == 1 && c.port == 80 && c.user_len == 2 && c.password_len == 1, 21);
    CHECK(c.host_len == 9 && c.path_len == 4 && eq(c.path, L"/a?b"), 22);
    Parts d = {sizeof d};
    CHECK(!WinHttpCrackUrl(L"http://localhost:65536", 0, 0, &d) && GetLastError() == 12005, 23);
    CHECK(!WinHttpCrackUrl(L"file:///demo", 0, 0, &d) && GetLastError() == 12006, 24);
    CHECK(!WinHttpCrackUrl(L"http://bad\r\n", 0, 0, &d), 25);
    Info info = {0};
    CHECK(WinHttpGetDefaultProxyConfiguration(&info), 26);
    CHECK(info.access == 1 && !info.proxy && !info.bypass, 27);
    Config current;
    CHECK(!WinHttpGetIEProxyConfigForCurrentUser(&current) && GetLastError() == 2, 28);
    Discover opts = {1, 3};
    CHECK(!WinHttpGetProxyForUrl(session, url, &opts, &info) && GetLastError() == 12180, 29);
    opts.methods = 0;
    CHECK(!WinHttpGetProxyForUrl(session, url, &opts, &info) && GetLastError() == 87, 30);
    W *pac = (W *)1;
    CHECK(!WinHttpDetectAutoProxyConfigUrl(3, &pac) && GetLastError() == 12180 && !pac, 31);
    H named = WinHttpOpen(0, 3, L"localhost:3128", L"<local>", 0);
    D n = 0;
    CHECK(named && !WinHttpQueryOption(named, 38, 0, &n) && GetLastError() == 122 && n == 24, 32);
    CHECK(WinHttpQueryOption(named, 38, &info, &n) && info.access == 3, 33);
    CHECK(eq(info.proxy, L"localhost:3128") && eq(info.bypass, L"<local>"), 34);
    CHECK(WinHttpCloseHandle(named), 35);
    CHECK(!GlobalFree(info.proxy) && !GlobalFree(info.bypass), 36);
    CHECK(!WinHttpOpen(0, 1, L"localhost", 0, 0), 37);
    CHECK(!WinHttpSetTimeouts(session, 1, 1, 1, -2) && GetLastError() == 87, 38);
    for (D i = 0; i < 64; i++) {
        H fresh = WinHttpOpen(0, 1, 0, 0, 0);
        CHECK(fresh && fresh != named && !WinHttpCloseHandle(named), 39);
        CHECK(WinHttpCloseHandle(fresh), 40);
    }
}
void start(void) {
    crack();
    H h = WinHttpOpen(L"InchikiBox/1", 1, 0, 0, 0);
    CHECK(h && WinHttpSetTimeouts(h, 100, 200, 300, 400), 7);
    D value = 0, n = 4;
    CHECK(WinHttpQueryOption(h, 3, &value, &n) && value == 200 && n == 4, 8);
    const W *cmd = GetCommandLineW();
    unsigned end = 0;
    while (cmd[end])
        ++end;
    if (end >= 8 && eq(cmd + end - 8, L" private"))
        private_checks(h);
    n = 4;
    CHECK(WinHttpQueryOption(h, 6, &value, &n) && value == 400, 9);
    CHECK(WinHttpCloseHandle(h), 10);
    ExitProcess(0);
}
