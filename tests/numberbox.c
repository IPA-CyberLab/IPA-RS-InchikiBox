// Exercise WinRT numeric conversions independently of the PE and COM layers.
// The oracle uses signed 128-bit arithmetic, not the worker's magnitude tests.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/encoding.h"
static _Noreturn void fail(const char *reason, u64 value) {
    (void)reason;
    (void)value;
    quit(254);
}
static int arm;
#include "../src/float.h"
#include "../src/winnumber.h"
#define CHECK(c)                                                                                   \
    do {                                                                                           \
        if (!(c))                                                                                  \
            quit(__LINE__ % 253 + 1);                                                              \
    } while (0)
static void integer(unsigned from, u64 bits) {
    const unsigned width[] = {0, 1, 2, 2, 4, 4, 8, 8};
    const unsigned signed_type[] = {0, 0, 1, 0, 1, 0, 1, 0};
    u8 input[8];
    encode(input, width[from], bits);
    __int128 modulus = (__int128)1 << (width[from] * 8);
    __int128 n = bits & (modulus - 1);
    if (signed_type[from] && n >= modulus / 2)
        n -= modulus;
    for (unsigned to = 1; to <= 7; ++to) {
        __int128 limit = (__int128)1 << (width[to] * 8 - signed_type[to]);
        int valid = n >= (signed_type[to] ? -limit : 0) && n < limit;
        u8 dst[10];
        memset(dst, 0x6d, sizeof dst);
        u32 hr = pv_number(from, to, input, dst + 1);
        CHECK(hr == (valid ? 0 : PvOverflow));
        CHECK(dst[0] == 0x6d);
        for (unsigned i = 0; i < 9; ++i)
            CHECK(dst[i + 1] == (valid && i < width[to] ? (u8)((u64)n >> (8 * i)) : 0x6d));
    }
}
static void conversion(unsigned from, unsigned to, u64 raw, u64 result, u32 hr) {
    u8 in[8], out[8] = {0};
    encode(in, pv_width[from], raw);
    FloatState saved = fpu;
    CHECK(pv_number(from, to, in, out) == hr);
    CHECK(decode(out, 8) == result);
    CHECK(saved.mxcsr == fpu.mxcsr && saved.fpcr == fpu.fpcr && saved.fpsr == fpu.fpsr);
}
static void real(unsigned from, unsigned to, u64 raw, u64 result) {
    conversion(from, to, raw, result, 0);
}
static void overflow(unsigned from, unsigned to, u64 raw) {
    conversion(from, to, raw, 0, PvOverflow);
}
void boot(long *a) {
    (void)a;
    for (unsigned k = 1; k <= 7; k++) {
        if (k <= 3) {
            for (unsigned j = 0; j < (k == 1 ? 256u : 65536u); j++)
                integer(k, j);
        } else {
            for (unsigned j = 0; j < 64; j++) {
                u64 b = 1ul << j;
                for (int delta = -1; delta <= 1; delta++) {
                    integer(k, b + delta);
                    integer(k, -b + delta);
                }
            }
        }
    }
    for (arm = 0; arm < 2; arm++) {
        fpu = (FloatState){.mxcsr = 0xffc1, .fpcr = 0x01c00000, .fpsr = 7};
        real(PvI32, PvSingle, 0xffffcfc7, 3326141440u);
        real(PvI32, PvDouble, 0xffffcfc7, 3234339968ul << 32);
        real(PvDouble, PvI32, 3234339968ul << 32, 0xffffcfc7);
        u64 sign = 1ul << 63, high = 0x43e0000000000000ul, top = 0x43f0000000000000ul;
        if (arm) {
            real(PvI64, PvDouble, sign - 1, high);
            real(PvU64, PvDouble, ~0ul, top);
            real(PvDouble, PvU64, top, ~0ul);
        } else {
            overflow(PvI64, PvDouble, sign - 1);
            overflow(PvU64, PvDouble, ~0ul);
            overflow(PvDouble, PvU64, top);
        }
        overflow(PvI64, PvDouble, sign - 2);
        overflow(PvU64, PvDouble, ~1ul);
        overflow(PvDouble, PvU64, top + 1);
        real(PvDouble, PvU64, top - 1, -2048ul);
        real(PvDouble, PvI64, high | sign, sign);
        overflow(PvDouble, PvI64, (high | sign) + 1);
        real(PvU64, PvDouble, 1ul << 53, 0x4340000000000000ul);
        overflow(PvU64, PvDouble, (1ul << 53) + 1);
        real(PvU64, PvDouble, (1ul << 53) + 2, 0x4340000000000001ul);
        real(PvU32, PvSingle, 1u << 24, 0x4b800000u);
        overflow(PvU32, PvSingle, (1u << 24) + 1);
        overflow(PvDouble, PvI32, 0x3fe0000000000000ul);
        overflow(PvSingle, PvI16, 0xc0300000u);
        real(PvDouble, PvSingle, 0x7ff0000000000000ul, 0x7f800000u);
        overflow(PvDouble, PvSingle, 0x7ff8000000000032ul);
        overflow(PvDouble, PvSingle, 0x3ff0000000000001ul);
        overflow(PvDouble, PvSingle, 1);
        real(PvDouble, PvDouble, 0x7ff8000000000032ul, 0x7ff8000000000032ul);
        real(PvI64, PvSingle, 1ul << 63, 0xdf000000);
        real(PvSingle, PvDouble, 0x80000000, 1ul << 63);
        real(PvDouble, PvSingle, 0x3fe0000000000000ul, 0x3f000000);
        u8 dummy = 0x51;
        CHECK(pv_number(PvString, PvByte, &dummy, &dummy) == PvMismatch && dummy == 0x51);
    }
    quit(0);
}
