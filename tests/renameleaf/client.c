#include "../ntpath/path.h"
static const W *src = L"列挙\\移動A.txt";
static void change(H h, H root, const W *text, int extra, int win) {
    prepare();
    data.q[0] = 0;
    data.q[1] = (Q)root;
    U n = 0;
    while (text[n]) {
        CHECK(n < 480, 81);
        data.w[10 + n] = text[n];
        n++;
    }
    data.x[4] = 2 * n;
    data.w[10 + n] = extra ? '!' : 0;
    data.w[11 + n] = 0;
    if (win) {
        note(SetFileInformationByHandle(h, 3, &data, 24 + 2 * n));
        note(GetLastError());
    } else {
        note(NtSetInformationFile(h, &io, &data, 24 + 2 * n, 10));
        note(io.status);
    }
    prepare();
    CHECK(!NtQueryInformationFile(h, &io, &data, sizeof data, 9), 82);
    W *s = data.w + 2;
    U end = data.x[0] / 2, first = end;
    CHECK(end > 0 && end < 509, 83);
    while (first && s[first - 1] != '\\')
        first--;
    note(end - first);
    note(s[first]);
    note(s[end - 1]);
    note(first >= 3 && s[first - 2] == 0x6319 && s[first - 3] == 0x5217);
}
void start(void) {
    setup();
    make_file(src);
    H h = CreateFileW(src, ACCESS, 7, 0, 3, 128, 0);
    CHECK(h != INVALID, 77);
    change(h, 0, L"移動B.txt", 0, 1);
    change(h, 0, L"移動C.txt", 1, 1);
    change(h, 0, L"列挙\\移動D.txt", 0, 1);
    change(h, directory, L"移動E.txt", 0, 1);
    change(h, 0, L"移動F.txt", 1, 0);
    change(h, 0, full(L"列挙\\移動G.txt", 0), 1, 1);
    change(h, 0, full(src, 1), 0, 0);
    CHECK(CloseHandle(h) && DeleteFileW(src), 78);
    end_scan();
}
