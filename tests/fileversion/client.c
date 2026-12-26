// Inspect this image only. All strings and numeric versions come from app.rc.
#include "../editor/windows.h"
API H GetStdHandle(U);
API U GetLastError(void);
API void SetLastError(U);
API U GetModuleFileNameW(H, W *, U);
API U GetModuleFileNameA(H, char *, U);
API H FindResourceW(H, const W *, const W *);
API U SizeofResource(H, H);
API H LoadResource(H, H);
API const W *LockResource(H);
API U GetFileVersionInfoSizeW(const W *, U *);
API U GetFileVersionInfoSizeA(const char *, U *);
API U GetFileVersionInfoSizeExW(U, const W *, U *);
API U GetFileVersionInfoSizeExA(U, const char *, U *);
API int GetFileVersionInfoW(const W *, U, U, H);
API int GetFileVersionInfoA(const char *, U, U, H);
API int GetFileVersionInfoExW(U, const W *, U, U, H);
API int GetFileVersionInfoExA(U, const char *, U, U, H);
API int VerQueryValueW(const void *, const W *, H *, U *);
API int VerQueryValueA(const void *, const char *, H *, U *);
typedef unsigned char B;
static U output[96], used;
static B bytes[4096], small[32];
static W path[260];
static char ansi[260];
static void note(U value) {
    if (used >= 95)
        ExitProcess(99);
    output[used++] = value;
}
static void query(const W *name) {
    H result = small;
    U n = 0xabcd;
    SetLastError(29);
    int ok = VerQueryValueW(bytes, name, &result, &n);
    note(ok);
    note(GetLastError());
    note(n);
    note(result == small ? 1 : result == 0 ? 0 : (U)((Word)result - (Word)bytes));
    if (ok) {
        U hash = 0;
        for (U i = 0; i < n; i++)
            hash = hash * 31 + ((const W *)result)[i];
        note(hash);
    }
}
void start(void) {
    if (!GetModuleFileNameW(0, path, 260) || !GetModuleFileNameA(0, ansi, 260))
        ExitProcess(1);
    H r = FindResourceW(0, (W *)1, (W *)16);
    const W *raw = LockResource(LoadResource(0, r));
    if (!raw)
        ExitProcess(2);
    U length = SizeofResource(0, r);
    note(length);
    note(raw[0]);
    U handle = 0xabc;
    U size = GetFileVersionInfoSizeW(path, &handle);
    note(size);
    note(handle);
    note(GetFileVersionInfoSizeA(ansi, 0));
    for (U flags = 1; flags <= 3; flags++) {
        note(GetFileVersionInfoSizeExW(flags, path, 0));
        note(GetFileVersionInfoSizeExA(flags, ansi, 0));
    }
    if (!size || size > sizeof bytes || length >= sizeof bytes - 8)
        ExitProcess(3);
    note(GetFileVersionInfoA(ansi, 0, size, bytes));
    note(GetFileVersionInfoExW(2, path, 0, size, bytes));
    note(GetFileVersionInfoExA(1, ansi, 0, size, bytes));
    for (U i = 0; i < sizeof bytes; i++)
        bytes[i] = 0x55;
    note(GetFileVersionInfoW(path, 0, size, bytes));
    U same = 0;
    while (same < length && bytes[same] == ((const B *)raw)[same])
        same++;
    note(same);
    for (U i = 0; i < 6; i++)
        note(bytes[length + i]);
    H value = 0;
    U n;
    if (!VerQueryValueW(bytes, L"\\", &value, &n) || n < 52)
        ExitProcess(4);
    note(n);
    note((U)((Word)value - (Word)bytes));
    for (U i = 0; i < 13; i++)
        note(((const U *)value)[i]);
    if (!VerQueryValueW(bytes, L"\\VarFileInfo\\Translation", &value, &n) || n < 8)
        ExitProcess(5);
    note(n);
    note((U)((Word)value - (Word)bytes));
    for (U i = 0; i < 4; i++)
        note(((const W *)value)[i]);
    query(L"\\StringFileInfo\\041104B0\\FileDescription");
    query(L"\\stringfileinfo\\041104b0\\productname");
    query(L"\\StringFileInfo\\040904B0\\FileVersion");
    query(L"\\StringFileInfo\\040904B0\\ProductName");
    query(L"\\StringFileInfo\\041104B0\\Absent");
    query(L"\\missing");
    if (!VerQueryValueA(bytes, "\\StringFileInfo\\040904b0\\ProductName", &value, &n))
        ExitProcess(6);
    note(n);
    note((U)((Word)value - (Word)bytes));
    if (n == 6)
        for (U i = 0; i < n; i++)
            note(((const B *)value)[i]);
    SetLastError(29);
    note(GetFileVersionInfoW(path, 0, 16, small));
    note(GetLastError());
    note(small[0] | (small[1] << 8));
    note(small[12]);
    note(small[16]);
    handle = 0xabc;
    SetLastError(29);
    note(GetFileVersionInfoSizeW(L".\\__ib_missing_file_231.exe", &handle));
    note(GetLastError());
    note(handle);
    output[95] = used;
    ExitProcess(
        WriteFile(GetStdHandle(-11), output, sizeof output, &n, 0) && n == sizeof output ? 0 : 7);
}
