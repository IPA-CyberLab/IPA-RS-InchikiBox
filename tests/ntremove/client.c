#include "../ntpath/path.h"
static void remove_path(Attr *a, const W *path) {
    prepare();
    note(NtDeleteFile(a));
    note(GetLastError());
    note(NtQueryAttributesFile(a, &data));
    note(GetFileAttributesW(path));
    note(GetLastError());
}
void start(void) {
    setup();
    const W *path = L"列挙\\削除.dat";
    Attr *relative = target(directory, L"削除.dat");
    remove_path(relative, path);
    make_file(path);
    H h = CreateFileW(path, 0x80000000u, 1, 0, 3, 128, 0);
    CHECK(h != INVALID, 75);
    remove_path(relative, path);
    CHECK(CloseHandle(h), 76);
    CHECK(SetFileAttributesW(path, 1), 77);
    remove_path(relative, path);
    CHECK(SetFileAttributesW(path, 128), 78);
    h = CreateFileW(path, 0x80000000u, 7, 0, 3, 128, 0);
    CHECK(h != INVALID, 79);
    remove_path(relative, path);
    prepare();
    note(NtQueryInformationFile(h, &io, &data, 24, 5));
    note(data.b[20]);
    note(data.x[4]);
    note((U)data.q[1]);
    note(CloseHandle(h));
    note(GetFileAttributesW(path));
    note(GetLastError());
    if (GetFileAttributesW(path) != ~0u)
        CHECK(DeleteFileW(path), 80);
    make_file(path);
    remove_path(target(0, full(path, 1)), path);
    if (GetFileAttributesW(path) != ~0u)
        CHECK(DeleteFileW(path), 80);
    end_scan();
}
