// Rotate the two starts independently. Every suffix is initialized,
// including a terminator after both available comparison bytes.
#include "../ucrtbytes/strings.h"
void start(void) {
    for (D left = 0; left < 15; left++) {
        D right = (left + 3) % 8;
        D skip = (-left) & 7;
        compare(left, right, 0, 'A', 'C', 0x80, 0x01, 15);
        compare(left, right, 0, 'A', 'C', 0x80, 0x01, 16);
        compare(left, right, skip ? skip - 1 : 0, 'A', 'C', 0x80, 0x01, 17);
        compare(left, right, skip, 'A', 'C', 0x80, 0x01, 16);
        compare(left, right, skip + 1, 'A', 'C', 0x80, 0x01, 16);
        compare(left, right, skip + 8, 'A', 'C', 0x80, 0x01, 16);
    }
    finish();
}
