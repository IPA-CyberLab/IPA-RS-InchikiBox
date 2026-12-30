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
#include "cpucaps/unit.h"
#include "countbits/unit.h"
#include "flagstate/unit.h"
#include "transfer/unit.h"
static void multiply_long(void) {
    // Catalog.ListFiles in the archive desktop calculates a Ticket address.
    // Ignore upper halves of the inputs, retain the full accumulator.
    u64 sp = reg[31];
    reg[22] = 0x56789abcfffffffeul;
    reg[13] = 0x9988776600000003ul;
    reg[19] = 0xffffffff0000000bul;
    zero = overflow = 1;
    negative = carry = 0;
    one(0x9bad4ec0, 4); // umaddl x0,w22,w13,x19
    CHECK(reg[0] == 0x200000005ul);
    one(0x9bad7ec0, 4); // umull
    CHECK(reg[0] == 0x2fffffffaul);
    one(0x9badfec0, 4); // umnegl
    CHECK(reg[0] == 0xfffffffd00000006ul);
    one(0x9b2d4ec0, 4); // smaddl
    CHECK(reg[0] == 0xffffffff00000005ul);
    one(0x9b2dfec0, 4); // smnegl
    CHECK(reg[0] == 6);
    one(0x9bad4edf, 4); // umaddl xzr,w22,w13,x19
    CHECK(reg[31] == sp);
    one(0x9b2dcfe0, 4); // smsubl x0,wzr,w13,x19
    CHECK(reg[0] == reg[19]);
    one(0x9badced6, 4); // umsubl x22,w22,w13,x19
    CHECK(reg[22] == 0xfffffffc00000011ul);
    reg[22] = 0x80000000;
    one(0x9b367ec0, 4); // smull x0,w22,w22
    CHECK(reg[0] == 0x4000000000000000ul);
    one(0x9b2db6cd, 4); // smsubl x13,w22,w13,x13
    CHECK(reg[13] == 0x9988776780000003ul);
    CHECK(!negative && !carry && overflow && zero);
}
static void arm_address(void) {
    one(0x1000008a, 4); // adr x10, .+16 in folio's dispatch table
    CHECK(reg[10] == exe.va + 16);
    one(0x70ffffeb, 4);
    CHECK(reg[11] == exe.va - 1);
    one(0x1080000c, 4);
    CHECK(reg[12] == exe.va - 1048576);
    one(0x707fffed, 4);
    CHECK(reg[13] == exe.va + 1048575);
    u64 sp = reg[31];
    one(0x70fffe1f, 4);
    CHECK(reg[31] == sp);
    encode(exe.bytes + 60, 4, 0xb0000009);
    pc = exe.va + 60;
    step_arm();
    CHECK(reg[9] == exe.va + 4096 && pc == exe.va + 64);
}
static void accumulator_test(void) {
    // TEST AX,0xfff in GetCurrentThreadStackLimits' alignment check.
    u64 original = 0x9988776655449000ul;
    reg[0] = original;
    carry = overflow = 1;
    one(0x0fffa966, 4);
    CHECK(reg[0] == original && zero && parity && !negative && !carry && !overflow);
    one(0x8000a966, 4);
    CHECK(reg[0] == original && !zero && parity && negative && !carry && !overflow);
    reg[0] = original | 1;
    one(0x01a866, 3);
    CHECK(reg[0] == (original | 1) && !zero && !parity && !negative);
    reg[0] = 1ul << 63;
    one(0x80000000a94866ul, 7); // REX.W selects signed imm32.
    CHECK(reg[0] == (1ul << 63) && negative && !zero && parity);
}
static void bit_test(void) {
    reg[2] = 0x200007;
    for (unsigned i = 0; i < 65; i++) {
        reg[0] = i;
        one(0xc2a30f, 3); // bt edx,eax in folio's message loop
        CHECK(carry == ((i % 32) < 3 || (i % 32) == 21));
        CHECK(reg[2] == 0x200007 && zero);
    }
    reg[1] = 63;
    reg[0] = 1ul << 63;
    one(0xc8a30f48, 4);
    CHECK(carry);
    reg[1] = 17;
    one(0xcaa30f66, 4);
    CHECK(carry);
    reg[0] = STACK + 16;
    save(STACK + 12, 4, 0x80000000);
    save(STACK + 16, 4, 0);
    save(STACK + 20, 4, 2);
    reg[1] = 0xffffffff;
    one(0x08a30f, 3);
    CHECK(carry);
    reg[1] = 33;
    one(0x08a30f, 3);
    CHECK(carry);
    reg[1] = 1;
    one(0x08a30f, 3);
    CHECK(!carry);
}
static void modify_bits(void) {
    // The x64 build of verorder sets a distinct result bit per condition.
    reg[12] = 37;
    reg[7] = 0xffffffff00000000ul;
    zero = 1;
    one(0xe7ab0f44, 4); // bts edi,r12d
    CHECK(!carry && reg[7] == 32 && zero);
    one(0xe7ab0f44, 4);
    CHECK(carry && reg[7] == 32 && zero);
    one(0xe7b30f44, 4);
    CHECK(carry && !reg[7]);
    one(0xe7bb0f44, 4);
    CHECK(!carry && reg[7] == 32);
    reg[0] = ~0ul;
    one(0x1ff0ba0f66ul, 5); // btr ax,31
    CHECK(carry && reg[0] == (~0ul ^ 0x8000));
    one(0x7ff8ba0f48ul, 5); // btc rax,127
    CHECK(carry && reg[0] == (0x7ffffffffffffffful ^ 0x8000));
    reg[0] = STACK + 32;
    save(STACK + 24, 8, 0);
    save(STACK + 32, 8, 0);
    save(STACK + 40, 8, 0);
    reg[1] = ~0ul;
    one(0x08ab0f48f0ul, 5);
    CHECK(!carry && load(STACK + 24, 8) == 1ul << 63 && !load(STACK + 32, 8));
    one(0x08bb0f66f0ul, 5);
    CHECK(carry && !load(STACK + 24, 8));
    reg[1] = 65;
    one(0x08ab0f, 3);
    CHECK(!carry && load(STACK + 40, 4) == 2);
    one(0x08b30ff0, 4);
    CHECK(carry && !load(STACK + 40, 4));
    one(0x4128ba0ff0ul, 5); // imm8 is masked, not a register bit offset
    CHECK(!carry && load(STACK + 32, 4) == 2 && !load(STACK + 40, 4));
    reg[0] = exe.va + 32;
    reg[1] = 0;
    handler_count = carry = 1;
    one(0x08ab0ff0, 4);
    CHECK(carry && pending_trap == GuestAccess && !load(exe.va + 32, 4));
    handler_count = pending_trap = 0;
}
static void literal_loads(void) {
    encode(exe.bytes + 8, 8, 0x8877665544332211ul);
    one(0x58000050, 4); // ldr x16, #8
    CHECK(reg[16] == 0x8877665544332211ul);
    one(0x18000066, 4); // ldr w6, #12
    CHECK(reg[6] == 0x88776655);
    encode(exe.bytes + 16, 4, 0x98ffffe7); // ldrsw x7, #-4
    pc = exe.va + 16;
    step_arm();
    CHECK(pc == exe.va + 20 && reg[7] == 0xffffffff88776655ul);
    u64 sp = reg[31];
    one(0x5800005f, 4); // ldr xzr, #8
    CHECK(reg[31] == sp);
}
static void illegal_instructions(void) {
    int saved = arm;
    reg[0] = 0x123456789abcdef0ul;
    carry = zero = 1;
    negative = overflow = 0;
    for (unsigned i = 0; i < 4; i++) {
        static const unsigned code[] = {0x0b0f, 0, 0x3456, 0xffff};
        arm = i != 0;
        one(code[i], arm ? 4 : 2);
        CHECK(pending_trap == 0xc000001du && reg[0] == 0x123456789abcdef0ul);
        CHECK(carry && zero && !negative && !overflow);
        pending_trap = 0;
    }
    arm = saved;
}
static void integer_divide(void) {
    // Signed label centering in the ARM64 folio. The minimum signed
    // numerator has no representable positive counterpart on the host.
    carry = negative = 1;
    zero = overflow = 0;
    for (unsigned bits = 32; bits <= 64; bits *= 2) {
        u64 sign = 1ul << (bits - 1), all = sign | (sign - 1);
        u32 op = bits == 32 ? 0x1ac90d08 : 0x9ac90d08;
        reg[8] = (u64)-7;
        reg[9] = 2 | ~all;
        one(op, 4); // sdiv w8,w8,w9 / x8,x8,x9
        CHECK(reg[8] == (all - 2));
        reg[8] = 7;
        reg[9] = (u64)-2;
        one(op, 4);
        CHECK(reg[8] == all - 2);
        reg[8] = sign;
        reg[9] = all;
        one(op, 4);
        CHECK(reg[8] == sign);
        reg[8] = sign;
        reg[9] = ~all;
        one(op, 4);
        CHECK(!reg[8]);
        reg[8] = ~0ul;
        one(op ^ 0x400, 4);
        CHECK(!reg[8]);
        reg[8] = ~0ul;
        reg[9] = 3;
        one(op ^ 0x400, 4);
        CHECK(reg[8] == all / 3);
        CHECK(carry && negative && !zero && !overflow);
    }
}
static void multiply_add(void) {
    // MADD in folio's button loop. Include wrap, aliases, trapped SP
    // confusion and the corresponding W form before sharing the decoder.
    u64 sp = reg[31];
    reg[29] = 0x100000003ul;
    reg[26] = 24;
    reg[27] = 0x100000005ul;
    negative = 1;
    carry = 1;
    overflow = zero = 0;
    one(0x9b1a6fa8, 4); // madd x8,x29,x26,x27
    CHECK(reg[8] == 0x190000004dul);
    one(0x9b1aed08, 4); // msub x8,x8,x26,x27
    CHECK(reg[8] == 0x100000005ul - 0x190000004dul * 24);
    one(0x9b1a7fbf, 4); // mul xzr,x29,x26
    CHECK(reg[31] == sp);
    reg[29] = ~0ul;
    one(0x9b1a6fa8, 4);
    CHECK(reg[8] == reg[27] - 24);
    one(0x1b1a6fa8, 4);
    CHECK(reg[8] == 0xffffffed);
    one(0x1b1aefa8, 4);
    CHECK(reg[8] == 29);
    CHECK(negative && carry && !overflow && !zero);
}
static void variable_shifts(void) {
    reg[20] = 1;
    reg[8] = 56;
    one(0x9ac82288, 4); // lsl x8,x20,x8 in tests/once
    CHECK(reg[8] == 1ul << 56);
    reg[20] = 0x8000000000000000ul;
    one(0x8b9423e8, 4); // add x8,xzr,x20,asr #8
    CHECK(reg[8] == 0xff80000000000000ul);
    for (unsigned bits = 32; bits <= 64; bits *= 2)
        for (unsigned kind = 0; kind < 4; kind++)
            for (unsigned amount = 0; amount < bits * 2; amount++)
                for (unsigned sign = 0; sign < 2; sign++) {
                    u64 x = 0x2f1404ab19284dc1ul | ((u64)sign << (bits - 1));
                    u64 value = x & (~0ul >> (64 - bits));
                    // Independent single-bit steps, including ASR fill and ROR wrap.
                    for (unsigned i = 0; i < amount % bits; i++) {
                        u64 low = value & 1;
                        if (!kind)
                            value = (value << 1) & (~0ul >> (64 - bits));
                        else {
                            value >>= 1;
                            if (kind == 2)
                                value |= (u64)sign << (bits - 1);
                            if (kind == 3)
                                value |= low << (bits - 1);
                        }
                    }
                    reg[20] = x;
                    reg[8] = 0xabcde00000000000ul | amount;
                    one((bits == 64 ? 0x9ac82288u : 0x1ac82288u) | (kind << 10), 4);
                    CHECK(reg[8] == value && carry && zero);
                }
}
static void bitfields(void) {
    reg[10] = ~0ul;
    reg[19] = 0x80000013;
    one(0x331f7a6a, 4); // bfi w10,w19,#1,#31
    CHECK(reg[10] == 39);
    for (unsigned width = 32; width <= 64; width *= 2)
        for (unsigned kind = 0; kind < 3; kind++)
            for (unsigned r = 0; r < width; r++)
                for (unsigned s = 0; s < width; s++) {
                    // Build the expected value one bit at a time, including
                    // the untouched portion of a BFM destination.
                    u64 original = 0x34ba2d1701f09a77ul, source = 0x8f20bd2d29a1c78cul;
                    unsigned sign = (source >> s) & 1;
                    u64 expected = 0;
                    for (unsigned i = 0; i < width; i++) {
                        unsigned from = (r + i) % width;
                        unsigned inside = s >= r ? i <= s - r : i >= width - r && from <= s;
                        if (inside)
                            expected |= ((source >> from) & 1) << i;
                        else if (kind == 1)
                            expected |= original & (1ul << i);
                        else if (!kind && sign && i > ((s + width - r) % width))
                            expected |= 1ul << i;
                    }
                    reg[10] = original;
                    reg[19] = source;
                    one(0x1300026au | (kind << 29) | (r << 16) | (s << 10) |
                            (width == 64 ? 0x80400000u : 0),
                        4);
                    CHECK(reg[10] == expected && carry && zero);
                }
}
void boot(void) {
    static u8 code[Page];
    exe.bytes = code;
    exe.va = 0x10000;
    exe.modes[0] = R | X;
    zero = carry = 1;
    bit_test();
    modify_bits();
    accumulator_test();
    zero = carry = 1;
    reg[0] = 0x123456789abcdef0ul;
    one(0x90, 1); // compiler-inserted nop at a C exception region boundary
    one(0x9066, 2);
    one(0x90f3, 2);         // pause
    one(0x001f0f, 3);       // nopl (%rax) must not read memory
    one(0x00441f0f66ul, 6); // nopw 0(%rax,%rax)
    // LLVM aligns the -O2 and -O3 sum loops with 10- and 11-byte NOPs.
    // Check every alignment up to 15, with an inaccessible operand.
    for (unsigned prefixes = 1; prefixes <= 6; prefixes++) {
        pc = exe.va;
        for (unsigned i = 0; i < prefixes; i++)
            code[i] = 0x66;
        code[prefixes] = 0x2e;
        encode(code + prefixes + 1, 8, 0x00841f0f);
        step_x64();
        CHECK(pc == exe.va + prefixes + 9);
    }
    CHECK(reg[0] == 0x123456789abcdef0ul && zero && carry);
    reg[8] = 0x4321000000008765ul;
    one(0x9041, 2); // xchg r8d,eax is not nop
    CHECK(reg[0] == 0x8765 && reg[8] == 0x9abcdef0 && zero && carry);
    one(0x904966, 3); // rex.w overrides the operand size prefix
    CHECK(reg[0] == 0x9abcdef0 && reg[8] == 0x8765 && zero && carry);
    reg[4] = STACK + StackSize;
    one(0x016a, 2); // pushq $1 at RaiseException argument setup in tests/seh
    CHECK(reg[4] == STACK + StackSize - 8 && load(reg[4], 8) == 1);
    one(0x806a, 2);
    CHECK(reg[4] == STACK + StackSize - 16 && load(reg[4], 8) == (u64)-128);
    one(0x8000000168ul, 5);
    CHECK(reg[4] == STACK + StackSize - 24 && load(reg[4], 8) == 0xffffffff80000001ul);
    one(0xff6a66, 3);
    CHECK(reg[4] == STACK + StackSize - 26 && load(reg[4], 2) == 65535 && zero && carry);
    reg[1] = 0x12348000007ful;
    one(0xc9634c, 3); // movsxd r9,ecx in calendar
    CHECK(reg[9] == 0xffffffff8000007ful && carry && zero);
    reg[1] = 0xffffffff7ffffffful;
    one(0xc9634c, 3);
    CHECK(reg[9] == 0x7ffffffful);
    reg[0] = 0x12348040;
    one(0xccbe0f, 3); // movsx ecx,ah
    CHECK(reg[1] == 0xffffff80u);
    one(0xc8bf0f48, 4); // movsx rcx,ax
    CHECK(reg[1] == 0xffffffffffff8040ul);
    one(0xc8b60f66, 4); // movzx cx,al
    CHECK(reg[1] == 0xffffffffffff0040ul);
    one(0xccbe0f66, 4);
    CHECK(reg[1] == 0xffffffffffffff80ul);
    reg[3] = 0x12345678abcd9000ul;
    one(0x001abb66, 4); // mov bx,26
    CHECK(reg[3] == 0x12345678abcd001aul && carry && zero);
    reg[11] = ~0ul;
    one(0x0080bb4166ul, 5); // mov r11w,128
    CHECK(reg[11] == 0xffffffffffff0080ul);
    reg[1] = 0xabcd1234567890fful;
    carry = 1;
    one(0x7fb1, 2); // mov cl,0x7f
    CHECK(reg[1] == 0xabcd12345678907ful && carry);
    one(0xc1fe, 2); // inc cl
    CHECK(reg[1] == 0xabcd123456789080ul && overflow && negative && carry);
    one(0xffb5, 2); // mov ch,0xff without REX
    one(0xc5fe, 2); // inc ch
    CHECK(reg[1] == 0xabcd123456780080ul && zero && !overflow && carry);
    reg[5] = 0xa000;
    one(0x80b540, 3); // REX selects bpl
    one(0xcdfe40, 3); // dec bpl
    CHECK(reg[5] == 0xa07f && overflow && !negative && carry);
    one(0x37b541, 3); // mov r13b,0x37
    CHECK(reg[13] == 0x37);
    one(0xe988, 2); // mov cl,ch
    CHECK(reg[1] == 0xabcd123456780000ul);
    reg[2] = 1;
    one(0xd138, 2); // cmp cl,dl
    CHECK(!zero && carry && negative && reg[1] == 0xabcd123456780000ul);
    one(0xd13a, 2); // reversed operand order
    CHECK(!zero && !carry && !negative && reg[2] == 1);
    reg[2] = 0;
    one(0xd138, 2);
    CHECK(zero && !carry);
    reg[3] = 0x80800;
    one(0x0808c3f766ul, 5); // test bx,0x808
    CHECK(!zero && !carry && !negative && !overflow && reg[3] == 0x80800);
    reg[3] = 0x80000;
    one(0x0808c3f766ul, 5);
    CHECK(zero && reg[3] == 0x80000);
    one(0x0be3ba0ful, 4); // bt ebx,11
    CHECK(!carry);
    reg[3] = 2048;
    one(0x0be3ba0ful, 4);
    CHECK(carry && reg[3] == 2048);
    reg[1] = 0x80000001;
    one(0xe9d1, 2); // shr ecx,1
    CHECK(reg[1] == 0x40000000 && carry && overflow && !zero);
    reg[0] = 1;
    reg[2] = STACK;
    save(STACK, 4, 0x12345678u);
    one(0x0042248366ul, 5); // and word ptr [rdx+rax*2],0
    CHECK(zero && load(STACK, 4) == 0x5678);
    reg[0] = ~3ul;
    carry = zero = 1;
    one(0xd0f7, 2); // not eax
    CHECK(reg[0] == 3 && carry && zero);
    reg[0] = 3;
    one(0xf6c86b, 3); // imul ecx,eax,-10
    CHECK(reg[1] == (u32)-30 && !carry && !overflow);
    reg[0] = 0x80000000;
    one(0xffc86b, 3);
    CHECK(reg[1] == 0x80000000 && overflow && carry);
    reg[0] = 0x8000000000000000ul;
    reg[1] = -1;
    one(0xc1af0f48, 4); // imul rax,rcx
    CHECK(reg[0] == 0x8000000000000000ul && overflow && carry);
    reg[0] = -1;
    one(0x000180c06966ul, 5); // imul ax,ax,0x0180
    CHECK(reg[0] == (u64)-384 && !carry && !overflow);
    zero = carry = 1;
    reg[7] = 0x40000002;
    one(0x02e7c1, 3); // shl edi,2 in setup.exe
    CHECK(reg[7] == 8 && carry && !zero);
    reg[1] = 32;
    carry = zero = 1;
    one(0xefd3, 2); // shr edi,cl, masked count zero
    CHECK(reg[7] == 8 && carry && zero);
    reg[0] = 0x8000000000000001ul;
    one(0x3ff8c148, 4); // sar rax,63
    CHECK(reg[0] == ~0ul && !carry && negative);
    reg[0] = 0x8180;
    zero = 1;
    one(0xc4d0, 2); // rol ah,1
    CHECK(reg[0] == 0x380 && zero && overflow && carry);
    one(0x09d0c0, 3); // rcl al,9
    CHECK(reg[0] == 0x380 && zero && carry);
    one(0x01d8c0, 3); // rcr al,1
    CHECK(reg[0] == 0x3c0 && zero && !carry && !overflow);
    reg[0] = 0x8000;
    one(0x10f8c166, 4); // sar ax,16
    CHECK(reg[0] == 0xffff && carry && negative);
    reg[0] = STACK;
    reg[1] = 0xffffff7bu;
    save(STACK + 48, 4, 0x88);
    one(0x304823, 3); // and ecx,[rax+48] in DriverEntry
    CHECK(reg[1] == 8 && !zero && !carry && !overflow && !parity);
    one(0xc933, 2); // xor ecx,ecx
    CHECK(!reg[1] && zero && parity);
    one(0x30480b, 3); // or ecx,[rax+48]
    CHECK(reg[1] == 0x88 && !zero && parity);
    one(0x304821f0, 4); // lock and [rax+48],ecx
    CHECK(load(STACK + 48, 4) == 0x88);
    for (int sub = 0; sub < 2; sub++)
        for (int a = 0; a < 256; a++)
            for (int b = 0; b < 256; b++)
                for (int c = 0; c < 2; c++) {
                    carry = c;
                    u64 value = x64_alu(2 + sub, a, b, 1);
                    int wide = sub ? a - b - c : a + b + c;
                    int sa = a >= 128 ? a - 256 : a, sb = b >= 128 ? b - 256 : b;
                    int signed_sum = sub ? sa - sb - c : sa + sb + c;
                    CHECK(value == (u8)wide && carry == (wide < 0 || wide > 255));
                    CHECK(overflow == (signed_sum < -128 || signed_sum > 127));
                    CHECK(zero == !value && negative == (value >= 128));
                }
    reg[0] = ~0ul;
    carry = 1;
    one(0x000000001548ul, 6); // adc rax,0
    CHECK(!reg[0] && carry && zero && !overflow);
    one(0xff1c, 2); // sbb al,255 with a borrow
    CHECK(!reg[0] && carry && zero && !overflow);
    reg[0] = 0xabcd009f;
    reg[1] = 40;
    one(0xf1f6, 2); // div cl in the pointer hit test, AX -> AH:AL
    CHECK(reg[0] == 0xabcd2703 && !pending_trap);
    reg[7] = 0x101;
    one(0x01c7f640, 4); // test dil,1
    CHECK(!zero && !carry && !overflow && !parity && reg[7] == 0x101);
    reg[0] = 0x8000;
    one(0xdcf6, 2); // neg ah
    CHECK(reg[0] == 0x8000 && overflow && carry && negative);
    reg[1] = 0x80;
    one(0xe1f6, 2); // mul cl
    CHECK(!reg[0] && !overflow && !carry);
    reg[0] = 255;
    one(0xe9f6, 2); // imul cl
    CHECK(reg[0] == 128 && overflow && carry);
    reg[0] = 0xffed;
    reg[1] = 5;
    one(0xf9f6, 2); // idiv cl, -19 / 5 -> -3, -4
    CHECK(reg[0] == 0xfcfd);
    reg[0] = ~0ul;
    one(0x9866, 2); // cbw
    CHECK(reg[0] == ~0ul);
    one(0x98, 1); // cwde
    CHECK(reg[0] == 0xffffffffu);
    one(0x9848, 2); // cdqe
    CHECK(reg[0] == ~0ul);
    reg[2] = 0xfeed0000;
    one(0x9966, 2); // cwd
    CHECK(reg[2] == 0xfeedffff);
    one(0x99, 1); // cdq
    CHECK(reg[2] == 0xffffffffu);
    one(0x9948, 2); // cqo
    CHECK(reg[2] == ~0ul);
    reg[1] = 0;
    one(0xf1f7, 2); // zero divisor never writes a partial result
    CHECK(reg[2] == ~0ul && reg[0] == ~0ul && pending_trap == GuestDivide);
    pending_trap = 0;
    reg[0] = 1ul << 63;
    reg[1] = -1;
    one(0xf9f748, 3); // signed quotient overflow
    CHECK(pending_trap == GuestDivide && reg[2] == ~0ul && reg[0] == 1ul << 63);
    pending_trap = 0;
    reg[1] = 1;
    one(0xf9f748, 3); // signed lower bound fits
    CHECK(!pending_trap && !reg[2] && reg[0] == 1ul << 63);
    reg[1] = 0xfffffffffffffffful;
    one(0xe1f748, 3); // mul rcx
    CHECK(reg[2] == 0x7ffffffffffffffful && reg[0] == 1ul << 63 && carry && overflow);
    one(0xf1f748, 3); // div rcx, full 128-bit dividend
    CHECK(!pending_trap && !reg[2] && reg[0] == 1ul << 63);
    reg[0] = reg[2] = reg[1] = 0x1234;
    one(0xf1f766, 3);
    CHECK(pending_trap == GuestDivide && reg[2] == 0x1234 && reg[0] == 0x1234);
    pending_trap = 0;
    zero = carry = 1;
    arm = 1;
    arm_address();
    bitfields();
    literal_loads();
    variable_shifts();
    reg[30] = 0x140001048;
    one(0xd50320ff, 4); // XPACLRI is a HINT without FEAT_PAuth.
    CHECK(reg[30] == 0x140001048 && carry && zero);
    multiply_add();
    multiply_long();
    integer_divide();
    illegal_instructions();
    // The five low bit-index bits occupy 23:19, never the branch offset.
    for (unsigned bit = 0; bit < 64; bit++)
        for (unsigned nonzero = 0; nonzero < 2; nonzero++)
            for (unsigned present = 0; present < 2; present++) {
                pc = exe.va;
                reg[21] = present ? (1ul << bit) : ~(1ul << bit);
                u32 test = 0x36000015u | ((bit & 32u) << 26) | ((bit & 31u) << 19) |
                           (nonzero << 24) | (0x77u << 5);
                encode(exe.bytes, 4, test);
                step_arm();
                CHECK(pc == exe.va + (nonzero == present ? 0x1dc : 4));
            }
    reg[21] = STACK + 4;
    save(STACK, 4, 0x80000080u);
    one(0xb85fc2a0, 4); // ldur w0,[x21,#-4] in NTSTATUS lookup
    CHECK(reg[0] == 0x80000080u && reg[21] == STACK + 4);
    one(0xb89fc2a0, 4);
    CHECK(reg[0] == 0xffffffff80000080ul);
    reg[8] = STACK + 1;
    reg[7] = 0x80ff;
    one(0x78005107, 4); // sturh
    CHECK(load(STACK + 6, 2) == 0x80ff);
    one(0x389ff106, 4); // ldursb x6
    CHECK(reg[6] == (u64)-128);
    one(0x78c05102, 4); // ldursh w2
    CHECK(reg[2] == 0xffff80ff);
    reg[21] = 0x8000000000000001ul;
    reg[8] = ~0ul;
    one(0xea0802bf, 4); // tst x21,x8
    CHECK(!zero && negative && !carry && !overflow);
    reg[22] = 0x12345678fffffffful;
    one(0x53017ec9, 4); // lsr w9,w22,#1
    CHECK(reg[9] == 0x7fffffff);
    one(0x531f7922, 4); // lsl w2,w9,#1
    CHECK(reg[2] == 0xfffffffeu);
    reg[8] = 5;
    reg[9] = 10;
    one(0x6b08053f, 4); // cmp w9,w8,lsl #1
    CHECK(zero && carry);
    reg[11] = 9;
    one(0x8b0b050c, 4); // add x12,x8,x11,lsl #1
    CHECK(reg[12] == 23);
    reg[9] = 0xffffffff00000007ul;
    one(0x8b294509, 4); // add x9,x8,w9,uxtw #1
    CHECK(reg[9] == 19);
    arm = 0;
    counting();
    flag_instructions();
    string_transfer();
    structure_transfer();
    processor_instructions();
    quit(0);
}
