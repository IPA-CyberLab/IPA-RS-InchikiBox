// Commit address space privately. Touch four data pages and compare the
// reservation, contents, protection transitions and decommit semantics.
#include "../msipkg/output.h"
typedef struct {
    Q base, allocation;
    D initial, partition;
    Q bytes;
    D state, protect, type, padding;
} Region;
API Q VirtualAlloc(Q, Q, D, D);
API int VirtualFree(Q, Q, D);
API int VirtualProtect(Q, Q, D, D *);
API Q VirtualQuery(Q, Region *, Q);
enum { page = 4096, commit = 0x1000, reserve = 0x2000, decommit = 0x4000, release = 0x8000 };
static void region(Q base, Q offset, Q length, D state, D prot) {
    Region q;
    CHECK(VirtualQuery(base + offset, &q, sizeof q) == sizeof q, 20);
    CHECK(q.base == base + offset && q.allocation == base && q.bytes == length, 21);
    CHECK(q.state == state && q.type == 0x20000 && q.initial == 4, 22);
    if (state == commit)
        CHECK(q.protect == prot, 23);
}
void start(void) {
    const Q span = 32ull << 20;
    Q base = VirtualAlloc(0, span, reserve | commit, 4);
    CHECK(base && !(base & 65535), 1);
    region(base, 0, span, commit, 4);
    volatile Q *first = (volatile Q *)base;
    volatile Q *last = (volatile Q *)(base + span - 8);
    volatile Q *middle = (volatile Q *)(base + span / 2);
    CHECK(!*last && !*middle && !*first && !middle[page / 8], 2);
    *first = 17;
    *last = 31;
    *middle = 61;
    middle[page / 8] = 83;
    D old;
    CHECK(VirtualProtect((Q)middle, 2 * page, 2, &old) && old == 4, 3);
    region(base, 0, span / 2, commit, 4);
    region(base, span / 2, 2 * page, commit, 2);
    CHECK(*middle == 61 && middle[page / 8] == 83, 4);
    CHECK(VirtualFree((Q)middle, page, decommit), 5);
    region(base, span / 2, page, reserve, 0);
    region(base, span / 2 + page, page, commit, 2);
    CHECK(VirtualAlloc((Q)middle, page, commit, 4) == (Q)middle, 6);
    CHECK(!*middle && *first == 17 && *last == 31 && middle[page / 8] == 83, 7);
    CHECK(VirtualProtect((Q)middle + page, page, 4, &old) && old == 2, 8);
    region(base, 0, span, commit, 4);
    CHECK(VirtualFree(base, 0, release), 9);
    append("commit=32MiB pages=4 split=1 joined=1 zero=1");
    finish(0);
}
