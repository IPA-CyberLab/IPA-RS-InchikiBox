#include "../imgpath/api.h"
static W path[1024];
static char bytes[2048];
static void test(H h, U n, U m) {
    CHECK(n && m && n < COUNT(path) && m < COUNT(bytes), 2);
    path[0] = path[n - 1] = path[n] = bytes[0] = bytes[m - 1] = bytes[m] = 'Q';
    SetLastError(MARK);
    U x = K32GetProcessImageFileNameW(h, path, n);
    note(GetLastError());
    note(!x);
    note(x == n - 1 && x);
    note(path[0] == 'Q');
    note(path[n - 1] == 0);
    note(path[n] == 'Q');
    SetLastError(MARK);
    U y = K32GetProcessImageFileNameA(h, bytes, m);
    note(GetLastError());
    note(!y);
    note(y == m - 1 && y);
    note(bytes[0] == 'Q');
    note(bytes[m - 1] == 0);
    note(bytes[m] == 'Q');
}
void start(void) {
    H me = GetCurrentProcess();
    U n = K32GetProcessImageFileNameW(me, path, COUNT(path));
    U m = K32GetProcessImageFileNameA(me, bytes, COUNT(bytes));
    CHECK(n > 1 && m > 1, 1);
    test(me, 1, 1);
    test(me, n - 1, m - 1);
    test(me, n, m);
    test(me, n + 1, m + 1);
    test(0, 1000, 2000);
    done();
}
