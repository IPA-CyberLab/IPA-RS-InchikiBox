// Compare classic and extended information classes on the same volume.
// Record failures separately from the observed source and target names.
#include "../renameopen/request.h"
#include "../msipkg/report.h"
static const W oldname[] = L"入力", target[] = L"保存";
static void field(D value) {
    if (pos)
        append(",");
    number(value);
}
static D move(Q f, int native, D mode) {
    if (mode)
        return rename_to(f, native, target, mode == 1 ? 1 : 3);
    Rename r;
    r.flags = 1;
    r.pad = r.directory = 0;
    r.bytes = sizeof target - 2;
    for (D i = 0; i < sizeof target / 2; ++i)
        r.chars[i] = target[i];
    Io io;
    if (native)
        return NtSetInformationFile(f, &io, &r, 20 + sizeof target, 10);
    return SetFileInformationByHandle(f, 3, &r, 20 + sizeof target) ? 0 : GetLastError();
}
static void trial(int native, D mode, D share) {
    Q f = CreateFileW(oldname, 0xc0010000, 7, 0, 1, 128, 0);
    Q existing = CreateFileW(target, 0x80000000, share, 0, 1, 128, 0);
    Q latest = identity(f), earlier = identity(existing);
    CHECK(latest != earlier, 1);
    field(move(f, native, mode));
    field(identity(existing) == earlier);
    int gone = GetFileAttributesW(oldname) == ~0u;
    field(gone);
    CHECK(CloseHandle(f) && CloseHandle(existing), 2);
    Q current = CreateFileW(target, 0x80000000, 7, 0, 3, 128, 0);
    field(identity(current) == latest);
    CHECK(CloseHandle(current) && DeleteFileW(target), 3);
    if (!gone)
        CHECK(DeleteFileW(oldname), 4);
}
void start(void) {
    for (int native = 0; native < 2; ++native)
        for (D mode = 0; mode < 3; ++mode) {
            trial(native, mode, 7);
            trial(native, mode, 3);
            trial(native, mode, 0);
        }
    finish(0);
}
