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
static void trap(u64 bits, unsigned bytes, u64 code, u64 addr) {
    pc = exe.va;
    encode(exe.bytes, bytes, bits);
    if (arm)
        step_arm();
    else
        step_x64();
    CHECK(pending_trap == GuestAccess && access_parameters[0] == code &&
          access_parameters[1] == addr);
    pending_trap = 0;
}
// Preserve non-ZF flags, handle equal high or low halves independently and
// use the old address and register pair even when an input aliases the base.
static void x86_pair(void) {
    arm = 0;
    carry = negative = overflow = parity = 1;
    reg[8] = STACK;
    save(STACK, 8, 18);
    save(STACK + 8, 8, 77);
    reg[0] = 18;
    reg[2] = 9;
    reg[3] = 0x8172837465362718ul;
    reg[1] = 0x1000200030004000ul;
    one(0x08c70f49f0ul, 5); // lock cmpxchg16b [r8]
    CHECK(!zero && reg[0] == 18 && reg[2] == 77 && load(STACK, 8) == 18 &&
          load(STACK + 8, 8) == 77);
    one(0x08c70f49f0ul, 5);
    CHECK(zero && carry && negative && overflow && parity && load(STACK, 8) == reg[3] &&
          load(STACK + 8, 8) == reg[1] && reg[2] == 77 && reg[0] == 18);
    reg[0] = reg[2] = ~0ul;
    one(0x08c70f41ul, 4); // cmpxchg8b [r8]
    CHECK(!zero && reg[0] == 0x65362718 && reg[2] == 0x81728374);
    one(0x08c70f41ul, 4);
    CHECK(zero && load(STACK, 8) == 0x3000400065362718ul);
    reg[0] = 0x8801ul;
    save(STACK, 4, 0xbaff);
    one(0x00c00f41f0ul, 5); // lock xadd [r8],al
    CHECK(zero && carry && reg[0] == 0x88ff && load(STACK, 4) == 0xba00);
    reg[0] = 0x10002;
    one(0x00c10f41f066ul, 6); // 66 f0 lock xadd [r8],ax
    CHECK(!zero && reg[0] == 0x1ba00 && load(STACK, 4) == 0xba02);
    reg[3] = STACK;
    one(0x23c00ff0, 4); // lock xadd [rbx],ah
    CHECK(reg[0] == 0x10200 && load(STACK, 4) == 0xbabc);
    reg[0] = 0xabcd0102;
    reg[1] = 0x8191;
    one(0x0bb00ff0, 4); // lock cmpxchg [rbx],cl
    CHECK(!zero && reg[0] == 0xabcd01bc && load(STACK, 4) == 0xbabc);
    one(0x0bb00ff0, 4);
    CHECK(zero && reg[0] == 0xabcd01bc && load(STACK, 4) == 0xba91);
    one(0x0bb10f66f0ul, 5);
    CHECK(!zero && reg[0] == 0xabcdba91);
    one(0x0bb10f66f0ul, 5);
    CHECK(zero && load(STACK, 4) == 0x8191);
    reg[0] = 0xabcdba7f;
    one(0x0386, 2); // xchg [rbx],al
    CHECK(reg[0] == 0xabcdba91 && load(STACK, 4) == 0x817f);
}
static void arm_compare(void) {
    arm = 1;
    reg[7] = STACK;
    reg[2] = 18;
    reg[3] = 9;
    reg[4] = 0x1122334455667788ul;
    reg[5] = 0xfffedddcbbba9998ul;
    save(STACK, 8, 18);
    save(STACK + 8, 8, 77);
    one(0x4862fce4, 4); // caspal x2,x3,x4,x5,[x7]
    CHECK(reg[2] == 18 && reg[3] == 77 && load(STACK, 8) == 18 && load(STACK + 8, 8) == 77);
    one(0x4862fce4, 4);
    CHECK(load(STACK, 8) == reg[4] && load(STACK + 8, 8) == reg[5]);
    one(0x08227ce4, 4); // casp w2,w3,w4,w5,[x7]
    CHECK(reg[2] == 0x55667788 && reg[3] == 0x11223344);
    one(0x08227ce4, 4);
    CHECK(load(STACK, 8) == 0xbbba999855667788ul);
    for (unsigned shift = 0; shift < 4; shift++) {
        unsigned width = 1u << shift;
        reg[2] = ~0ul;
        reg[4] = 123;
        save(STACK, 8, 0x8070605040302010ul);
        u32 op = 0x08a27ce4u | shift << 30 | ((shift & 1) << 22) | ((shift & 2) << 14);
        one(op, 4);
        CHECK(reg[2] == (0x8070605040302010ul & mask(width)) &&
              load(STACK, 8) == 0x8070605040302010ul);
        one(op, 4);
        CHECK(load(STACK, 8) == ((0x8070605040302010ul & ~mask(width)) | 123));
    }
    reg[7] = STACK;
    one(0xc8e7fce4, 4); // casal x7,x4,[x7]
    CHECK(reg[7] == 123 && load(STACK, 8) == 123);
}
static void arm_exchange(void) {
    arm = 1;
    reg[7] = STACK;
    for (unsigned shift = 0; shift < 4; shift++) {
        unsigned width = 1u << shift;
        u64 msb = 1ul << (8 * width - 1), old = msb + 3;
        u64 want[] = {msb + 9, msb + 1, msb + 5, msb + 7, 6, old, old, 6, 6};
        for (unsigned kind = 0; kind < 9; kind++) {
            for (unsigned order = 0; order < 4; order++) {
                u32 op = 0x382200e4u | shift << 30 | order << 22 | kind << 12;
                reg[2] = ~mask(width) | 6;
                reg[4] = ~0ul;
                save(STACK, 8, ~mask(width) | old);
                one(op, 4);
                CHECK(reg[4] == old && load(STACK, 8) == (~mask(width) | want[kind]));
            }
        }
    }
    reg[2] = 7;
    save(STACK, 8, 0xffffffff0000fffeul);
    one(0x786200ff, 4); // staddlh w2,[x7]
    CHECK(load(STACK, 4) == 5);
    one(0xb8e200e2, 4); // ldaddal w2,w2,[x7]
    CHECK(reg[2] == 5 && load(STACK, 4) == 12);
    one(0xf8e280e7, 4); // swpal x2,x7,[x7]
    CHECK(reg[7] == 0xffffffff0000000cul && load(STACK, 8) == 5);
}
static void arm_exclusive(void) {
    reg[7] = STACK;
    save(STACK, 8, 0x200000001ul);
    save(STACK + 8, 8, 2);
    one(0xc87f8ce2, 4); // ldaxp x2,x3,[x7]
    CHECK(reg[2] == 0x200000001ul && reg[3] == 2 && exclusive_bytes == 16);
    save(STACK + 15, 1, 0);
    one(0xc8248ce2, 4); // stlxp w4,x2,x3,[x7]
    CHECK(reg[4] == 1 && !exclusive_bytes);
    one(0x887f0ce2, 4); // ldxp w2,w3,[x7]
    CHECK(reg[2] == 1 && reg[3] == 2 && exclusive_bytes == 8);
    reg[2] = 7;
    reg[3] = 8;
    one(0x88240ce2, 4); // stxp w4,w2,w3,[x7]
    CHECK(!reg[4] && load(STACK, 8) == 0x800000007ul && !exclusive_bytes);
}
static void permissions(void) {
    static u8 data[Page];
    private_bytes = data;
    virtual_pages[0].protect = 2;
    handler_count = 1;
    reg[8] = reg[7] = VIRTUAL_BASE;
    reg[2] = reg[0] = 43;
    reg[4] = 44;
    reg[3] = 45;
    arm = 0;
    zero = 1;
    trap(0x08c70f49f0ul, 5, 1, VIRTUAL_BASE);
    CHECK(zero && reg[0] == 43 && reg[2] == 43);
    arm = 1;
    trap(0x4862fce4, 4, 1, VIRTUAL_BASE);
    trap(0xb8e200e4, 4, 1, VIRTUAL_BASE);
    CHECK(reg[2] == 43 && reg[4] == 44 && reg[3] == 45 && load(VIRTUAL_BASE, 8) == 0);
}
void boot(void) {
    static u8 code[Page];
    exe.bytes = code;
    exe.va = 0x10000;
    exe.modes[0] = R | X;
    x86_pair();
    arm_compare();
    arm_exchange();
    arm_exclusive();
    permissions();
    quit(0);
}
