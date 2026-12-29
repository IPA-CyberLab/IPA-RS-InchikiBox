// Reserve address space above 4 GiB. Commit at most five 4 KiB pages.
// No forced address, executable mapping or allocation outside this process.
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
static void check_pages(Q address, Q start, Q length, D state, D prot) {
    Region q;
    CHECK(VirtualQuery(address, &q, sizeof q) == sizeof q, 20);
    CHECK(q.base == address && q.allocation == start && q.bytes == length, 21);
    CHECK(q.state == state && q.type == 0x20000 && q.initial == 1, 22);
    if (state == commit)
        CHECK(q.protect == prot, 23);
}
void start(void) {
    const Q span = 8ull << 30;
    Q a = VirtualAlloc(0, span, reserve, 1);
    Q b = VirtualAlloc(0, span, reserve, 1);
    CHECK(a && b && !(a & 65535) && !(b & 65535), 1);
    check_pages(a, a, span, reserve, 0);
    Q last = a + span - page;
    CHECK(VirtualAlloc(last, page, commit, 4) == last, 2);
    *(volatile Q *)last = 77;
    CHECK(VirtualAlloc(b, page, commit, 4) == b, 3);
    *(volatile Q *)b = 99;
    Q p = a + (5ull << 30);
    CHECK(VirtualAlloc(p + page, page, commit, 4) == p + page, 4);
    *(volatile Q *)(p + page) = 42;
    CHECK(VirtualAlloc(p + 7, 2 * page, commit, 4) == p, 5);
    check_pages(a, a, p - a, reserve, 0);
    check_pages(p, a, 3 * page, commit, 4);
    CHECK(!*(volatile Q *)p && *(volatile Q *)(p + page) == 42, 6);
    D old = 0;
    CHECK(VirtualProtect(p + page, page, 2, &old) && old == 4, 7);
    check_pages(p + page, a, page, commit, 2);
    CHECK(VirtualFree(p + page, page, decommit), 8);
    check_pages(p + page, a, page, reserve, 0);
    CHECK(VirtualAlloc(p + page, page, commit, 4) == p + page, 9);
    CHECK(!*(volatile Q *)(p + page) && *(volatile Q *)last == 77, 10);
    CHECK(VirtualFree(a, 0, release) && *(volatile Q *)b == 99, 11);
    CHECK(VirtualFree(b, 0, release), 12);
    append("regions=2 pages=5 preserved=1 zero=1");
    finish(0);
}
