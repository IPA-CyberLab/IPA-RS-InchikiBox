#include "../asload/api.h"
typedef U (*Query)(void);
static U name_kind(H module) {
    W path[260];
    U size = GetModuleFileNameW(module, path, 260);
    CHECK(size && size < 260, 20);
    U pos = size;
    while (pos && path[pos - 1] != '\\')
        pos--;
    for (U i = pos; i < size; ++i)
        if (path[i] >= 'A' && path[i] <= 'Z')
            path[i] += 'a' - 'A';
    return equal(path + pos, L"kernelbase.dll") ? 1 : equal(path + pos, L"kernel32.dll") ? 2 : 3;
}
void start(void) {
    static const char mixed[] = "API-MS-Win-Core-ProcessThreads-L1-1-0";
    static const W lower[] = L"api-ms-win-core-processthreads-l1-1-0.dll";
    H direct = LoadLibraryExW(lower, 0, 0);
    CHECK(direct, 21);
    note(kind(direct));
    note(name_kind(direct));
    H second = LoadLibraryA(mixed);
    note(kind(second));
    note(second == direct);
    note(GetModuleHandleA(mixed) == direct);
    H pinned = 0;
    note(GetModuleHandleExW(2, lower, &pinned));
    note(pinned == direct);
    H p = GetProcAddress(direct, "GetCurrentProcessId");
    CHECK(p, 22);
    Query id = (Query)p;
    U before = id();
    note(before != 0);
    H found = 0;
    note(GetModuleHandleExW(6, p, &found));
    note(kind(found));
    note(found == direct);
    note(GetProcAddress(direct, "getcurrentprocessid") == 0);
    note(GetLastError());
    if (second)
        CHECK(FreeLibrary(second), 23);
    note(id() == before);
    note(FreeLibrary(direct));
    note(kind(GetModuleHandleW(lower)));
    done();
}
