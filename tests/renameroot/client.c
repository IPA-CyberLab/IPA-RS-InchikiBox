#include "../ntpath/path.h"
static const W *src = L"移動A.txt", *target_path = L"列挙\\移動B.txt",
               *sub = L"列挙\\子\\移動C.txt";
static void clear(const W *path) {
    if (GetFileAttributesW(path) != ~0u)
        CHECK(DeleteFileW(path), 76);
}
void start(void) {
    setup();
    make_file(src);
    Q id = first_id;
    H h = CreateFileW(src, ACCESS, 7, 0, 3, 128, 0);
    CHECK(h != INVALID, 77);
    note(rename_handle(h, directory, L"移動B.txt", 0, 10, 0));
    check_path(target_path, id);
    check_path(src, id);
    note(rename_handle(h, directory, L"子\\移動C.txt", 0, 10, 0));
    check_path(sub, id);
    check_path(target_path, id);
    note(rename_handle(h, directory, L"存在しない\\移動C.txt", 0, 10, 0));
    note(rename_handle(h, file, L"移動C.txt", 0, 10, 0));
    note(rename_handle(h, directory, L"移動B.txt", 0, 65, 0));
    check_path(target_path, id);
    H other = CreateFileW(target_path, 0, 7, 0, 3, 128, 0);
    CHECK(other != INVALID, 78);
    note(rename_handle(h, 0, full(src, 1), 0, 10, 0));
    note(identity(other) == id);
    check_path(src, id);
    CHECK(CloseHandle(other) && CloseHandle(h), 79);
    clear(src);
    clear(target_path);
    clear(sub);
    end_scan();
}
