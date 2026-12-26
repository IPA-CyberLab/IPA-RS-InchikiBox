#include "../handleinfo/api.h"
typedef struct {
    W len, max;
    W *text;
} String;
typedef struct {
    U size;
    H root;
    String *name;
    U flags;
    H security, qos;
} Attr;
static W absolute[320] = L"\\??\\";
static String name;
static Attr attr;
static void open_probe(U access, int native) {
    H h = 0;
    prepare();
    if (native) {
        U status = NtOpenFile(&h, access | 0x100000u, &attr, &io, 7, 0x60);
        CHECK(!status, 94);
    } else
        h = CreateFileW(path, access, 7, 0, 3, 128, 0);
    CHECK(h && h != INVALID, 95);
    note(NtQueryInformationFile(h, &io, &data, 4, 8));
    note(data.x[0]);
    note(NtQueryInformationFile(h, &io, &data, 40, 4));
    note(NtQueryInformationFile(h, &io, &data, 56, 34));
    note(NtQueryInformationFile(h, &io, &data, 8, 35));
    note(GetFileInformationByHandle(h, &data));
    note(GetFileInformationByHandleEx(h, 18, &data, 24));
    Q t = 0;
    note(GetFileTime(h, &t, 0, 0));
    note(NtQueryInformationFile(h, &io, &data, 8, 14));
    CHECK(NtClose(h) == 0, 96);
}
void start(void) {
    begin();
    U n = GetCurrentDirectoryW(260, absolute + 4);
    CHECK(n >= 3 && n < 260, 93);
    n += 4;
    absolute[n++] = '\\';
    for (U i = 0; path[i]; i++)
        absolute[n++] = path[i];
    name.len = n * 2;
    name.max = sizeof absolute;
    name.text = absolute;
    attr.size = sizeof attr;
    attr.name = &name;
    attr.flags = 64;
    open_probe(0, 0);
    open_probe(1, 0);
    open_probe(0x40000000u, 0);
    open_probe(0, 1);
    open_probe(1, 1);
    open_probe(2, 1);
    open_probe(128, 1);
    open_probe(256, 1);
    open_probe(0x40000000u, 1);
    open_probe(0x80000000u, 1);
    finish();
}
