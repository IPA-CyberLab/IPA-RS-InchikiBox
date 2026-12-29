// Separate the first physical 64 KiB from the second, then use an
// unaligned CPU transfer across the guest boundary in both directions.
#include "../msipkg/output.h"
API Q VirtualAlloc(Q, Q, D, D);
API int VirtualFree(Q, Q, D);
API int VirtualProtect(Q, Q, D, D *);
extern void move_pair(Q to, Q from);
enum { page = 4096, block = 65536 };
void start(void) {
    Q base = VirtualAlloc(0, 8 * block * 8, 0x3000, 4);
    CHECK(base && !(base & (block - 1)), 1);
    volatile B *p = (volatile B *)base;
    for (D i = 0; i < 64; ++i)
        p[i * page] = 1 + i;
    for (D i = 0; i < 16; ++i)
        p[block - 7 + i] = 17 + i;
    Q first = base + block - 7, second = base + 3 * block - 5;
    p[3 * block - 6] = 88;
    p[3 * block + 11] = 99;
    D old;
    CHECK(VirtualProtect(base + block, page, 2, &old) && old == 4, 2);
    move_pair(second, first);
    CHECK(p[3 * block - 6] == 88 && p[3 * block + 11] == 99, 3);
    CHECK(VirtualProtect(base + block, page, 4, &old) && old == 2, 4);
    for (D i = 0; i < 16; ++i) {
        CHECK(p[3 * block - 5 + i] == 17 + i, 5);
        p[3 * block - 5 + i] = i + 77;
    }
    move_pair(first, second);
    for (D i = 0; i < 16; ++i)
        CHECK(p[block - 7 + i] == i + 77, 6);
    CHECK(VirtualFree(base, 0, 0x8000), 7);
    append("split=16");
    finish(0);
}
