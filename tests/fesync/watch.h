#include "../fdadd/api.h"
enum { Create, Rename, Child };
static U action;
static U writer(H unused) {
    (void)unused;
    SleepEx(110, 0);
    if (action == Child)
        nest();
    else if (action == Rename)
        move(OLD, B);
    else
        add(OLD);
    return 36;
}
static void run_blocking(U kind, U length) {
    action = kind;
    CHECK(CreateDirectoryW(ROOT, 0), 80);
    if (kind == Rename)
        add(OLD);
    file = CreateFileW(ROOT, 1, 7, 0, 3, 0x02000000u, 0);
    CHECK(file != (H)~0ull, 81);
    H child = CreateThread(0, 0, writer, 0, 0, 0);
    CHECK(child, 82);
    U n = 0x1234;
    SetLastError(0x1111);
    int ok = ReadDirectoryChangesW(file, bytes, length, 0, kind == Child ? Dirs : Files, &n, 0, 0);
    note(ok);
    note(GetLastError());
    note(n);
    if (ok)
        records(bytes, n);
    joined(child);
    drop(child);
    if (kind == Child)
        tidy();
    else if (kind == Rename)
        erase(B);
    else
        erase(OLD);
    close_watch();
}
