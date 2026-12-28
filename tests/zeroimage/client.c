// A deliberately large zero-filled section, with a read-only section
// after it and relocations pointing into both. The runtime must not
// commit 40 MiB just to read or update a few disjoint offsets.
#include "../msipkg/output.h"
API Q VirtualQuery(const void *, void *, Q);
API Q GetModuleHandleW(const W *);
enum { Limit = 40 * 1024 * 1024 };
static volatile B data[Limit];
#pragma section(".zprobe", read)
__declspec(allocate(".zprobe")) static const volatile D tail = 0xe7f51a6d;
static volatile B *volatile interior = data + 19 * 1024 * 1024 + 37;
static const volatile D *volatile later = &tail;
static const D offsets[] = {0, 224451, 0x7fffff, 0x800000, 28567001, Limit - 1};
static void query(Q p, D protection) {
    Q q[6];
    CHECK(VirtualQuery((void *)p, q, sizeof q) == sizeof q, 18);
    CHECK(q[1] == GetModuleHandleW(0) && q[0] <= p && p - q[0] < q[3], 19);
    CHECK((D)q[4] == 0x1000 && (q[4] >> 32) == protection && (D)q[5] == 0x1000000, 20);
}
void start(void) {
    CHECK((Q)&tail > (Q)&data[Limit - 1] && later == &tail && *later == 0xe7f51a6d, 11);
    CHECK(interior == data + 19 * 1024 * 1024 + 37 && !*interior, 12);
    query((Q)interior, 4);
    query((Q)later, 2);
    if (private_profile()) {
        for (D i = 0; i < Limit; i += 65536)
            data[i] = 0x71;
        ExitProcess(30);
    }
    *interior = 9;
    D sum = 0;
    for (D i = 0; i < 6; i++) {
        CHECK(!data[offsets[i]], 13);
        data[offsets[i]] = i + 1;
    }
    for (D i = 0; i < 6; i++) {
        CHECK(data[offsets[i]] == i + 1, 14);
        sum += data[offsets[i]];
    }
    CHECK(*interior == 9 && *later == 0xe7f51a6d, 15);
    append("bytes=");
    number(sizeof data);
    append(" sum=");
    number(sum + *interior);
    finish(0);
}
