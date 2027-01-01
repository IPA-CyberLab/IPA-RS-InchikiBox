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
static void test_fx(void) {
    arm = 0;
    reg[0] = STACK;
    u8 *p = access_at(STACK, 512, W);
    for (unsigned i = 0; i < 512; i++)
        p[i] = 0xa5;
    for (unsigned i = 0; i < 16; i++)
        for (unsigned j = 0; j < 16; j++)
            vectors[i][j] = i * 16 + j;
    set_mxcsr(0xffc1);
    one(0x00ae0f48, 4); // FXSAVE64 (%rax)
    CHECK(load(STACK, 2) == 0x27f && !p[4] && load(STACK + 24, 4) == 0xffc1);
    CHECK(load(STACK + 28, 4) == 0xffff && p[160] == 0 && p[415] == 255);
    for (unsigned i = 464; i < 512; i++)
        CHECK(p[i] == 0xa5);
    encode(p, 2, 0xb7f);
    encode(p + 2, 2, 0x693d); // TOP=5
    p[4] = 0xa4;
    encode(p + 6, 2, 0x32a);
    encode(p + 8, 8, 0x1122334455667788ul);
    encode(p + 16, 8, 0x5577889933441122ul);
    encode(p + 24, 4, 0x3f80);
    encode(p + 28, 4, 0);
    for (unsigned i = 0; i < 8; i++)
        p[32 + i * 16 + 9] = 0x90 + i;
    for (unsigned i = 0; i < 16; i++)
        for (unsigned j = 0; j < 16; j++)
            vectors[i][j] = 0;
    one(0x08ae0f48, 4); // FXRSTOR64 (%rax)
    CHECK(fpu.mxcsr == 0x3f80 && fpu.control == 0xb7f && fpu.status == 0x693d &&
          fpu.occupied == 0xa4);
    CHECK(fpu.opcode == 0x32a && fpu.ip == 0x1122334455667788ul &&
          fpu.data == 0x5577889933441122ul);
    for (unsigned i = 0; i < 8; i++)
        CHECK(fpu.st[(5 + i) & 7][9] == 0x90 + i);
    for (unsigned i = 0; i < 16; i++)
        for (unsigned j = 0; j < 16; j++)
            CHECK(vectors[i][j] == i * 16 + j);
    one(0xe2db, 2); // FNCLEX
    one(0x9b, 1);
    one(0x00ae0f, 3); // FXSAVE uses 32-bit guest offsets
    CHECK(load(STACK + 8, 8) == 0x55667788 && load(STACK + 16, 8) == 0x33441122 &&
          load(STACK + 2, 2) == 0x6900);
    encode(p + 8, 8, ~0ul);
    one(0x08ae0f, 3);
    CHECK(fpu.ip == 0xffffffff && fpu.data == 0x33441122);
    encode(p, 2, 0x27f);
    one(0x28d9, 2); // FLDCW
    CHECK(fpu.control == 0x27f);
    one(0x38dd, 2);
    CHECK(load(STACK, 2) == 0x6900);
    one(0xe0df, 2);
    CHECK(reg[0] == STACK + 0x6900);
    reg[0] = STACK;
    one(0xe3db, 2); // FNINIT leaves MXCSR and physical data intact
    one(0x38d9, 2);
    CHECK(load(STACK, 2) == 0x37f && !fpu.status && !fpu.occupied && !fpu.ip && !fpu.data);
    CHECK(fpu.st[5][9] == 0x90 && fpu.mxcsr == 0x3f80 && vectors[15][15] == 255);
    // Invalid control images cannot change even the fields preceding the error.
    encode(p, 2, 0x27f);
    encode(p + 28, 4, 0xffffffffu);
    encode(p + 24, 4, 0x11f80);
    CHECK(!restore_fx_header(&fpu, p, 1) && fpu.control == 0x37f);
    encode(p + 24, 4, 0x1f00);
    CHECK(!restore_fx_header(&fpu, p, 1) && fpu.mxcsr == 0x3f80);
    encode(p + 24, 4, 0x1f80);
    encode(p, 2, 0x27e);
    CHECK(!restore_fx_header(&fpu, p, 1) && fpu.control == 0x37f);
    CHECK(!valid_x87_control(0x17f) && !valid_x87_control(0x827f));
    handler_count = 1;
    reg[0] = STACK + 8;
    one(0x00ae0f, 3);
    CHECK(pending_trap == GuestAccess && access_parameters[0] == 1 &&
          access_parameters[1] == reg[0]);
    pending_trap = 0;
    reg[0] = exe.va + Page * 2 - 256;
    exe.modes[1] = R | W;
    exe.modes[2] = R;
    p = exe.bytes + Page * 2 - 256;
    for (unsigned i = 0; i < 512; i++)
        p[i] = 0xcc;
    one(0x00ae0f, 3);
    CHECK(pending_trap == GuestAccess && access_parameters[1] == exe.va + Page * 2);
    for (unsigned i = 0; i < 512; i++)
        CHECK(p[i] == 0xcc);
    pending_trap = 0;
    exe.modes[2] = 0;
    one(0x08ae0f48, 4);
    CHECK(pending_trap == GuestAccess && !access_parameters[0] && fpu.control == 0x37f);
    pending_trap = 0;
    exe.modes[2] = R | W;
    one(0x00ae0f, 3);
    CHECK(!pending_trap && p[415] == 255 && p[464] == 0xcc);
    handler_count = 0;
    set_mxcsr(0x1f80);
}
#include "extended.h"
#include "x87class.h"
#include "extmath.h"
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
    static u8 code[Page * 3];
    exe.bytes = code;
    exe.va = 0x10000;
    exe.modes[0] = R | X;
    if (args[0] == 1)
        test_x64();
    test_fx();
    test_extended();
    test_examine();
    test_constants();
    test_arithmetic();
    test_arm();
    quit(0);
}
