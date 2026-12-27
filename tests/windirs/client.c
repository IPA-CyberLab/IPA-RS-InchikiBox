// Compare directory relationships and buffer effects, never host paths.
#include "api.h"
static W text[520], base[520], module[520];
static char name[520];
typedef U (*Wide)(W *, U);
typedef U (*Narrow)(char *, U);
static void inspect(Wide wide, Narrow narrow) {
    U n = wide(text, COUNT(text)), a = narrow(name, COUNT(name));
    CHECK(n > 3 && a > 3 && n < 500 && a < 500, 1);
    note(n == wlen(text) && a == alen(name));
    note(text[n - 1] != '\\' && name[a - 1] != '\\');
    note(n == a);
    int match = 1;
    for (U i = 0; i <= n; ++i)
        match &= text[i] == (unsigned char)name[i];
    note(match);
    SetLastError(MARK);
    note(wide(0, 0) == n + 1);
    note(GetLastError());
    SetLastError(MARK);
    note(narrow(0, 0) == a + 1);
    note(GetLastError());
    text[0] = text[n] = 81;
    name[0] = name[a] = 81;
    SetLastError(MARK);
    note(wide(text, n) == n + 1);
    note(GetLastError());
    note(text[0] == 81);
    note(text[n] == 81);
    SetLastError(MARK);
    note(narrow(name, a) == a + 1);
    note(GetLastError());
    note(name[0] == 81);
    note(name[a] == 81);
    text[n + 1] = name[a + 1] = 81;
    SetLastError(MARK);
    note(wide(text, n + 1) == n);
    note(GetLastError());
    note(!text[n] && text[n + 1] == 81);
    SetLastError(MARK);
    note(narrow(name, a + 1) == a);
    note(GetLastError());
    note(!name[a] && name[a + 1] == 81);
}
void start(void) {
    inspect(GetWindowsDirectoryW, GetWindowsDirectoryA);
    U len = GetWindowsDirectoryW(base, COUNT(base));
    CHECK(len && len < 490, 2);
    inspect(GetSystemWindowsDirectoryW, GetSystemWindowsDirectoryA);
    note(same16(text, base));
    inspect(GetSystemDirectoryW, GetSystemDirectoryA);
    note(same16(text + len, L"\\System32"));
    U sys = wlen(text);
    CHECK(sys < 490, 3);
    const W *tail = L"\\kernel32.dll";
    for (U i = 0; i <= 13; ++i)
        text[sys + i] = tail[i];
    H kernel = GetModuleHandleW(L"kernel32.dll");
    CHECK(kernel, 4);
    note(GetModuleFileNameW(kernel, module, COUNT(module)) == sys + 13);
    note(same16(module, text));
    note(GetModuleHandleW(text) == kernel);
    H opened = LoadLibraryExW(text, 0, 0x800);
    note(opened == kernel);
    if (opened)
        note(FreeLibrary(opened) != 0);
    else
        note(0);
    CHECK(SetEnvironmentVariableW(L"SystemRoot", L"C:\\Inchiki\\NotWindows"), 5);
    CHECK(SetEnvironmentVariableW(L"windir", L"C:\\Inchiki\\Nowhere"), 6);
    note(GetWindowsDirectoryW(text, COUNT(text)) == len && same16(text, base));
    note(GetSystemWindowsDirectoryW(text, COUNT(text)) == len && same16(text, base));
    note(GetSystemDirectoryW(text, COUNT(text)) == sys && same16(text + len, L"\\System32"));
    done();
}
