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
static void capacity(U size) {
    for (U i = 0; i < sizeof bytes; i++)
        bytes[i] = 0x55;
    SetLastError(29);
    int ok = GetFileVersionInfoW(path, 0, size, bytes);
    note(ok);
    note(GetLastError());
    note(bytes[0] | (bytes[1] << 8));
    U changed = 0;
    for (U i = 0; i < sizeof bytes; i++)
        if (bytes[i] != 0x55)
            changed = i + 1;
    note(changed);
}
static void query(const W *name) {
    H value = path;
    U count = 0xffff;
    SetLastError(29);
    int ok = VerQueryValueW(bytes, name, &value, &count);
    note(ok);
    note(GetLastError());
    note(count);
    note(!value ? 0 : value == path ? 1 : (U)((Word)value - (Word)bytes));
}
void start(void) {
    if (!GetModuleFileNameW(0, path, 260))
        ExitProcess(1);
    U size = GetFileVersionInfoSizeW(path, 0);
    if (size < 100 || size > sizeof bytes || !GetFileVersionInfoW(path, 0, size, bytes))
        ExitProcess(2);
    U data = bytes[0] | (bytes[1] << 8);
    note(data);
    note(size);
    static const U small[] = {0, 1, 39, 40, 52, 91, 92, 128};
    for (U i = 0; i < sizeof small / sizeof(U); i++)
        capacity(small[i]);
    for (U i = data - 2; i <= data + 5; i++)
        capacity(i);
    capacity(size - 1);
    capacity(size);
    query(L"");
    query(L"StringFileInfo\\041104b0\\FileVersion");
    query(L"\\StringFileInfo");
    query(L"\\StringFileInfo\\040904B0");
    query(L"\\\\VarFileInfo\\\\Translation\\");
    output[95] = used;
    U n;
    ExitProcess(
        WriteFile(GetStdHandle(-11), output, sizeof output, &n, 0) && n == sizeof output ? 0 : 3);
}
