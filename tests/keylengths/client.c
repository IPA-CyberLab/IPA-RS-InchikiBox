#include "../ntkeys/api.h"
// Include odd byte capacities. Do not log the absolute FILETIME.
static U out[32];
static void small(H key, U enumerate, U mode, U n, U offset) {
    for (U i = 0; i < 32; i++)
        out[i] = 0x33333333;
    U size = 0xf0;
    U s = enumerate ? NtEnumerateKey(key, 0, mode, n ? out : 0, n, &size)
                    : NtQueryKey(key, mode, n ? out : 0, n, &size);
    note(s);
    note(size);
    note(out[0] != 0x33333333 || out[1] != 0x33333333);
    note(out[offset]);
    note(out[offset + 1]);
}
void start(void) {
    begin();
    H child;
    if (RegCreateKeyExW(root, L"日本Mi", 0, 0, 0, ALL, 0, &child, 0))
        ExitProcess(92);
    small(child, 0, 0, 0, 3);
    small(child, 0, 0, 15, 3);
    small(child, 0, 0, 16, 3);
    small(child, 0, 0, 17, 3);
    small(child, 0, 0, 23, 4);
    small(child, 0, 0, 24, 4);
    small(child, 0, 1, 23, 5);
    small(child, 0, 1, 24, 5);
    small(child, 0, 1, 27, 5);
    small(child, 0, 1, 31, 6);
    small(child, 0, 2, 43, 10);
    small(child, 0, 2, 44, 10);
    small(root, 1, 0, 15, 3);
    small(root, 1, 0, 17, 3);
    small(root, 1, 1, 31, 6);
    small(root, 1, 2, 43, 10);
    small(root, 1, 3, 50, 5);
    small(root, 1, 4, 50, 5);
    small(child, 0, 99, 0, 4);
    if (RegCloseKey(child) || RegDeleteKeyW(root, L"日本Mi"))
        ExitProcess(93);
    finish();
}
