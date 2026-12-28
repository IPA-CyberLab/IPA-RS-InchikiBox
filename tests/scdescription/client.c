// Run only with InchikiBox's scoped service manager and our test image.
#include "../services/winsvc.h"
API H CreateServiceW(H, const W *, const W *, D, D, D, D, const W *, const W *, D *, const W *,
                     const W *, const W *);
API int QueryServiceConfig2W(H, D, void *, D, D *);
API int ChangeServiceConfig2W(H, D, const void *);
API W *GetCommandLineW(void);
static const W desc[] = L"日本語 サービスの説明";
static int equal(const W *a, const W *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static int mode(const W *tag) {
    for (const W *p = GetCommandLineW(); *p; p++)
        if (*p == ' ' && equal(p + 1, tag))
            return 1;
    return 0;
}
static union {
    W *text;
    unsigned char bytes[256];
} data;
static void check(H h, int filled) {
    D need = 0, len = 8 + (filled ? sizeof desc : 0);
    CHECK(!QueryServiceConfig2W(h, 1, 0, 0, &need) && GetLastError() == 122 && need == len, 10);
    data.text = (void *)42;
    CHECK(!QueryServiceConfig2W(h, 1, &data, len - 1, &need) && GetLastError() == 122 &&
              data.text == (void *)42 && need == len,
          11);
    data.bytes[len] = 37;
    CHECK(QueryServiceConfig2W(h, 1, &data, len, &need) && data.bytes[len] == 37, 12);
    CHECK(filled ? (data.text == (W *)(data.bytes + 8) && equal(data.text, desc)) : data.text == 0,
          13);
}
static int change(H h, const W *text) {
    return ChangeServiceConfig2W(h, 1, &text);
}
void start(void) {
    int add = mode(L"add"), clear = mode(L"clear"), empty = mode(L"empty");
    H m = OpenSCManagerW(0, 0, add ? 3 : 1);
    CHECK(m, 19);
    H writer = 0;
    if (add) {
        writer =
            CreateServiceW(m, NAME, L"試験", 3, 16, 3, 1, L"C:\\Inchiki\\job.exe", 0, 0, 0, 0, 0);
        CHECK(writer, 20);
        check(writer, 0);
        CHECK(change(writer, desc), 21);
        CHECK(change(writer, 0), 22);
        CHECK(!change(writer, L"broken\nline") && GetLastError() == 87, 23);
        CHECK(!ChangeServiceConfig2W(writer, 2, &data) && GetLastError() == 50, 24);
    } else if (clear) {
        writer = OpenServiceW(m, NAME, 2);
        CHECK(writer, 25);
        D n;
        CHECK(!QueryServiceConfig2W(writer, 1, &data, sizeof data, &n) && GetLastError() == 5, 26);
    } else {
        CHECK(!OpenServiceW(m, NAME, 2) && GetLastError() == 5, 27);
    }
    H read = OpenServiceW(m, NAME, 1);
    CHECK(read, 28);
    CHECK(!change(read, L"denied") && GetLastError() == 5, 29);
    check(read, !empty);
    if (clear) {
        CHECK(change(writer, L""), 30);
        check(read, 0);
    }
    if (writer)
        CHECK(CloseServiceHandle(writer), 31);
    CHECK(CloseServiceHandle(read) && CloseServiceHandle(m), 32);
    ExitProcess(0);
}
