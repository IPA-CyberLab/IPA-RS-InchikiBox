// Native comparisons are test-only. The interpreter uses integer operations
// for every floating-point instruction and has no host math library.
#include "../src/linux.h"
static void number(u64 x) {
    char text[17];
    for (unsigned i = 0; i < 16; i++)
        text[i] = "0123456789abcdef"[(x >> (60 - 4 * i)) & 15];
    text[16] = ' ';
    call(Write, 2, (long)text, sizeof text);
}
static _Noreturn void fail(const char *kind, u64 detail) {
    unsigned n = 0;
    while (kind[n])
        n++;
    call(Write, 2, (long)kind, n);
    number(detail);
    call(Write, 2, (long)"\n", 1);
    quit(254);
}
#include "../src/memory.h"
#include "../src/float.h"
typedef union {
    double real;
    u64 bits;
} F64;
typedef union {
    float real;
    u32 bits;
} F32;
static u64 input[3];
static void verify(unsigned line, unsigned width, u64 got, u64 native) {
    if (got == native)
        return;
    const Format *fmt = format(width);
    if ((got & (fmt->sign - 1)) > fmt->inf && (native & (fmt->sign - 1)) > fmt->inf)
        return; // payload precedence is ISA-specific, checked separately
    for (unsigned i = 0; i < 3; i++)
        number(input[i]);
    number(got);
    number(native);
    fail("mismatch at ", line);
}
#define WIDE(x, y) verify(__LINE__, 8, (x), ((F64){.real = (y)}).bits)
#define SMALL(x, y) verify(__LINE__, 4, (x), ((F32){.real = (y)}).bits)
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            fail("check ", __LINE__);                                                              \
    } while (0)

static int fused;
static void native_features(void) {
#if defined(__x86_64__)
    unsigned a = 1, b, c, d;
    __asm__("cpuid" : "+a"(a), "=b"(b), "=c"(c), "=d"(d));
    if ((c & 0x18001000) == 0x18001000) {
        __asm__("xgetbv" : "=a"(a), "=d"(d) : "c"(0));
        fused = (a & 6) == 6;
    }
#else
    fused = 1;
#endif
}
static void check_values(u64 x, u64 y, u64 z) {
    input[0] = x;
    input[1] = y;
    input[2] = z;
    double a = ((F64){.bits = x}).real, b = ((F64){.bits = y}).real, c = ((F64){.bits = z}).real;
    float u = ((F32){.bits = x}).real, v = ((F32){.bits = y}).real, w = ((F32){.bits = z}).real;
    WIDE(fp_binary(FpAdd, 8, x, y), a + b);
    WIDE(fp_binary(FpSub, 8, x, y), a - b);
    WIDE(fp_binary(FpMul, 8, x, y), a * b);
    WIDE(fp_binary(FpDiv, 8, x, y), a / b);
    SMALL(fp_binary(FpAdd, 4, (u32)x, (u32)y), u + v);
    SMALL(fp_binary(FpSub, 4, (u32)x, (u32)y), u - v);
    SMALL(fp_binary(FpMul, 4, (u32)x, (u32)y), u * v);
    SMALL(fp_binary(FpDiv, 4, (u32)x, (u32)y), u / v);
    WIDE(fp_convert(4, 8, (u32)x), (double)u);
    SMALL(fp_convert(8, 4, x), (float)a);
    WIDE(fp_from_integer(8, 8, 0, x), (double)(long)x);
    SMALL(fp_from_integer(4, 8, 1, x), (float)x);
    if (a >= -0x1p63 && a < 0x1p63)
        CHECK(fp_to_integer(8, 8, 0, x, TowardZero) == (u64)(long)a);
    if (u >= -0x1p31f && u < 0x1p31f)
        CHECK(fp_to_integer(4, 4, 0, (u32)x, TowardZero) == (u32)(int)u);
    double root;
    float root32;
#if defined(__x86_64__)
    __asm__("sqrtsd %1,%0" : "=x"(root) : "x"(a));
    __asm__("sqrtss %1,%0" : "=x"(root32) : "x"(u));
#else
    __asm__("fsqrt %d0,%d1" : "=w"(root) : "w"(a));
    __asm__("fsqrt %s0,%s1" : "=w"(root32) : "w"(u));
#endif
    WIDE(fp_sqrt(8, x), root);
    SMALL(fp_sqrt(4, (u32)x), root32);
    if (fused) {
        double r = a;
        float s = u;
#if defined(__x86_64__)
        __asm__ volatile("vfmadd213sd %2,%1,%0" : "+x"(r) : "x"(b), "x"(c));
        __asm__ volatile("vfmadd213ss %2,%1,%0" : "+x"(s) : "x"(v), "x"(w));
#else
        __asm__("fmadd %d0,%d1,%d2,%d3" : "=w"(r) : "w"(a), "w"(b), "w"(c));
        __asm__("fmadd %s0,%s1,%s2,%s3" : "=w"(s) : "w"(u), "w"(v), "w"(w));
#endif
        WIDE(fp_fused(8, x, y, z), r);
        SMALL(fp_fused(4, (u32)x, (u32)y, (u32)z), s);
    }
}
static u64 next(void) {
    static u64 state = 0x8a9bcb6598af4521ul;
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}
static void boundaries(void) {
    arm = 0;
    set_mxcsr(0x1f80);
    CHECK(fp_binary(FpAdd, 4, 0x3f800000, 0x33800000) == 0x3f800000 && (fpu.mxcsr & FpInexact));
    CHECK(fp_binary(FpAdd, 4, 0x3f800001, 0x33800000) == 0x3f800002);
    set_mxcsr(0x5f80);
    CHECK(fp_binary(FpAdd, 4, 0x3f800000, 1) == 0x3f800001);
    CHECK(fp_binary(FpAdd, 4, 0xbf800000, 0x80000001) == 0xbf800000);
    set_mxcsr(0x3f80);
    CHECK(fp_binary(FpAdd, 8, 0, 1ul << 63) == 1ul << 63);
    CHECK(fp_binary(FpMul, 4, 0x7f7fffff, 0x40000000) == 0x7f7fffff && (fpu.mxcsr & FpOverflow));
    set_mxcsr(0x9fc0);
    CHECK(!fp_binary(FpAdd, 4, 1, 1) && !(fpu.mxcsr & FpDenormal));
    CHECK(!fp_binary(FpMul, 4, 0x00800000, 0x3f000000) && (fpu.mxcsr & FpUnderflow));
    set_mxcsr(0x1f80);
    CHECK(fp_binary(FpDiv, 8, 0, 0) == 0xfff8000000000000ul && (fpu.mxcsr & FpInvalid));
    CHECK(fp_binary(FpDiv, 4, 0x3f800000, 0x80000000) == 0xff800000 && (fpu.mxcsr & FpDivide));
    CHECK(fp_to_integer(4, 4, 0, 0x7fc00000, TowardZero) == 0x80000000);
    CHECK(fp_compare(8, 0, 1ul << 63, 0) == FpEqual);
    CHECK(fp_binary(FpMin, 4, 0x80000000, 0) == 0);
    CHECK(fp_binary(FpMax, 4, 0x7fc00001, 0x3f800000) == 0x3f800000);
    CHECK(fp_integral(4, 0x40200000, NearestEven, 1) == 0x40000000);
    arm = 1;
    set_fpcr(0);
    set_fpsr(0);
    CHECK(fp_integral(4, 0xc0200000, NearestAway, 0) == 0xc0400000);
    CHECK(fp_binary(FpMin, 4, 0, 0x80000000) == 0x80000000);
    CHECK(fp_binary(FpMax, 4, 0x80000000, 0) == 0);
    CHECK(fp_to_integer(4, 4, 0, 0x7f800000, TowardZero) == 0x7fffffff);
    CHECK(!fp_to_integer(4, 4, 1, 0xbf800000, TowardZero));
    CHECK(!fp_to_integer(8, 8, 0, 0x7ff8000000000000ul, TowardZero));
    set_fpsr(0);
    CHECK(fp_binary(FpAdd, 4, 0x7fc00001, 0x7f800004) == 0x7fc00004 && fpu.fpsr == 1);
    set_fpcr(0x03400000);
    CHECK(fp_binary(FpAdd, 4, 0xffc00004, 0x3f800000) == 0x7fc00000);
    CHECK(fp_rounding() == RoundUp && !fp_binary(FpAdd, 4, 1, 0) && (fpu.fpsr & 128));
    set_fpcr(0x00800000);
    CHECK(fp_rounding() == RoundDown);
    set_fpcr(0);
    set_fpsr(0);
}
void boot(void) {
    native_features();
    boundaries();
    const u64 special[] = {0,
                           1,
                           2,
                           3,
                           0x80000000,
                           0x007fffff,
                           0x00800000,
                           0x00800001,
                           0xbf800000,
                           0x3f000000,
                           0x3f800000,
                           0x3f800001,
                           0x7f7fffff,
                           0x7f800000,
                           0x7fc00001,
                           0x7f800001,
                           1ul << 63,
                           ~0ul,
                           0xffffffffffffful,
                           0x10000000000000ul,
                           0x10000000000001ul,
                           0xbff0000000000000ul,
                           0x3ff0000000000000ul,
                           0x3ff0000000000001ul,
                           0x7feffffffffffffful,
                           0x7ff0000000000000ul,
                           0x7ff0000000000001ul,
                           0x7ff8000000000000ul};
    for (arm = 0; arm <= 1; arm++) {
        for (unsigned i = 0; i < sizeof special / sizeof *special; i++)
            for (unsigned j = 0; j < sizeof special / sizeof *special; j++)
                check_values(special[i], special[j],
                             special[(i + j) % (sizeof special / sizeof *special)]);
        for (unsigned i = 0; i < 50000; i++) {
            u64 x = next(), y = next(), z = next();
            check_values(x, y, z);
        }
    }
    quit(0);
}
