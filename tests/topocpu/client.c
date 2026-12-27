// Report structure and affinity relationships only, never the comparison
// computer's actual processor count, masks, cache geometry or vendor.
#include "api.h"
static _Alignas(8) B page[65544];
static void check(U kind, Processor cpu) {
    U bytes = 0;
    OBS(GetLogicalProcessorInformationEx(kind, 0, &bytes));
    CHECK(bytes >= 8 && bytes <= sizeof page - 8, 1);
    U need = bytes;
    page[need] = 0x51;
    SetLastError(MARK);
    int ok = GetLogicalProcessorInformationEx(kind, page, &bytes);
    note(ok != 0);
    note(GetLastError());
    CHECK(ok && bytes == need && page[bytes] == 0x51, 2);
    U count = 0, seen = 0, covered = 0;
    for (U off = 0; off < bytes;) {
        B *p = page + off;
        const Relation *r = (const Relation *)p;
        CHECK(bytes - off >= 8 && r->size >= 8 && r->size <= bytes - off && !(r->size & 7), 3);
        U tag = r->kind;
        CHECK(tag < 8 && (kind == 65535 || kind == tag || (kind == 6 && tag == 1)), 4);
        ++count;
        seen |= 1u << tag;
        if (tag == 4) {
            CHECK(r->size >= 80, 5);
            W n = *(const W *)(p + 10);
            CHECK(n > 0 && n <= *(const W *)(p + 8) && r->size == 32 + 48 * n, 6);
            if (cpu.group < n) {
                B *group = p + 32 + 48 * cpu.group;
                CHECK(group[1] && group[1] <= group[0], 7);
                if (*(Word *)(group + 40) >> cpu.number & 1)
                    covered |= 1u << tag;
            }
        } else {
            U offset = tag == 2 ? 40 : 32;
            CHECK(r->size >= offset + 16 && (r->size - offset) % 16 == 0, 8);
            U n = (r->size - offset) / 16;
            if (tag == 0 || tag == 3 || tag == 5 || tag == 7)
                CHECK(*(const W *)(p + 30) == n, 9);
            if (tag == 2)
                CHECK(p[8] && *(const W *)(p + 10) && *(const U *)(p + 12), 10);
            const Affinity *groups = (const Affinity *)(p + offset);
            for (U i = 0; i < n; ++i)
                if (covers(groups[i], cpu))
                    covered |= 1u << tag;
        }
        off += r->size;
    }
    note(count > 0);
    note(kind != 65535 || ((seen & 29) == 29 && (seen & 66)));
    note((covered & seen) == seen);
    U small = bytes - 1;
    page[small] = 0x53;
    OBS(GetLogicalProcessorInformationEx(kind, page, &small));
    note(small == bytes);
    note(page[bytes - 1] == 0x53);
}
void start(void) {
    Processor cpu;
    GetCurrentProcessorNumberEx(&cpu);
    CHECK(cpu.number < 64 && cpu.group < GetActiveProcessorGroupCount(), 11);
    for (U i = 0; i < 5; ++i)
        check(i, cpu);
    check(6, cpu);
    check(65535, cpu);
    U bytes = 0;
    OBS(GetLogicalProcessorInformationEx(0x3210, 0, &bytes));
    note(bytes == 0);
    done();
}
