// Use only the initially empty working directory supplied by the harness.
// Never print the comparison machine's absolute path or time-derived ID.
#include "../tempdir/api.h"
static W name[260], next[260];
static char ansi[260];
static int valid(const W *p, U number) {
    if (!number || p[0] != '.' || p[1] != '\\' || p[2] != 'I' || p[3] != 'B' || p[4] != 'X')
        return 0;
    U n = 0, i = 5;
    for (; i < 9; ++i) {
        U c = p[i];
        if (c == '.')
            break;
        if (c >= '0' && c <= '9')
            c -= '0';
        else if ((c | 32) >= 'a' && (c | 32) <= 'f')
            c = (c | 32) - 'a' + 10;
        else
            return 0;
        n = 16 * n + c;
    }
    return n == number && (temp_equal(p + i, L".tmp") || temp_equal(p + i, L".TMP"));
}
static void inspect(H file) {
    CHECK(file != (H)-1, 10);
    Word length = ~0ULL;
    OBS(GetFileSizeEx(file, &length));
    both(length);
    OBS(CloseHandle(file));
}
void start(void) {
    SetLastError(MARK);
    U first = GetTempFileNameW(L".", L"IBXmore", 0, name);
    note(first != 0);
    note(GetLastError());
    CHECK(valid(name, first), 1);
    OBS(GetFileAttributesW(name));
    inspect(CreateFileW(name, 0xc0000000, 0, 0, 3, 0, 0));
    SetLastError(MARK);
    U second = GetTempFileNameW(L".", L"IBX", 0, next);
    note(second && first != second);
    note(GetLastError());
    CHECK(valid(next, second) && !temp_equal(name, next), 2);
    OBS(DeleteFileW(next));
    OBS(GetFileAttributesW(next));
    SetLastError(MARK);
    U repeat = GetTempFileNameW(L".", L"IBX", first, next);
    note(repeat == first);
    note(GetLastError());
    note(temp_equal(next, name));
    OBS(DeleteFileW(name));
    SetLastError(MARK);
    U third = GetTempFileNameA(".\\", "IBX", 0, ansi);
    note(third != 0);
    note(GetLastError());
    for (U i = 0; i < 260; ++i)
        name[i] = (unsigned char)ansi[i];
    CHECK(valid(name, third), 3);
    inspect(CreateFileA(ansi, 0x80000000, 0, 0, 3, 0, 0));
    OBS(DeleteFileA(ansi));
    OBS(GetFileAttributesW(name));
    SetLastError(MARK);
    note(GetTempFileNameW(L"missing", L"IBX", 0, name) != 0);
    note(GetLastError());
    done();
}
