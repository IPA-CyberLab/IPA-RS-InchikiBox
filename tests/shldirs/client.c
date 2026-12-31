// Only local names in a new scratch directory, cleaned before the report.
#include "../shltext/api.h"
static W base[260], folder[260], file[260];
static char narrow[260];
void start(void) {
    U n = GetCurrentDirectoryW(260, base);
    CHECK(n && n < 222 && GetCurrentDirectoryA(260, narrow) < 222, 20);
    CHECK(PathCombineW(folder, base, L"BoxEmpty") == folder, 21);
    CHECK(PathAppendA(narrow, "BoxEmpty"), 22);
    CHECK(PathCombineW(file, folder, L"a.txt") == file, 23);
    note(!!PathFileExistsW(folder));
    note(!!PathIsDirectoryEmptyW(folder));
    CHECK(CreateDirectoryW(folder, 0), 24);
    note(!!PathFileExistsW(folder));
    note(!!PathFileExistsA(narrow));
    note(PathIsDirectoryW(folder));
    note(PathIsDirectoryA(narrow));
    note(!!PathIsDirectoryEmptyW(folder));
    note(!!PathIsDirectoryEmptyA(narrow));
    create(file);
    note(!!PathFileExistsW(file));
    note(!!PathIsDirectoryW(file));
    note(!!PathIsDirectoryEmptyW(folder));
    note(!!PathIsDirectoryEmptyA(narrow));
    CHECK(DeleteFileW(file), 25);
    note(!!PathIsDirectoryEmptyW(folder));
    CHECK(CreateDirectoryW(L"BoxEmpty\\Child", 0), 26);
    note(!!PathIsDirectoryEmptyW(folder));
    CHECK(RemoveDirectoryW(L"BoxEmpty\\Child") && RemoveDirectoryW(folder), 27);
    note(!!PathFileExistsA(narrow));
    note(!!PathIsDirectoryW(folder));
    finish();
}
