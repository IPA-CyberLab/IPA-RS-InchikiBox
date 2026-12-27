// Follow a processor to its node and back. Invalid indices exercise the
// error path without requiring a particular number of host processors.
#include "../topocpu/api.h"
static Affinity sets[64];
static W groups[66];
void start(void) {
    Processor cpu;
    GetCurrentProcessorNumberEx(&cpu);
    CHECK(!cpu.group && cpu.number < 64, 1);
    W node = 0xffff;
    B old = 255;
    U highest = ~0u;
    OBS(GetNumaHighestNodeNumber(&highest));
    OBS(GetNumaProcessorNode(cpu.number, &old));
    OBS(GetNumaProcessorNodeEx(&cpu, &node));
    note(old == node && node <= highest);
    Word mask = 0;
    Affinity wide;
    OBS(GetNumaNodeProcessorMask(old, &mask));
    note((mask >> cpu.number) & 1);
    OBS(GetNumaNodeProcessorMaskEx(node, &wide));
    note(covers(wide, cpu));
    note(wide.mask == mask);
    W n = 0;
    OBS(GetProcessGroupAffinity((H)-1, &n, groups));
    CHECK(n && n <= 64, 2);
    groups[n] = 0x1111;
    W need = n;
    OBS(GetProcessGroupAffinity((H)-1, &n, groups));
    note(need == n && groups[need] == 0x1111);
    note(groups[0] == cpu.group);
    OBS(GetThreadGroupAffinity((H)-2, &wide));
    note(covers(wide, cpu));
    n = 64;
    OBS(GetProcessGroupAffinity((H)123, &n, groups));
    OBS(GetThreadGroupAffinity((H)123, &wide));
    Processor invalid = {65535, 255, 0};
    node = 123;
    old = 123;
    OBS(GetNumaProcessorNodeEx(&invalid, &node));
    note(node);
    OBS(GetNumaProcessorNode(255, &old));
    note(old);
    mask = 123;
    OBS(GetNumaNodeProcessorMask(255, &mask));
    note(mask == 123);
    wide.mask = 123;
    OBS(GetNumaNodeProcessorMaskEx(65535, &wide));
    note(wide.mask == 123);
    Masks masks =
        (Masks)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetNumaNodeProcessorMask2");
    note(masks != 0);
    if (masks) {
        W count = 0;
        OBS(masks(0, sets, 0, &count));
        CHECK(count && count <= 64, 3);
        W capacity = count;
        OBS(masks(0, sets, capacity, &count));
        note(count == capacity && sets[0].mask != 0);
        OBS(masks(65535, sets, 64, &count));
    }
    done();
}
