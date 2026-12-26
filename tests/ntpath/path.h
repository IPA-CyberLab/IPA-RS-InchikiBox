#include "../ntscan/directory.h"
API U NtQueryAttributesFile(Attr *, void *);
API U NtQueryFullAttributesFile(Attr *, void *);
API U NtDeleteFile(Attr *);
static W absolute[320] = L"\\??\\";
static const W *full(const W *suffix, int native) {
    U n = GetCurrentDirectoryW(260, absolute + 4);
    CHECK(n >= 3 && n < 260, 70);
    n += 4;
    absolute[n++] = '\\';
    while (*suffix) {
        CHECK(n + 1 < 320, 71);
        absolute[n++] = *suffix++;
    }
    absolute[n] = 0;
    return native ? absolute : absolute + 4;
}
static Attr attr;
static String name;
static Attr *target(H parent, const W *value) {
    U len = 0;
    while (value[len])
        len++;
    name = (String){2 * len, 2 * len, value};
    attr = (Attr){48, parent, &name, 64, 0, 0};
    return &attr;
}
static U rename_handle(H h, H dir, const W *name, U replace, U type, U limit) {
    prepare();
    data.q[0] = replace;
    data.q[1] = (Q)dir;
    U n = 0;
    while (name[n]) {
        CHECK(n < 490, 72);
        data.w[10 + n] = name[n];
        n++;
    }
    data.x[4] = 2 * n;
    if (!limit)
        limit = 24 + 2 * n;
    if (type == 3) {
        U ok = SetFileInformationByHandle(h, 3, &data, limit);
        note(ok);
        note(GetLastError());
        return ok;
    }
    U status = NtSetInformationFile(h, &io, &data, limit, type);
    note(status);
    note(io.status);
    note((U)io.information);
    return !status;
}
static Q identity(H h) {
    CHECK(!NtQueryInformationFile(h, &io, &data, 8, 6), 73);
    return data.q[0];
}
static void check_path(const W *name, Q id) {
    prepare();
    note(GetFileAttributesW(name));
    note(GetLastError());
    H h = CreateFileW(name, 0, 7, 0, 3, 128, 0);
    note(h != INVALID);
    if (h != INVALID) {
        note(identity(h) == id);
        CHECK(CloseHandle(h), 74);
    }
}
