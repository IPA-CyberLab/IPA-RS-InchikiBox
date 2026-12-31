// Packed integer instructions emitted for tests/pixelmix. Exercise the CPU
// decoders directly, without relying on the image or import tables.
#include "../src/linux.h"
#include "../src/bytes.h"
static u64 rejected = ~0ul;
static _Noreturn void fail(const char *s, u64 value) {
    if (value == rejected && rejected != ~0ul)
        quit(0);
    (void)s;
    quit(254);
}
#include "../src/memory.h"
#include "../src/flags.h"
#include "../src/x64.h"
#include "../src/arm.h"

#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            quit(__LINE__ % 253 + 1);                                                              \
        }                                                                                          \
    } while (0)
static void instruction(u64 code, unsigned length) {
    pc = exe.va;
    encode(exe.bytes, length, code);
    if (arm)
        step_arm();
    else
        step_x64();
    CHECK(!pending_trap && pc == exe.va + length);
}
static void a64(u32 value) {
    arm = 1;
    instruction(value, 4);
}
static void amd(u64 value, unsigned len) {
    arm = 0;
    instruction(value, len);
}
#include "lanes/unit.h"
#include "lanewidth/unit.h"
#include "lanemove/unit.h"
#include "laneround/unit.h"
#include "laneselect/unit.h"
#include "lanemath/unit.h"
#include "lanecrc/unit.h"
#include "lanestring/unit.h"
static void bit_selection(void) {
    // 14000114c in nchitmain/aarch64.exe: BSL v1.8b,v2.8b,v3.8b.
    encode(vectors[1], 8, 0x00000000fffffffful);
    encode(vectors[1] + 8, 8, ~0ul);
    encode(vectors[2], 8, 0x1020304050607080ul);
    encode(vectors[3], 8, 0x0123456789abcdeful);
    a64(0x2e631c41);
    CHECK(decode(vectors[1], 8) == 0x0123456750607080ul && !decode(vectors[1] + 8, 8));
    const u32 enc[] = {0x2e601c00, 0x2ea01c00, 0x2ee01c00, 0x0ee01c00};
    // Check each bit independently, including every equality between
    // the three register numbers. Distinct bytes rule out lane mixing.
    for (unsigned q = 0; q < 2; q++)
        for (unsigned op = 0; op < 4; op++)
            for (unsigned n = 1; n <= 2; n++)
                for (unsigned m = 1; m <= 3; m++)
                    for (unsigned seed = 0; seed < 256; seed++) {
                        u8 before[4][16] = {0};
                        for (unsigned k = 1; k <= 3; k++)
                            for (unsigned i = 0; i < 16; i++)
                                vectors[k][i] = before[k][i] =
                                    (seed * (2 * k + 1)) ^ (i * 29 + k * 83);
                        set_arm_nzcv(seed << 28);
                        fpu.fpsr = 0x8000001;
                        a64(enc[op] | (q << 30) | (m << 16) | (n << 5) | 1);
                        CHECK(arm_nzcv() == (seed << 28) && fpu.fpsr == 0x8000001);
                        for (unsigned i = 0; i < 16; i++) {
                            unsigned wanted = 0;
                            if (q || i < 8)
                                for (unsigned b = 1; b <= 128; b *= 2) {
                                    unsigned a = before[1][i] & b, x = before[n][i] & b,
                                             y = before[m][i] & b;
                                    wanted |= op == 0   ? (a ? x : y)
                                              : op == 1 ? (y ? x : a)
                                              : op == 2 ? (y ? a : x)
                                                        : (x || !y ? b : 0);
                                }
                            CHECK(vectors[1][i] == wanted && vectors[2][i] == before[2][i] &&
                                  vectors[3][i] == before[3][i]);
                        }
                    }
}
static void narrow_and_table(void) {
    // 1400012f4: packuswb %xmm4,%xmm6. Both inputs are signed words.
    static const int input[] = {-32768, -1, 0, 1, 254, 255, 256, 32767};
    static const u8 expected[] = {0, 0, 0, 1, 254, 255, 255, 255};
    for (unsigned i = 0; i < 8; i++) {
        encode(vectors[6] + 2 * i, 2, input[i]);
        encode(vectors[4] + 2 * i, 2, input[7 - i]);
    }
    amd(0xf4670f66, 4);
    for (unsigned i = 0; i < 8; i++)
        CHECK(vectors[6][i] == expected[i] && vectors[6][15 - i] == expected[i]);
    // 140001268: tbl v2.16b,{v16.16b-v19.16b},v0.16b
    for (unsigned i = 0; i < 64; i++)
        vectors[16 + i / 16][i % 16] = i + 1;
    for (unsigned i = 0; i < 16; i++)
        vectors[0][i] = 5 * i;
    a64(0x4e006202);
    for (unsigned i = 0; i < 16; i++)
        CHECK(vectors[2][i] == (i < 13 ? 5 * i + 1 : 0));
}
static void products(void) {
    // 14000155a: pmaddwd %xmm9,%xmm11. The double -32768 case wraps.
    for (unsigned i = 0; i < 8; i++) {
        encode(vectors[9] + 2 * i, 2, i < 2 ? 0x8000 : 3);
        encode(vectors[11] + 2 * i, 2, i < 2 ? 0x8000 : -(int)i);
    }
    amd(0xd9f50f4566ul, 5);
    CHECK(decode(vectors[11], 4) == 0x80000000u);
    for (unsigned i = 1; i < 4; i++)
        CHECK(decode(vectors[11] + 4 * i, 4) == (u32)(-3 * (4 * i + 1)));
    // 14000141c: umull2 v24.4s,v19.8h,v21.8h
    for (unsigned i = 0; i < 8; i++) {
        encode(vectors[19] + 2 * i, 2, 65535 - i);
        encode(vectors[21] + 2 * i, 2, 65535 - 2 * i);
    }
    a64(0x6e75c278);
    for (unsigned i = 4; i < 8; i++)
        CHECK(decode(vectors[24] + 4 * (i - 4), 4) == (65535 - i) * (65535 - 2 * i));
    // SMLSL reads both the accumulator and the narrow source before
    // overwriting either half of the destination.
    encode(vectors[0], 8, 0xfffffffd00000002ul);
    encode(vectors[0] + 8, 8, 1);
    encode(vectors[1], 8, 0x0000000600000004ul);
    a64(0x0ea1a000);
    CHECK(decode(vectors[0], 8) == 0xfffffffcfffffffaul && decode(vectors[0] + 8, 8) == 19);
}
static void shifts(void) {
    // 1400015af: psrld $8,%xmm7. 140001458: usra v7.4s,v7.4s,#8
    for (unsigned i = 0; i < 4; i++)
        encode(vectors[7] + i * 4, 4, 0xff010200 + 256 * i);
    amd(0x08d7720f66ul, 5);
    for (unsigned i = 0; i < 4; i++)
        CHECK(decode(vectors[7] + i * 4, 4) == 0xff0102 + i);
    a64(0x6f3814e7);
    for (unsigned i = 0; i < 4; i++)
        CHECK(decode(vectors[7] + i * 4, 4) == 0xff0102 + i + 0xff01);
    encode(vectors[2], 8, ~0ul);
    encode(vectors[2] + 8, 8, 0x7ffffffffffffffful);
    // A right shift by the width uses the last bit for rounding.
    a64(0x6f402441);
    CHECK(decode(vectors[1], 8) == 1 && !decode(vectors[1] + 8, 8));
    a64(0x4f400441);
    CHECK(decode(vectors[1], 8) == ~0ul && !decode(vectors[1] + 8, 8));
    a64(0x4f402441);
    CHECK(!decode(vectors[1], 8) && !decode(vectors[1] + 8, 8));
    a64(0x4f7f5441);
    a64(0x6f404441);
    CHECK(decode(vectors[1], 8) == (1ul << 63) && decode(vectors[1] + 8, 8) == (1ul << 63));
}
static void high_halves(void) {
    // 140001524: raddhn v16.8b,v16.8h,v6.8h then raddhn2 into its upper half.
    for (unsigned i = 0; i < 8; i++) {
        encode(vectors[16] + 2 * i, 2, i * 256 + 127);
        encode(vectors[7] + 2 * i, 2, 65535 - i * 256);
        encode(vectors[6] + 2 * i, 2, i);
    }
    a64(0x2e264210);
    CHECK(!decode(vectors[16] + 8, 8));
    a64(0x6e2640f0);
    for (unsigned i = 0; i < 8; i++) {
        CHECK(vectors[16][i] == i + !!i);
        CHECK(vectors[16][8 + i] == (u8)(0 - i));
    }
    // RSHRN2 with rounding across 0xffff -> 0x10000.
    encode(vectors[1], 8, 99);
    encode(vectors[2], 8, 0x007f0080ff80fffful);
    a64(0x4f088c41);
    CHECK(decode(vectors[1], 8) == 99 && decode(vectors[1] + 8, 4) == 0x00010000);
}
// Iterate all pairs of byte inputs, including mixed signs in a single
// vector. Neither host SIMD nor the guest instruction helpers compute
// the reference value.
enum {
    SatAdd,
    SatSub,
    SignAdd,
    SignSub,
    Average,
    MinByte,
    MaxByte,
    SignGreater,
    Absolute,
    SignAbsolute
};
static int signed_byte(int x) {
    return x < 128 ? x : x - 256;
}
static void all_pairs(void) {
    static const struct {
        unsigned x64, a64;
    } ops[] = {{0xdc, 0x6e210c00}, {0xd8, 0x6e212c00}, {0xec, 0x4e210c00}, {0xe8, 0x4e212c00},
               {0xe0, 0x6e211400}, {0xda, 0x6e216c00}, {0xde, 0x6e216400}, {0x64, 0x4e213400},
               {0, 0x6e217400},    {0, 0x4e217400}};
    u32 flags = x64_status();
    for (unsigned j = 0; j < sizeof ops / sizeof ops[0]; j++)
        for (int x = 0; x < 256; x++)
            for (int first = 0; first < 256; first += 16) {
                u8 expected[16];
                int saturated = 0;
                for (int i = 0; i < 16; i++) {
                    int y = first + i, a = signed_byte(x), b = signed_byte(y);
                    int value = 0, lo = 0, hi = 255;
                    if (j == SignAdd || j == SignSub) {
                        lo = -128;
                        hi = 127;
                    }
                    switch (j) {
                    case SatAdd:
                        value = x + y;
                        break;
                    case SatSub:
                        value = x - y;
                        break;
                    case SignAdd:
                        value = a + b;
                        break;
                    case SignSub:
                        value = a - b;
                        break;
                    case Average:
                        value = (x + y + 1) / 2;
                        break;
                    case MinByte:
                        value = x < y ? x : y;
                        break;
                    case MaxByte:
                        value = x > y ? x : y;
                        break;
                    case SignGreater:
                        value = a > b ? 255 : 0;
                        break;
                    case Absolute:
                        value = x < y ? y - x : x - y;
                        break;
                    case SignAbsolute:
                        value = a < b ? b - a : a - b;
                        break;
                    }
                    if (value < lo || value > hi)
                        saturated = 1;
                    expected[i] = value < lo ? lo : value > hi ? hi : value;
                    vectors[0][i] = x;
                    vectors[1][i] = y;
                }
                fpu.fpsr = 1;
                if (ops[j].x64) {
                    amd(0xc1000f66u | (ops[j].x64 << 16), 4);
                    for (int i = 0; i < 16; i++) {
                        CHECK(vectors[0][i] == expected[i]);
                        vectors[0][i] = x;
                    }
                    CHECK(fpu.fpsr == 1 && x64_status() == flags);
                }
                a64(ops[j].a64);
                for (int i = 0; i < 16; i++)
                    CHECK(vectors[0][i] == expected[i] && vectors[1][i] == first + i);
                CHECK(x64_status() == flags && fpu.fpsr == (1u | (saturated << 27)));
            }
    // Cumulative saturation persists until explicitly cleared.
    fpu.fpsr = 0;
    encode(vectors[1], 8, 0x7ffffffffffffffful);
    encode(vectors[1] + 8, 8, 0x8000000000000000ul);
    encode(vectors[2], 8, 1);
    encode(vectors[2] + 8, 8, ~0ul);
    a64(0x4ee20c21);
    CHECK(fpu.fpsr == (1 << 27) && decode(vectors[1], 8) == 0x7ffffffffffffffful &&
          decode(vectors[1] + 8, 8) == 0x8000000000000000ul);
    a64(0x4ee22c21);
    CHECK(fpu.fpsr == (1 << 27) && decode(vectors[1], 8) == 0x7ffffffffffffffeul &&
          decode(vectors[1] + 8, 8) == 0x8000000000000001ul);
    set_fpsr(0);
}
static void extra(void) {
    for (unsigned i = 0; i < 16; i++) {
        vectors[31][i] = 0x10 + i;
        vectors[0][i] = 0x20 + i;
        vectors[1][i] = i * 6 + 1;
    }
    // TBX can reuse its table, wrap at v31 and keep out-of-range lanes.
    a64(0x0e0133ff);
    for (unsigned i = 0; i < 8; i++)
        CHECK(vectors[31][i] == (i < 6 ? 0x11 + i * 6 : 0x10 + i));
    CHECK(!decode(vectors[31] + 8, 8));
    for (unsigned i = 0; i < 8; i++) {
        encode(vectors[1] + 2 * i, 2, i);
        encode(vectors[2] + 2 * i, 2, 8 + i);
    }
    a64(0x4e423822); // zip1 v2.8h,v1.8h,v2.8h
    a64(0x4e426821); // trn2 v1.8h,v1.8h,v2.8h
    for (unsigned i = 0; i < 4; i++) {
        CHECK(decode(vectors[1] + 4 * i, 2) == 2 * i + 1);
        CHECK(decode(vectors[1] + 4 * i + 2, 2) == 8 + i);
    }
    // 140001400: uzp1 v21.8h,v17.8h,v16.8h
    for (unsigned i = 0; i < 8; i++) {
        encode(vectors[17] + 2 * i, 2, i);
        encode(vectors[16] + 2 * i, 2, 16 + i);
    }
    a64(0x4e501a35);
    for (unsigned i = 0; i < 8; i++)
        CHECK(decode(vectors[21] + 2 * i, 2) == 2 * i + (i >= 4 ? 8 : 0));
    // SSE2 count from the entire low qword (not the low byte).
    encode(vectors[1], 8, 256);
    encode(vectors[0], 8, 0x81230001ffff0101ul);
    encode(vectors[0] + 8, 8, ~0ul);
    amd(0xc1e10f66, 4); // psraw xmm0,xmm1
    CHECK(decode(vectors[0], 8) == 0xffff0000ffff0000ul && decode(vectors[0] + 8, 8) == ~0ul);
    amd(0xc1f30f66, 4); // psllq
    CHECK(!decode(vectors[0], 8) && !decode(vectors[0] + 8, 8));
    for (unsigned i = 0; i < 16; i++)
        vectors[8][i] = i + 1;
    amd(0x07f8730f4166ul, 6); // pslldq xmm8,7
    amd(0x06d8730f4166ul, 6); // psrldq xmm8,6
    for (unsigned i = 0; i < 16; i++)
        CHECK(vectors[8][i] == (i < 10 ? i : 0));
    amd(0xfff8730f4166ul, 6);
    CHECK(!decode(vectors[8], 8) && !decode(vectors[8] + 8, 8));
    for (unsigned i = 0; i < 16; i++) {
        vectors[0][i] = i;
        vectors[1][i] = 255 - i;
    }
    amd(0xc1f60f66, 4);
    CHECK(decode(vectors[0], 8) == 1984 && decode(vectors[0] + 8, 8) == 1856);
    // The mandatory memory read precedes every destination write.
    handler_count = 1;
    pc = exe.va;
    reg[0] = STACK + StackSize;
    encode(exe.bytes, 4, 0x00670f66);
    step_x64();
    CHECK(pending_trap == GuestAccess && access_parameters[1] == reg[0]);
    CHECK(decode(vectors[0], 8) == 1984 && decode(vectors[0] + 8, 8) == 1856);
    pending_trap = 0;
    handler_count = 0;
}
static void single_structures(void) {
    // mbbase at RVA 1390: ST1 {V0.S}[1], [X13]. Just four bytes move,
    // even though V0 is 128 bits wide. The destination may be unaligned.
    memset(stack, 0xac, 128);
    for (unsigned i = 0; i < 16; i++)
        vectors[0][i] = 0x40 + i;
    reg[13] = STACK + 13;
    a64(0x0d0091a0);
    CHECK(reg[13] == STACK + 13);
    for (unsigned i = 0; i < 32; i++)
        CHECK(stack[i] == (i >= 13 && i < 17 ? 0x44 + i - 13 : 0xac));
    // LD1 {V6.D}[1], [X15], #8. The low half must survive.
    memset(vectors[6], 0x55, 16);
    reg[15] = STACK + 12;
    a64(0x4ddf85e6);
    CHECK(reg[15] == STACK + 20 && decode(vectors[6], 8) == 0x5555555555555555ul);
    CHECK(decode(vectors[6] + 8, 8) == decode(stack + 12, 8));
    // LD2 {V31.H, V0.H}[7], [X7], X8. Register wrap and independent stride.
    reg[7] = STACK + 13;
    reg[8] = 53;
    memset(vectors[31], 0xdf, 16);
    a64(0x4de858ff);
    CHECK(reg[7] == STACK + 66 && reg[8] == 53);
    CHECK(decode(vectors[31] + 14, 2) == 0x4544 && decode(vectors[0] + 14, 2) == 0x4746);
    CHECK(vectors[31][13] == 0xdf && vectors[0][13] == 0x4d);
    // ST3 {V2.B - V4.B}[13], [X9], #3.
    reg[9] = STACK + 32;
    for (unsigned i = 0; i < 3; i++)
        vectors[2 + i][13] = 0x51 + i;
    a64(0x4d9f3522);
    CHECK(reg[9] == STACK + 35 && decode(stack + 32, 4) == 0xac535251);
    // ST4 and LD4R wrap at V31, with an explicitly aligned SP.
    for (unsigned i = 0; i < 4; i++)
        encode(vectors[(31 + i) & 31], 8, 0x17 + i);
    reg[31] = STACK + 64;
    a64(0x0dbfa7ff);
    CHECK(reg[31] == STACK + 96);
    reg[3] = STACK + 64;
    a64(0x4dffec60);
    CHECK(reg[3] == STACK + 96);
    for (unsigned i = 0; i < 4; i++)
        CHECK(decode(vectors[i], 8) == 0x17 + i && decode(vectors[i] + 8, 8) == 0x17 + i);
    // Replication into a 64-bit result clears the high 64 bits.
    reg[5] = STACK + 13;
    a64(0x0d40c0a0);
    CHECK(decode(vectors[0], 8) == 0x4444444444444444ul && !decode(vectors[0] + 8, 8));
    reg[1] = STACK + 13;
    a64(0x0ddfe43f);
    CHECK(reg[1] == STACK + 19);
    for (unsigned i = 0; i < 3; i++) {
        u8 *v = vectors[(31 + i) & 31];
        CHECK(!decode(v + 8, 8));
        for (unsigned j = 0; j < 8; j += 2)
            CHECK(decode(v + j, 2) == decode(stack + 13 + 2 * i, 2));
    }
    // A failed access must not write back the base, clobber any lane
    // or store the prefix that would have been within bounds.
    handler_count = 1;
    reg[0] = STACK + StackSize - 15;
    for (unsigned i = 0; i < 4; i++)
        encode(vectors[(30 + i) & 31] + 8, 4, 0x2000 + i);
    pc = exe.va;
    encode(exe.bytes, 4, 0x4dffa01e); // LD4 {V30.S - V1.S}[2],[X0],#16
    step_arm();
    CHECK(pending_trap == GuestAccess && reg[0] == STACK + StackSize - 15);
    for (unsigned i = 0; i < 4; i++)
        CHECK(decode(vectors[(30 + i) & 31] + 8, 4) == 0x2000 + i);
    pending_trap = 0;
    reg[9] = STACK + StackSize - 2;
    save(reg[9], 2, 0x5555);
    pc = exe.va;
    encode(exe.bytes, 4, 0x4d9f3522);
    step_arm();
    CHECK(pending_trap == GuestAccess && load(reg[9], 2) == 0x5555 &&
          reg[9] == STACK + StackSize - 2);
    pending_trap = handler_count = 0;
    reg[31] = STACK + StackSize;
}
static void denied(char test) {
    switch (test) {
    case '0':
        rejected = 0x1ac45c42; // CRC32CX with sf=0
        a64(rejected);
        break;
    case '1':
        rejected = 0x9ac44842; // CRC32W with sf=1
        a64(rejected);
        break;
    case '2':
        rejected = 0x12; // unrecognized REPNE plus word extension
        amd(0x00120ff266ul, 5);
        break;
    case '3':
        rejected = 0xf2; // next to CRC32, not implemented
        amd(0x00f2380ff2ul, 5);
        break;
    case 'z':
        rejected = 0xc1;
        amd(0xc1f00ff2ul, 4); // LDDQU requires memory
        break;
    case 'k':
        rejected = 0xc0;
        amd(0xc02a380f66ul, 5); // MOVNTDQA requires memory
        break;
    case 'y':
        rejected = reg[0] = STACK + 8;
        amd(0x002a380f66ul, 5);
        break;
    case 't':
        rejected = reg[0] = STACK + 4;
        amd(0x0000083a0f66ul, 6); // unaligned packed ROUNDPS
        break;
    case 'w':
        rejected = 0;
        amd(0x0000c50f66ul, 5); // the old PEXTRW cannot write memory
        break;
    case 'a':
        rejected = 0x0e042c20; // SMOV W0,V1.S[0]
        a64(rejected);
        break;
    case 'j':
        rejected = 0x4e082c20; // SMOV X0,V1.D[0]
        a64(rejected);
        break;
    case 'g':
        rejected = 0x0e002c20; // zero imm5
        a64(rejected);
        break;
    case 'n':
        rejected = 0x0ee14820; // SQXTN with reserved size
        a64(rejected);
        break;
    case 'c':
        rejected = 0x7ee12820; // scalar SQXTUN with reserved size
        a64(rejected);
        break;
    case 'i':
        rejected = 0x0ee2bc20; // ADDP.1D
        a64(rejected);
        break;
    case 'u':
        rejected = 0x4ee02820; // SADDLP with 64-bit source
        a64(rejected);
        break;
    case 'o':
        rejected = 0x4e22b420; // SQDMULH.16B
        a64(rejected);
        break;
    case 'e':
        rejected = 0x0ee0b820; // ABS.1D
        a64(rejected);
        break;
    case 'f':
        rejected = 0x38ff;
        amd(0x00ff380f66ul, 5); // must fail before touching [rax]
        break;
    case 'b':
        rejected = 0x0d014000; // no writeback but Rm is nonzero
        a64(rejected);
        break;
    case 'h':
        rejected = 0x0d004400; // H with odd size field
        a64(rejected);
        break;
    case 'd':
        rejected = 0x4d009400; // D with S=1
        a64(rejected);
        break;
    case 'v':
        rejected = 0x4d00c000; // no store-replicate encoding
        a64(rejected);
        break;
    case 'l':
        rejected = 0x0d40d000; // load and replicate with S=1
        a64(rejected);
        break;
    case 'q':
        rejected = 0x0ee20c20;
        a64(rejected);
        break; // invalid 1D
    case 'p':
        rejected = 0x0ee21820u; // UZP1.1D
        a64(rejected);
        break;
    case 'm':
        rejected = 0x4ee2c020u;
        a64(rejected);
        break; // multiply from 64-bit
    case 's':
        rejected = 0x0f400420u;
        a64(rejected);
        break;
    case 'x':
        rejected = 4;
        amd(0x01e0730f66ul, 5);
        break; // PSRAQ requires other encodings
    case 'r':
        rejected = 0x10;
        amd(0x0110720f66ul, 5);
        break; // memory not permitted
    }
    quit(253);
}
static void minima(int aarch64) {
    // 140001139: pminub (%rdx,%rcx),%xmm0
    // 140001114: umin v0.16b,v0.16b,v1.16b
    reg[2] = STACK;
    reg[1] = 16;
    for (unsigned i = 0; i < 16; i++) {
        vectors[0][i] = 17 * i;
        vectors[1][i] = 255 - 17 * i;
        save(STACK + 16 + i, 1, vectors[1][i]);
    }
    set_x64_status(0xcd5);
    u32 before = x64_status();
    if (aarch64)
        a64(0x6e216c00);
    else
        amd(0x0a04da0f66ul, 5);
    for (unsigned i = 0; i < 16; i++)
        CHECK(vectors[0][i] == (i < 8 ? i * 17 : 255 - i * 17));
    CHECK(x64_status() == before);
}
void boot(long *args) {
    static u8 code[Page];
    exe.bytes = code;
    exe.va = 0x10000;
    exe.modes[0] = R | X;
    if (args[0] == 2)
        denied(*(char *)args[2]);
    minima(0);
    minima(1);
    single_structures();
    bit_selection();
    narrow_and_table();
    products();
    shifts();
    high_halves();
    all_pairs();
    extra();
    supplemental_vectors();
    arm_pairwise();
    arm_signs();
    width_prefix();
    width_xmm();
    width_neon();
    element_signs();
    element_bytes();
    element_mask();
    element_bounds();
    round_lanes();
    round_bounds();
    select_lanes();
    sad_windows();
    dot_masks();
    horizontal_bounds();
    crc_instructions();
    string_controls();
#if defined(__x86_64__)
    compare_strings_native();
#endif
    quit(0);
}
