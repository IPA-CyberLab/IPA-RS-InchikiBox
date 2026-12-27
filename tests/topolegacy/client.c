// The original, fixed-size records only describe the current group.
#include "../topocpu/api.h"
static Logical group[1025];
void start(void) {
    Processor cpu;
    GetCurrentProcessorNumberEx(&cpu);
    CHECK(cpu.number < 64, 1);
    U bytes = 0;
    OBS(GetLogicalProcessorInformation(0, &bytes));
    CHECK(bytes && bytes <= sizeof(group) - 32 && bytes % 32 == 0, 2);
    U need = bytes;
    group[need / 32].mask = 0x12345678;
    OBS(GetLogicalProcessorInformation(group, &bytes));
    CHECK(bytes == need, 3);
    note(group[need / 32].mask == 0x12345678);
    U seen = 0, covered = 0;
    Word cores = 0;
    for (U i = 0; i < need / 32; ++i) {
        Logical item = group[i];
        CHECK(item.kind <= 3, 4);
        seen |= 1u << item.kind;
        if (item.mask >> cpu.number & 1)
            covered |= 1u << item.kind;
        if (item.kind == 0) {
            CHECK(!(item.mask & cores), 5);
            cores |= item.mask;
        }
        if (item.kind == 2)
            CHECK((item.detail[0] & 255) && (item.detail[0] >> 32), 6);
    }
    U count = 0;
    for (; cores; cores &= cores - 1)
        ++count;
    note(seen == 15);
    note(covered == seen);
    note(count == GetActiveProcessorCount(cpu.group));
    for (U i = 0; i < 3; ++i) {
        bytes = i == 0 ? 1 : i == 1 ? need - 1 : need + 1;
        B *out = (B *)group;
        out[bytes] = 0x51;
        OBS(GetLogicalProcessorInformation(group, &bytes));
        note(bytes == need);
        U at = i == 0 ? 1 : i == 1 ? need - 1 : need + 1;
        note(out[at] == 0x51);
    }
    done();
}
