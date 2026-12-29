// Touch every private page in a much larger reservation, then discard
// and re-commit in reverse order. Includes a one-page-over-budget case.
#include "../msipkg/output.h"
API Q VirtualAlloc(Q, Q, D, D);
API int VirtualFree(Q, Q, D);
enum { page = 4096, commit = 0x1000, reserve = 0x2000, decommit = 0x4000, release = 0x8000 };
void start(void) {
    D pages = private_profile() ? 1025 : 1024;
    Q base = VirtualAlloc(0, 32u << 20, reserve | commit, 4);
    CHECK(base && !(base & 65535), 1);
    for (D i = 0; i < pages; ++i) {
        volatile D *p = (volatile D *)(base + i * page);
        CHECK(*p == 0, 2);
        *p = i + 1;
    }
    for (D i = pages; i; --i)
        CHECK(*(volatile D *)(base + (i - 1) * page) == i, 3);
    CHECK(VirtualFree(base, pages * page, decommit), 4);
    CHECK(VirtualAlloc(base, pages * page, commit, 4) == base, 5);
    for (D i = pages; i; --i)
        CHECK(!*(volatile D *)(base + (i - 1) * page), 6);
    CHECK(VirtualFree(base, 0, release), 7);
    append("pages=");
    number(pages);
    finish(0);
}
