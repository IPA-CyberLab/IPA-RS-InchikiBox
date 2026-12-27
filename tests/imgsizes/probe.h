#include "../imgpath/api.h"
static W path[1024];
static char bytes[2048];
static void test(H h, U flags, U n, U m) {
    CHECK(n < COUNT(path) && m < COUNT(bytes), 4);
    path[0] = path[n] = bytes[0] = bytes[m] = 'Q';
    U x = n, y = m;
    OBS(!!QueryFullProcessImageNameW(h, flags, path, &x));
    note(x == n);
    note(path[0] == 'Q');
    note(path[n] == 'Q');
    OBS(!!QueryFullProcessImageNameA(h, flags, bytes, &y));
    note(y == m);
    note(bytes[0] == 'Q');
    note(bytes[m] == 'Q');
}
