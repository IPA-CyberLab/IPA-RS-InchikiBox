#pragma once
// Guest CPU capabilities are independent of the ELF host. Expose only
// selected execution paths. In particular there is no AVX or XSAVE state.
enum { GuestFrequency = 10000000 };
static u64 (*read_guest_ticks)(void);
static u64 cpu_ticks(void) {
    if (!read_guest_ticks)
        fail("guest counter unavailable", pc);
    return read_guest_ticks();
}
// Windows feature indices, shared by the API and the x64 CPUID view.
enum {
    PfCx8 = 2,
    PfSse = 6,
    PfTsc = 8,
    PfPae = 9,
    PfSse2 = 10,
    PfNx = 12,
    PfCx16 = 14,
    PfArmVfp = 18,
    PfNeon = 19,
    PfArmDiv = 24,
    PfArmAtomic64 = 25,
    PfArmFmac = 27,
    PfArmV8 = 29,
    PfRdtscp = 32,
    PfArmLse = 34
};
static unsigned processor_feature(u32 index) {
    switch (index) {
    case PfNx: // Fetch is restricted to executable guest pages on both ISAs.
        return 1;
    case PfCx8:
    case PfSse:
    case PfPae:
    case PfSse2:
    case PfCx16:
        return !arm;
    case PfTsc:
    case PfRdtscp:
        return !arm && read_guest_ticks;
    case PfArmVfp:
    case PfNeon:
    case PfArmDiv:
    case PfArmAtomic64:
    case PfArmFmac:
    case PfArmV8:
    case PfArmLse:
        return arm;
    default:
        return 0;
    }
}
