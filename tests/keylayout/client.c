// Record byte layouts and compare timestamps within one execution only.
#include "../ntkeys/api.h"
typedef unsigned long long Q;
static union {
    Q time;
    U word[32];
} out;
static Q query(H h, int enumerate, U mode, Q expected, U words) {
    U size = 0xf0;
    for (U i = 0; i < 32; ++i)
        out.word[i] = 0x55555555;
    U status = enumerate ? NtEnumerateKey(h, 0, mode, &out, sizeof out, &size)
                         : NtQueryKey(h, mode, &out, sizeof out, &size);
    note(status);
    note(size);
    note(out.time && (expected ? out.time == expected : out.time != 0x5555555555555555ull));
    for (U i = 2; i < words; i++)
        note(out.word[i]);
    return out.time;
}
void start(void) {
    begin();
    H child, leaf;
    if (RegCreateKeyExW(root, L"青MiX", 0, 0, 0, ALL, 0, &child, 0) ||
        RegCreateKeyExW(child, L"日本資料", 0, 0, 0, ALL, 0, &leaf, 0))
        ExitProcess(92);
    U bytes[2] = {42, 0x43};
    note(RegSetValueExW(child, L"短", 0, 4, bytes, 4));
    note(RegSetValueExW(child, L"長い値名", 0, 3, bytes, 7));
    note(RegSetValueExW(root, L"a", 0, 3, bytes, 1));
    Q t = query(child, 0, 0, 0, 7);
    query(child, 0, 1, t, 9);
    query(child, 0, 2, t, 12);
    query(child, 0, 4, t, 10);
    query(root, 1, 0, t, 7);
    query(root, 1, 1, t, 9);
    query(root, 1, 2, t, 12);
    query(root, 0, 2, 0, 12);
    if (RegCloseKey(leaf) || RegDeleteKeyW(child, L"日本資料") || RegCloseKey(child) ||
        RegDeleteKeyW(root, L"青MiX"))
        ExitProcess(93);
    finish();
}
