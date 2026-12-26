#include "../src/linux.h"
static _Noreturn void fail(const char *s, u64 x) {
    (void)s;
    (void)x;
    quit(254);
}
#include "../src/memory.h"
#include "../src/flags.h"
#include "../src/x64.h"
#include "../src/arm.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(1 + __LINE__ % 253);                                                              \
    } while (0)
static void one(u64 bits, unsigned n) {
    pc = exe.va;
    encode(exe.bytes, n, bits);
    if (arm)
        step_arm();
    else
        step_x64();
    CHECK(pc == exe.va + n);
}
static void test_x64(void) {
    arm = 0;
    encode(exe.bytes + 16, 8, 0x3ff8000000000000ul);
    encode(vectors[2] + 8, 8, ~0ul);
    one(0x0000000815100ff2ul, 8); // MOVSD 8(%rip),%xmm2
    CHECK(decode(vectors[2], 8) == 0x3ff8000000000000ul && !decode(vectors[2] + 8, 8));
    encode(vectors[1] + 8, 8, 0x1234);
    one(0xca100ff2, 4); // MOVSD %xmm2,%xmm1
    CHECK(decode(vectors[1], 8) == 0x3ff8000000000000ul && decode(vectors[1] + 8, 8) == 0x1234);
    one(0xca580ff2, 4); // ADDSD
    CHECK(decode(vectors[1], 8) == 0x4008000000000000ul && decode(vectors[1] + 8, 8) == 0x1234);
    one(0xd15a0ff2, 4); // CVTSD2SS %xmm1,%xmm2
    CHECK(decode(vectors[2], 4) == 0x40400000 && decode(vectors[2] + 4, 4) == 0x3ff80000);
    one(0xc22c0ff3, 4); // CVTTSS2SI %xmm2,%eax
    CHECK(reg[0] == 3);
    reg[0] = STACK;
    encode(access_at(STACK, 4, W), 4, 0x5f80);
    one(0x10ae0f, 3); // LDMXCSR (%rax)
    CHECK(fp_rounding() == RoundUp);
    encode(vectors[1], 4, 0x3f800000);
    encode(vectors[2], 4, 0x33800000);
    one(0xca580ff3, 4); // ADDSS
    CHECK(decode(vectors[1], 4) == 0x3f800001);
    one(0x18ae0f, 3); // STMXCSR (%rax)
    CHECK(load(STACK, 4) == 0x5fa0);
    encode(vectors[1], 4, 0x7fc00000);
    one(0xca2e0f, 3); // UCOMISS qNaN
    CHECK(carry && parity && zero && !negative && !overflow && !(fpu.mxcsr & FpInvalid));
    one(0xca2f0f, 3); // COMISS qNaN
    CHECK(fpu.mxcsr & FpInvalid);
    for (unsigned i = 0; i < 4; i++)
        encode(vectors[2] + i * 4, 4, 1 + i);
    one(0xd25b0f, 3); // CVTDQ2PS with aliasing
    CHECK(decode(vectors[2], 4) == 0x3f800000 && decode(vectors[2] + 12, 4) == 0x40800000);
    one(0xd25a0f, 3); // CVTPS2PD, widening in place
    CHECK(decode(vectors[2], 8) == 0x3ff0000000000000ul &&
          decode(vectors[2] + 8, 8) == 0x4000000000000000ul);
    one(0x00d2c20f66ul, 5); // CMPEQPD
    CHECK(decode(vectors[2], 8) == ~0ul && decode(vectors[2] + 8, 8) == ~0ul);
    set_mxcsr(0x1f80);
}
static void test_arm(void) {
    arm = 1;
    reg[0] = 0xabcd0000fffffff9ul;
    encode(vectors[4] + 8, 8, ~0ul);
    one(0x1e620004, 4); // SCVTF D4,W0
    CHECK(decode(vectors[4], 8) == 0xc01c000000000000ul && !decode(vectors[4] + 8, 8));
    one(0x9e660080, 4); // FMOV X0,D4
    CHECK(reg[0] == 0xc01c000000000000ul);
    encode(vectors[1], 8, reg[0]);
    encode(vectors[0], 8, 0x4000000000000000ul);
    one(0x1e601822, 4); // FDIV D2,D1,D0
    CHECK(decode(vectors[2], 8) == 0xc00c000000000000ul);
    one(0x1e780044, 4); // FCVTZS W4,D2
    CHECK(reg[4] == 0xfffffffdu);
    one(0x1e6f1000, 4); // FMOV D0, #1.5
    CHECK(decode(vectors[0], 8) == 0x3ff8000000000000ul);
    one(0x1f408000, 4); // FMSUB D0,D0,D0,D0
    CHECK(decode(vectors[0], 8) == 0xbfe8000000000000ul);
    reg[0] = 1u << 22;
    one(0xd51b4400, 4); // MSR FPCR,X0
    one(0xd53b4401, 4); // MRS X1,FPCR
    CHECK(reg[1] == reg[0] && fp_rounding() == RoundUp);
    one(0x1e27c000, 4); // FRINTI S0,S0
    one(0xd51b443f, 4); // MSR FPSR,XZR
    CHECK(fpu.fpsr == 0);
    one(0x1e201800, 4); // FDIV S0,S0,S0
    one(0xd53b4420, 4); // MRS X0,FPSR
    CHECK(reg[0] == 1 && decode(vectors[0], 4) == 0x7fc00000);
    one(0x1e202008, 4); // FCMP S0,#0
    CHECK(carry && overflow && !negative && !zero);
    set_fpcr(0);
    set_fpsr(0);
    for (unsigned i = 0; i < 4; i++) {
        encode(vectors[0] + i * 4, 4, 0x3f800000);
        encode(vectors[1] + i * 4, 4, 0x3f800000 + (i << 23));
    }
    one(0x4e21d400, 4); // FADD V0.4S,V0.4S,V1.4S
    CHECK(decode(vectors[0], 4) == 0x40000000 && decode(vectors[0] + 12, 4) == 0x41100000);
    one(0x4e20d400, 4); // FADD V0.4S,V0.4S,V0.4S (was a negative probe)
    CHECK(decode(vectors[0], 4) == 0x40800000 && decode(vectors[0] + 12, 4) == 0x41900000);
    one(0x4ea1b800, 4); // FCVTZS V0.4S,V0.4S
    CHECK(decode(vectors[0], 4) == 4 && decode(vectors[0] + 12, 4) == 18);
    one(0x6f03f700, 4); // FMOV V0.2D,#1.5
    CHECK(decode(vectors[0], 8) == 0x3ff8000000000000ul &&
          decode(vectors[0] + 8, 8) == 0x3ff8000000000000ul);
    one(0x0e616800, 4); // FCVTN V0.2S, V0.2D
    CHECK(decode(vectors[0], 8) == 0x3fc000003fc00000ul && !decode(vectors[0] + 8, 8));
    one(0x2e20d400, 4); // FADDP V0.2S,V0.2S,V0.2S
    CHECK(decode(vectors[0], 8) == 0x4040000040400000ul && !decode(vectors[0] + 8, 8));
    one(0x0e617800, 4); // FCVTL V0.2D,V0.2S
    CHECK(decode(vectors[0], 8) == 0x4008000000000000ul &&
          decode(vectors[0] + 8, 8) == 0x4008000000000000ul);
    one(0x4e60cc00, 4); // FMLA V0.2D,V0.2D,V0.2D
    CHECK(decode(vectors[0], 8) == 0x4028000000000000ul &&
          decode(vectors[0] + 8, 8) == 0x4028000000000000ul);
}
void boot(long *args) {
    static u8 code[Page];
    exe.bytes = code;
    exe.va = 0x10000;
    exe.modes[0] = R | X;
    if (args[0] == 1)
        test_x64();
    test_arm();
    quit(0);
}
