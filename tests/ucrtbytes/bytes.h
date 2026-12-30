// Prefix bits of the first differing byte, sign, count, and alignment.
#include "strings.h"
void start(void) {
    const Byte pairs[][2] = {
        {1, 2},   {2, 3},     {65, 67}, {65, 69}, {65, 73}, {65, 81}, {65, 97}, {65, 129},
        {1, 255}, {254, 255}, {0, 1},   {0, 3},   {4, 0},   {255, 0}, {10, 10},
    };
    for (D i = 0; i < COUNT(pairs); i++) {
        D x = pairs[i][0], y = pairs[i][1];
        compare(0, 0, 0, x, y, 0, 0, 1);
        compare(0, 0, 0, y, x, 0, 0, 32);
        compare(0, 0, 0, x, y, 255, 1, 1);
        compare(0, 0, 0, x, y, 255, 1, 32);
        compare(1, 1, 6, x, y, 1, 255, 32);
        compare(0, 1, 8, x, y, 1, 255, 32);
    }
    finish();
}
