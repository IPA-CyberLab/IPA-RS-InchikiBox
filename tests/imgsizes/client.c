#include "probe.h"
void start(void) {
    H me = GetCurrentProcess();
    for (U i = 0; i < 2; ++i) {
        U n = COUNT(path), m = COUNT(bytes);
        CHECK(QueryFullProcessImageNameW(me, i, path, &n) &&
                  QueryFullProcessImageNameA(me, i, bytes, &m) && n > 1 && m > 1,
              1);
        test(me, i, 0, 0);
        test(me, i, 1, 1);
        test(me, i, n - 1, m - 1);
        test(me, i, n, m);
    }
    done();
}
