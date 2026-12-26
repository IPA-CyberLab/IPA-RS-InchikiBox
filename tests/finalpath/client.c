#include "final.h"
static void check(U flags) {
    prepare();
    U needed = GetFinalPathNameByHandleW(file, 0, 0, flags);
    note(needed > 9 && needed < 512);
    note(GetLastError());
    prepare();
    result[0] = '-';
    note(GetFinalPathNameByHandleW(file, result, 4, flags) == needed);
    note(GetLastError());
    note(result[0] == '-');
    if (needed < 10 || needed >= 512)
        return;
    prepare();
    U actual = GetFinalPathNameByHandleW(file, result, needed, flags);
    note(actual + 1 == needed);
    note(GetLastError());
    CHECK(actual > 9 && actual < 512, 66);
    note(ends(result, actual, path));
    if ((flags & 7) == 0) {
        note(begins(result, L"\\\\?\\") && equal(result + 4, current, length(current)));
        note(GetFileAttributesW(result) != ~0u);
    } else if ((flags & 7) == 4) {
        note(begins(result, current + 2));
        prepare();
        note(NtQueryInformationFile(file, &io, &data, sizeof data, 9));
        note(data.x[0] == 2 * actual && equal(data.w + 2, result, actual));
    } else if ((flags & 7) == 1)
        note(begins(result, L"\\\\?\\Volume{"));
    else
        note(begins(result, L"\\Device\\"));
}
void start(void) {
    mounted();
    check(0);
    check(4);
    check(2);
    check(1);
    check(8);
    check(12);
    check(10);
    check(9);
    finish();
}
