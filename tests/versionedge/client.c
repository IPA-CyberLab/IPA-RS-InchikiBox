// Use the same version resource as fileversion, but a different probe.
// Check untouched bytes as well as failure/success at boundary sizes.
#include "../editor/windows.h"
API H GetStdHandle(U);
API U GetLastError(void);
API void SetLastError(U);
API U GetModuleFileNameW(H, W *, U);
API U GetFileVersionInfoSizeW(const W *, U *);
API int GetFileVersionInfoW(const W *, U, U, H);
API int VerQueryValueW(const void *, const W *, H *, U *);
typedef unsigned char B;
static U output[96], used;
static B bytes[2048];
static W path[260];
static void note(U value) {
    if (used >= 95)
        ExitProcess(99);
    output[used++] = value;
}
static U word(U at) {
    return bytes[at] | (bytes[at + 1] << 8);
}
void start(void) {
    if (!GetModuleFileNameW(0, path, 260))
        ExitProcess(1);
    U maximum = GetFileVersionInfoSizeW(path, 0);
    if (maximum < 140 || maximum > sizeof bytes)
        ExitProcess(2);
    U changed = 0, first = 0, errors = 0, inconsistent = 0;
    for (U n = 0; n <= 132; n++) {
        bytes[0] = bytes[1] = 0;
        SetLastError(29);
        int ok = GetFileVersionInfoW(path, 0, n, bytes);
        U err = GetLastError();
        if (!changed && word(0))
            changed = n;
        if (!first && ok)
            first = n;
        if (changed && !word(0))
            inconsistent++;
        if (first && !ok)
            inconsistent++;
        if (err != (first ? 0 : changed ? 13 : 122))
            errors++;
        if (n < 92 || (n & 3))
            continue;
        U end = word(0);
        note(n);
        note(ok);
        note(err);
        note(end);
        note(word(2));
        note(word(end));
        note(word(end + 2));
    }
    note(changed);
    note(first);
    note(errors);
    note(inconsistent);
    output[95] = used;
    U n;
    ExitProcess(
        WriteFile(GetStdHandle(-11), output, sizeof output, &n, 0) && n == sizeof output ? 0 : 3);
}
