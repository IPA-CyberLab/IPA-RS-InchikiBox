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
static u64 state_bits = 0x9322d41e15745f01ul;
static u64 random_bits(void) {
    state_bits = state_bits * 6364136223846793005ul + 1442695040888963407ul;
    return state_bits ^ (state_bits >> 19);
}
#include "bmiref.h"
static void bmi_tests(void) {
    // ModR/M source RCX, VEX source RAX, destination R8. For MULX
    // RDX is the second input and RAX receives the low product.
    static const u64 op[] = {0xc1f2f862c4, 0xc1f7f862c4, 0xd9f3b8e2c4, 0xc9f3b8e2c4, 0xd1f3b8e2c4,
                             0xc1f5f862c4, 0xc1f6fb62c4, 0xc1f5fb62c4, 0xc1f5fa62c4, 0x57c1f0fb63c4,
                             0xc1f7f962c4, 0xc1f7fb62c4, 0xc1f7fa62c4};
    int native = native_bmi();
    for (unsigned w = 4; w <= 8; w += 4) {
        unsigned bits = w * 8;
        u64 mask_w = ~0ul >> (64 - bits), sign = 1ul << (bits - 1);
        for (unsigned trial = 0; trial < 4096; trial++) {
            u64 raw = trial == 0   ? 0
                      : trial == 1 ? ~0ul
                      : trial < 66 ? 1ul << (trial - 2)
                                   : random_bits();
            u64 control = trial < 256 ? (trial | (trial % 67) << 8) : random_bits();
            u64 x = raw & mask_w, y = control & mask_w, deposit = 0, extract = 0, field = 0,
                below = 0;
            unsigned start = y & 255, length = (y >> 8) & 255, shift = y % bits, j = 0;
            for (unsigned i = 0; i < bits; ++i) {
                u64 flag = 1ul << i;
                if (!(x & flag))
                    continue;
                if (i < start)
                    below |= flag;
                if (i >= start && i - start < length)
                    field |= 1ul << (i - start);
                deposit |= ((y >> j) & 1) << i;
                extract |= ((y >> i) & 1) << j;
                j++;
            }
            long sx = w == 4 ? (int)x : (long)x;
            unsigned __int128 product = (unsigned __int128)x * y;
            unsigned r = 87 % bits;
            u64 expected[] = {x & ~y,
                              field,
                              x & -x,
                              x & (x - 1),
                              x ^ (x - 1),
                              below,
                              product >> bits,
                              deposit,
                              extract,
                              (x >> r) | (x << (bits - r)),
                              x << shift,
                              x >> shift,
                              (u64)(sx >> shift)};
            for (unsigned k = 0; k < 13; ++k) {
                u64 code = w == 4 ? op[k] & ~(1ul << 23) : op[k];
                reg[0] = reg[2] = control;
                reg[1] = raw;
                reg[8] = ~0ul;
                zero = parity = 1;
                negative = carry = overflow = auxiliary = 0;
                amd(code, k == 9 ? 6 : 5);
                u64 value = expected[k] & mask_w;
                CHECK(reg[8] == value && reg[1] == raw && reg[2] == control);
                CHECK(reg[0] == (k == 6 ? ((u64)product & mask_w) : control));
                if (k < 6) {
                    CHECK(!overflow && zero == !value);
                    if (k != 1)
                        CHECK(negative == !!(value & sign));
                    CHECK(carry == (k == 2               ? !!x
                                    : (k == 3 || k == 4) ? !x
                                    : k == 5             ? start >= bits
                                                         : 0));
                } else
                    CHECK(zero && parity && !carry && !overflow && !negative && !auxiliary);
                if (native)
                    hardware_bmi(k, w, raw, control, reg[8], reg[0]);
            }
        }
    }
    if (native) {
        static const char ok[] = "BMI1/2 host comparison matched 106496 instructions\n";
        call(Write, 2, ok, sizeof ok - 1);
    }
}
#include "shiftref.h"
static void high_products(void) {
    for (unsigned trial = 0; trial < 4096; ++trial) {
        u64 x = trial < 4 ? ~0ul : random_bits();
        u64 y = trial < 4 ? (1ul << (trial * 21)) : random_bits();
        u64 high = ((unsigned __int128)x * y) >> 64;
        u64 signed_high = (unsigned __int128)((__int128)(long)x * (long)y) >> 64;
        reg[1] = reg[4] = x;
        reg[2] = reg[5] = y;
        a64(0x9bc27c20); // UMULH X0,X1,X2
        a64(0x9b457c83); // SMULH X3,X4,X5
        CHECK(reg[0] == high && reg[3] == signed_high);
        a64(0x9bc27c21);
        CHECK(reg[1] == high && reg[2] == y);
        reg[1] = x;
        a64(0x9b427c22);
        CHECK(reg[2] == signed_high && reg[1] == x);
    }
    reg[31] = STACK + 16;
    a64(0x9b5f7c20); // SMULH X0,X1,XZR
    a64(0x9bc27c3f); // UMULH XZR,X1,X2
    CHECK(!reg[0] && reg[31] == STACK + 16);
}
static void bmi_operands(void) {
    reg[1] = ~0ul;
    reg[2] = ~0ul;
    amd(0xc1f6bb62c4, 5); // MULX RCX -> R8,R8
    CHECK(reg[8] == ~1ul);
    amd(0xcaf6eb62c4, 5); // MULX RDX -> RDX,R9
    CHECK(reg[2] == 1 && reg[9] == ~1ul);
    encode(stack + 29, 8, 0x50000008000000a1ul);
    reg[1] = STACK + 29;
    reg[0] = 0x4000000800000081ul;
    amd(0x01f5fa62c4, 5); // PEXT with unaligned mask
    CHECK(reg[8] == 45);
    reg[9] = STACK + 14;
    reg[10] = 10;
    reg[0] = 5;
    amd(0xfb5144f57b02c4, 7); // PDEP [R9+2*R10-5] -> R8D
    CHECK(reg[8] == 0x81);
    reg[1] = 8;
    encode(environment + 16, 8, 0x1ff);
    amd(0x0841f2f862c465, 7); // ANDN GS:[RCX+8]
    CHECK(reg[8] == 0x1fa);
    // RORX qword [RIP+24],8. RIP must include the trailing imm8.
    encode(exe.bytes + 34, 8, 0xa1123456789abcd3ul);
    exe.bytes[8] = 0;
    exe.bytes[9] = 8;
    pc = exe.va;
    encode(exe.bytes, 8, 0x1805f0fb63c4);
    step_x64();
    CHECK(!pending_trap && pc == exe.va + 10 && reg[8] == 0xd3a1123456789abcul);
    handler_count = 1;
    reg[1] = STACK + StackSize - 1;
    pc = exe.va;
    encode(exe.bytes, 5, 0x01f5fa62c4);
    step_x64();
    CHECK(pending_trap == GuestAccess && access_parameters[1] == reg[1]);
    CHECK(reg[0] == 5 && reg[8] == 0xd3a1123456789abcul);
    pending_trap = 0;
    handler_count = 0;
}
static void denied(char what) {
    switch (what) {
    case 'v': // L=1
        rejected = 0x62fcf2;
        amd(0xc1f2fc62c4, 5);
        break;
    case 's': // non-saturating scalar SSHL B
        rejected = 0x5e224420;
        a64(rejected);
        break;
    case 'b': // unassigned BLS extension
        rejected = 4;
        amd(0xe1f3b8e2c4, 5);
        break;
    case 'l': // SSHL.1D
        rejected = 0x0ee24420;
        a64(rejected);
        break;
    case 'p': // 0F map instead of 0F38
        rejected = 0x61f8f2;
        amd(0xc1f2f861c4, 5);
        break;
    case 'r': // RORX with reserved vvvv
        rejected = 0x63f3f0;
        amd(0x57c1f0f363c4, 6);
        break;
    }
    quit(253);
}
void boot(long *args) {
    static u8 code[Page];
    exe.bytes = code;
    exe.va = 0x10000;
    exe.modes[0] = R | X;
    if (args[0] == 2)
        denied(*(char *)args[2]);
    high_products();
    bmi_operands();
    bmi_tests();
    shift_tests();
    quit(0);
}
