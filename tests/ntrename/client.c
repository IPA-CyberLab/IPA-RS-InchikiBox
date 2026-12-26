#include "../ntpath/path.h"
static const W *source = L"列挙\\移動.doc", *dest = L"列挙\\書類.doc", *base = L"列挙\\新規.doc";
static void clear(const W *path) {
    if (GetFileAttributesW(path) != ~0u)
        CHECK(DeleteFileW(path), 76);
}
void start(void) {
    setup();
    make_file(source);
    Q id = first_id;
    H reader = CreateFileW(source, 0x80000000, 7, 0, 3, 128, 0);
    CHECK(reader != INVALID, 77);
    note(rename_handle(reader, 0, L"書類.doc", 0, 10, 0));
    CHECK(CloseHandle(reader), 78);
    H h = CreateFileW(source, ACCESS, 7, 0, 3, 128, 0);
    CHECK(h != INVALID, 79);
    note(rename_handle(h, 0, L"書類.doc", 0, 10, 19));
    note(rename_handle(h, 0, L"書類.doc", 0, 10, 24));
    note(rename_handle(h, 0, L"書類.doc", 0, 10, 0));
    check_path(source, id);
    check_path(dest, id);
    note(identity(h) == id);
    note(rename_handle(h, 0, L"書類.doc", 0, 10, 0));
    make_file(base);
    note(rename_handle(h, 0, L"新規.doc", 0, 10, 0));
    check_path(base, id);
    note(rename_handle(h, 0, L"新規.doc", 1, 10, 0));
    check_path(base, id);
    note(rename_handle(h, 0, full(source, 1), 0, 10, 0));
    check_path(source, id);
    note(rename_handle(h, 0, full(dest, 1), 0, 65, 0));
    check_path(dest, id);
    CHECK(CloseHandle(h), 80);
    clear(source);
    clear(dest);
    clear(base);
    end_scan();
}
