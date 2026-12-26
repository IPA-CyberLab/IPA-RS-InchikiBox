#include "../ntkeys/api.h"
typedef unsigned long long Q;
static Q seen;
static void info(H key, U n) {
    W text[9] = {0x55, 0x55};
    U sub = 77, max = 77, cls = 77, count = 77, nam = 77, bytes = 77;
    Q t = 0;
    note(RegQueryInfoKeyW(key, text, &n, 0, &sub, &max, &cls, &count, &nam, &bytes, 0, &t));
    note(text[0]);
    note(n);
    note(sub);
    note(max);
    note(cls);
    note(count);
    note(nam);
    note(bytes);
    note(t != 0 && (!seen || seen == t));
    if (t)
        seen = t;
}
static void checkname(H key, U index, U n, U cap) {
    W text[9] = {0x55, 0x55, 0x55, 0x55, 0x55}, others[9] = {0x66};
    Q t = 0;
    note(RegEnumKeyExW(key, index, text, &n, 0, others, &cap, &t));
    note(n);
    note(text[0]);
    note(text[1]);
    note(text[3]);
    note(text[4]);
    note(cap);
    note(others[0]);
    note(t ? (t == seen ? 1 : 2) : 0);
}
void start(void) {
    begin();
    H child, leaf;
    if (RegCreateKeyExW(root, L"青MiX", 0, 0, 0, ALL, 0, &child, 0) ||
        RegCreateKeyExW(child, L"日本資料", 0, 0, 0, ALL, 0, &leaf, 0))
        ExitProcess(92);
    U bytes[2] = {123, 57};
    if (RegSetValueExW(child, L"test", 0, 3, bytes, 7) || RegSetValueExW(child, 0, 0, 4, bytes, 4))
        ExitProcess(94);
    info(child, 9);
    info(child, 0);
    checkname(root, 0, 8, 8);
    checkname(root, 0, 0, 8);
    checkname(root, 0, 4, 8);
    checkname(root, 0, 5, 0);
    checkname(root, 0, 5, 1);
    checkname(root, 1, 5, 1);
    W text[10] = {0x55};
    note(RegEnumKeyW(root, 0, text, 4));
    note(text[0]);
    note(RegEnumKeyW(root, 0, text, 5));
    note(text[0]);
    U n = 0x42;
    note(RegQueryInfoKeyW(root, 0, &n, 0, 0, 0, 0, 0, 0, 0, 0, 0));
    note(n);
    note(RegQueryInfoKeyW(root, text, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0));
    note(RegQueryInfoKeyW(root, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0));
    if (RegCloseKey(leaf) || RegDeleteKeyW(child, L"日本資料") || RegCloseKey(child) ||
        RegDeleteKeyW(root, L"青MiX"))
        ExitProcess(93);
    finish();
}
