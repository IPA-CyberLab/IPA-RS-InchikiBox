// Compare insertion and enumeration orders, access masks and deletion.
#include "../ntkeys/api.h"
static void observe(H h, U i) {
    U n = 10;
    W text[10] = {0x55};
    note(RegEnumKeyExW(h, i, text, &n, 0, 0, 0, 0));
    note(n);
    note(text[0]);
    note(text[1]);
}
static U bytes[18];
static void rights(U access) {
    H h;
    if (RegOpenKeyExW(ROOT, path, 0, access, &h))
        ExitProcess(91);
    U n = 0x77;
    note(NtQueryKey(h, 0, bytes, sizeof bytes, &n));
    note(n);
    n = 0x66;
    note(NtEnumerateKey(h, 0, 0, bytes, sizeof bytes, &n));
    note(n);
    n = 0x55;
    note(RegQueryInfoKeyW(h, 0, 0, 0, &n, 0, 0, 0, 0, 0, 0, 0));
    note(n);
    observe(h, 0);
    if (RegCloseKey(h))
        ExitProcess(92);
}
static void stats(void) {
    U n = 0, sub = 0, max = 0;
    note(RegQueryInfoKeyW(root, 0, 0, 0, &sub, &max, 0, 0, 0, 0, 0, 0));
    note(sub);
    note(max);
    note(NtEnumerateKey(root, 55, 0, bytes, sizeof bytes, &n));
    note(n);
}
void start(void) {
    begin();
    H keys[4];
    static const W *const names[] = {L"zZz", L"青", L"Btest", L"a"};
    for (U i = 0; i < 4; i++) {
        H child = 0;
        if (RegCreateKeyExW(root, names[i], 0, 0, 0, ALL, 0, &child, 0))
            ExitProcess(93);
        keys[i] = child;
    }
    stats();
    for (U i = 0; i < 5; i++)
        observe(root, i);
    rights(1);
    rights(8);
    rights(2);
    U size = 0;
    note(NtQueryKey(keys[1], 2, bytes, sizeof bytes, &size));
    note(size);
    for (U i = 2; i < 11; i++)
        note(bytes[i]);
    note(NtDeleteKey(keys[2]));
    stats();
    observe(root, 1);
    note(NtQueryKey(keys[2], 0, bytes, sizeof bytes, &size));
    note(RegQueryInfoKeyW(keys[2], 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0));
    for (U i = 0; i < 4; i++)
        if (RegCloseKey(keys[i]) || (i != 2 && RegDeleteKeyW(root, names[i])))
            ExitProcess(94);
    finish();
}
