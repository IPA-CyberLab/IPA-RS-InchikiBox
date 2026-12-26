// Three launches in a disposable profile. A foreign or stale fixture is
// never overwritten on the initial visit.
#define KEY_SELF
#include "../ntkeys/api.h"
API const W *GetCommandLineW(void);
#define check(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static W text[16], name[12];
static _Alignas(8) U buf[10];
static int equal(const W *a, const W *b, unsigned count) {
    for (U i = 0; i < count; i++)
        if (a[i] != b[i])
            return 0;
    return 1;
}
void start(void) {
    const W *args = GetCommandLineW();
    U n = 0;
    while (args[n])
        n++;
    check(n >= 2 && args[n - 2] == ' ', 9);
    W op = args[n - 1];
    H root = 0, key = 0;
    U disposition;
    Text child = {4, 6, L"設定!"}, value = {8, 10, L"Font!"};
    Attr attr = {sizeof(Attr), 0, &child, 64, 0, 0};
    if (op == '1') {
        check(!RegCreateKeyExW(ROOT, path, 0, 0, 0, ALL, 0, &root, &disposition) &&
                  disposition == 1,
              10);
        attr.root = root;
        check(!NtCreateKey(&key, ALL, &attr, 0, 0, 0, &disposition) && disposition == 1, 11);
        check(!NtSetValueKey(key, &value, 0, 1, L"明朝", 6), 12);
        check(!NtFlushKey(key), 13);
    } else {
        check(op == '2' || op == '3', 14);
        check(!RegOpenKeyExW(ROOT, path, 0, ALL, &root), 15);
        attr.root = root;
        check(!NtOpenKey(&key, ALL, &attr), 16);
        U cap = 12, bytes = sizeof text, type = 0;
        const W *expected = op == '2' ? L"明朝" : L"書体";
        check(!RegEnumValueW(key, 0, name, &cap, 0, &type, text, &bytes), 17);
        check(cap == 4 && bytes == 6 && type == 1 && equal(name, L"Font", 5) &&
                  equal(text, expected, 3),
              18);
        value.data = L"foNT?";
        check(!NtQueryValueKey(key, &value, 2, buf, sizeof buf, &bytes), 19);
        check(bytes == 18 && buf[1] == 1 && buf[2] == 6 && equal((W *)(buf + 3), expected, 3), 20);
        if (op == '2') {
            check(!RegSetValueExW(key, L"FONT", 0, 1, L"書体", 6), 21);
        } else {
            check(!NtDeleteValueKey(key, &value), 22);
            check(!NtDeleteKey(key), 23);
        }
    }
    check(!NtClose(key) && !RegCloseKey(root), 24);
    if (op == '3')
        check(!RegDeleteKeyW(ROOT, path), 25);
    ExitProcess(0);
}
