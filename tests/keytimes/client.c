#define KEY_SELF
#include "../ntkeys/api.h"
API const W *GetCommandLineW(void);
typedef unsigned long long Q;
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static Q stamp(H h) {
    Q nt[12], win = 0;
    U bytes = 0;
    CHECK(!NtQueryKey(h, 2, nt, sizeof nt, &bytes) && bytes == 44 && nt[0], 27);
    CHECK(!RegQueryInfoKeyW(h, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, &win) && win == nt[0], 28);
    return win;
}
void start(void) {
    const W *args = GetCommandLineW();
    U n = 0;
    while (args[n])
        ++n;
    CHECK(n >= 2 && args[n - 2] == ' ', 9);
    W op = args[n - 1];
    H root = 0, child = 0;
    U disposition = 0;
    Q t = 0;
    if (op == '1') {
        CHECK(!RegCreateKeyExW(ROOT, path, 0, 0, 0, ALL, 0, &root, &disposition) &&
                  disposition == 1,
              10);
        CHECK(!RegCreateKeyExW(root, L"子", 0, 0, 0, ALL, 0, &child, &disposition) &&
                  disposition == 1,
              11);
    } else {
        CHECK(op == '2' || op == '3', 12);
        CHECK(!RegOpenKeyExW(ROOT, path, 0, ALL, &root), 15);
        CHECK(!RegOpenKeyExW(root, L"子", 0, ALL, &child), 16);
        U type = 0, size = sizeof t;
        CHECK(!RegQueryValueExW(root, L"更新時刻", 0, &type, &t, &size), 17);
        CHECK(type == 11 && size == 8 && t == stamp(child), 18);
        Q entry[12];
        CHECK(!NtEnumerateKey(root, 0, 0, entry, sizeof entry, &size) && size == 18 &&
                  entry[0] == t,
              19);
        W name[8];
        Q value = 0;
        n = 8;
        CHECK(!RegEnumKeyExW(root, 0, name, &n, 0, 0, 0, &value) && n == 1 && name[0] == L'子' &&
                  name[1] == 0 && value == t,
              20);
    }
    if (op != '3') {
        CHECK(!RegSetValueExW(child, L"値", 0, 3, &op, 2), 21);
        Q changed = stamp(child);
        CHECK(changed >= t && !RegSetValueExW(root, L"更新時刻", 0, 11, &changed, 8), 22);
        CHECK(!NtFlushKey(root) && stamp(child) == changed, 23);
    } else {
        CHECK(!NtDeleteKey(child), 24);
    }
    CHECK(!NtClose(child) && !RegCloseKey(root), 25);
    if (op == '3')
        CHECK(!RegDeleteKeyW(ROOT, path), 26);
    ExitProcess(0);
}
