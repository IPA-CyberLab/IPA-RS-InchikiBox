// A different starting alignment may affect the magnitude of a result.
// All counts extend past the first unequal byte.
#include "../ucrtbytes/strings.h"
void start(void) {
    const D limits[] = {1, 2, 4, 7, 8, 9, 14, 15, 16, 17, 18, 23, 24, 31, 32};
    for (D i = 0; i < COUNT(limits); i++) {
        D n = limits[i];
        compare(0, 1, 0, 'z', 'A', 0, 0, n);
        compare(1, 0, 0, 'z', 'A', 0, 0, n);
        compare(0, 8, 0, 'z', 'A', 0, 0, n);
        compare(7, 7, 0, 'z', 'A', 0, 0, n);
        compare(2, 3, n - 1, 'z', 'A', 0, 0, n);
        compare(1, 0, n - 1, 'z', 'A', 0, 0, n);
    }
    finish();
}
