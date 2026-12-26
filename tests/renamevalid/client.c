#include "../ntpath/path.h"
static void change(H h, const W *name, int replace) {
    prepare();
    data.q[0] = replace;
    data.q[1] = 0;
    U n = 0;
    while (name[n]) {
        CHECK(n < 480, 81);
        data.w[10 + n] = name[n];
        n++;
    }
    data.w[10 + n] = 0;
    data.x[4] = 2 * n;
    note(SetFileInformationByHandle(h, 3, &data, 24 + 2 * n));
    note(GetLastError());
}
void start(void) {
    setup();
    const W *original = L"列挙\\記録.txt", *to = L"記録.txt", *last = L"列挙\\子\\保存.txt";
    make_file(original);
    Q id = first_id;
    H h = CreateFileW(original, ACCESS, 7, 0, 3, 128, 0);
    CHECK(h != INVALID, 77);
    change(h, to, 0);
    check_path(to, id);
    check_path(original, id);
    change(h, last, 0);
    check_path(last, id);
    change(h, full(original, 0), 0);
    check_path(original, id);
    make_file(last);
    change(h, full(last, 0), 0);
    check_path(last, id);
    change(h, full(last, 0), 1);
    check_path(last, id);
    CHECK(CloseHandle(h) && DeleteFileW(last), 78);
    end_scan();
}
