// Compare just before, at and after an aligned boundary, with a
// nonidentical suffix that does not affect the required ordering.
#include "../ucrtbytes/strings.h"
void start(void) {
    const D prefixes[] = {0, 1, 4, 5, 6, 7, 8, 9, 14, 15, 16, 22, 23, 30, 31, 32, 63, 64};
    for (D i = 0; i < COUNT(prefixes); i++) {
        D p = prefixes[i];
        compare(0, 0, p, 'D', 'E', 0x80, 1, p + 1);
        compare(0, 0, p, 'D', 'E', 0x80, 1, p + 2);
        compare(0, 0, p, 'D', 'E', 0x80, 1, 80);
        compare(3, 3, p, 'D', 'E', 0x80, 1, 80);
        compare(0, 2, p, 'D', 'E', 0x80, 1, 80);
    }
    finish();
}
