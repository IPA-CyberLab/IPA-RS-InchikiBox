#include "../fsmount/mount.h"
static W target[128];
static void which(const W *name, U size) {
    prepare();
    result[0] = '-';
    U r = QueryDosDeviceW(name, result, size);
    note(!!r);
    note(GetLastError());
    note(result[0] == '-');
    if (!r)
        return;
    CHECK(r <= 128 && !result[r - 1], 60);
    note(equal(result, target, length(target) + 1));
    note(r == length(target) + 2);
}
static void final(U mode, const W *prefix) {
    prepare();
    U len = GetFinalPathNameByHandleW(file, result, 512, mode);
    CHECK(len > 8 && len < 512, 61);
    note(begins(result, prefix));
    note(ends(result, len, path));
    note(len == length(prefix) + length(current) - 2 + length(path) + 1);
    if ((mode & 7) == 1) {
        H again = CreateFileW(result, 0, 7, 0, 3, 128, 0);
        note(again != INVALID);
        if (again != INVALID)
            CHECK(CloseHandle(again), 62);
        W out[128];
        note(GetVolumePathNameW(result, out, 128));
        note(begins(out, prefix));
    }
}
void start(void) {
    identify();
    W drive[3] = {root[0], ':', 0};
    W lower[3] = {root[0] + 32, ':', 0};
    CHECK(GetVolumeNameForVolumeMountPointW(root, guid, 128), 54);
    guid[48] = 0;
    U n = QueryDosDeviceW(drive, target, 128);
    CHECK(n > 2 && n < 128 && !target[n - 1], 55);
    note(n == length(target) + 2);
    note(begins(target, L"\\Device\\"));
    which(drive, 0);
    which(drive, 2);
    which(drive, n - 2);
    which(drive, n - 1);
    which(drive, n);
    which(drive, 128);
    which(lower, 128);
    which(root, 128);
    which(guid + 4, 128);
    which(L"InchikiMissing", 128);
    final(1, guid);
    final(2, target);
    final(9, guid);
    final(10, target);
    finish();
}
