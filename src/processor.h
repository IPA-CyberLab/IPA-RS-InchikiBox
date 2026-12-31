#pragma once
// Guest CPU capabilities are independent of the ELF host. Expose only
// selected execution paths. In particular there is no AVX or XSAVE state.
enum { GuestFrequency = 10000000, GuestArmLevel = 8, GuestX64Level = 6 };
// Model the guest's advertised geometry. No host cache is queried.
// Win32 uses 2=data, 1=instruction, 0=unified. The number of sets is
// shared with x64 CPUID so that both enumeration interfaces agree.
typedef struct {
    unsigned level, kind, ways, sets;
} ProcessorCache;
enum { GuestLineBytes = 64 };
static const ProcessorCache processor_caches[] = {{1, 2, 8, 64}, {1, 1, 8, 64}, {2, 0, 8, 512}};
enum { GuestCacheCount = sizeof processor_caches / sizeof processor_caches[0] };
static u64 (*read_guest_ticks)(void);
static u64 cpu_ticks(void) {
    if (!read_guest_ticks)
        fail("guest counter unavailable", pc);
    return read_guest_ticks();
}
// Both instruction sets consume the low byte first. There is no automatic
// initial or final complement. ARM selects IEEE CRC-32 or Castagnoli,
// while x64 CRC32 always uses the latter.
static u32 cpu_crc(u32 state, u64 data, unsigned bytes, int castagnoli) {
    u32 polynomial = castagnoli ? 0x82f63b78u : 0xedb88320u;
    for (unsigned i = 0; i < bytes; i++) {
        state ^= (u8)data;
        data >>= 8;
        for (unsigned bit = 0; bit < 8; bit++)
            state = (state >> 1) ^ ((0u - (state & 1)) & polynomial);
    }
    return state;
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
    PfFastFail = 23,
    PfArmDiv = 24,
    PfArmAtomic64 = 25,
    PfArmFmac = 27,
    PfArmV8 = 29,
    PfArmCrc32 = 31,
    PfRdtscp = 32,
    PfArmLse = 34
};
static unsigned processor_feature(u32 index) {
    switch (index) {
    case PfFastFail:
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
    case PfArmCrc32:
    case PfArmLse:
        return arm;
    default:
        return 0;
    }
}
