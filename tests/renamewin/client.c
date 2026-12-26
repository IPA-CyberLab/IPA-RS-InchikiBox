#include "../ntpath/path.h"
static const W *src = L"列挙\\文書1.txt", *dst = L"列挙\\文書2.txt", *top = L"文書2.txt";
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
    note(rename_handle(h, 0, top, 0, 3, 16));
    note(rename_handle(h, 0, top, 0, 3, 0));
    check_path(dst, id);
    check_path(top, id);
    check_path(src, id);
    note(rename_handle(h, 0, full(src, 0), 0, 3, 0));
    check_path(src, id);
    note(rename_handle(h, 0, dst, 0, 3, 0));
    check_path(dst, id);
    note(rename_handle(h, 0, full(src, 0), 0, 3, 0));
    check_path(src, id);
    clear(dst);
    make_file(dst);
    note(rename_handle(h, 0, full(dst, 0), 0, 3, 0));
    check_path(dst, id);
    note(rename_handle(h, 0, full(dst, 0), 1, 3, 0));
    check_path(dst, id);
    CHECK(CloseHandle(h), 79);
    clear(src);
    clear(dst);
    clear(top);
    end_scan();
}
