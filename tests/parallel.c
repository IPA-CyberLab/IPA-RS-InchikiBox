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
            quit(__LINE__);                                                                        \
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
void boot(void) {
    static u8 code[Page];
    exe.bytes = code;
    exe.va = 0x10000;
    exe.modes[0] = R | X;
    reg[3] = STACK;
    reg[1] = 1;
    save(STACK, 8, 0xffffffff);
    one(0x0bc10ff0, 4); // lock xadd [rbx],ecx
    CHECK(reg[1] == 0xffffffff && zero && carry && load(STACK, 8) == 0);
    reg[0] = 1;
    reg[6] = 0x123456789ul;
    one(0x33b10f48f0ul, 5); // lock cmpxchg [rbx],rsi
    CHECK(!zero && reg[0] == 0 && load(STACK, 8) == 0);
    one(0x33b10f48f0ul, 5);
    CHECK(zero && load(STACK, 8) == reg[6]);
    one(0x0387, 2);
    CHECK(reg[0] == 0x23456789 && load(STACK, 8) == 0x100000000ul);
    one(0x03fff0, 3); // lock inc dword ptr [rbx]
    CHECK(load(STACK, 4) == 1 && !zero);
    one(0xf0ae0f, 3);
    for (unsigned i = 0; i < 4; i++) {
        save(STACK + 4 * i, 4, i + 1);
        encode(vectors[0] + 4 * i, 4, 0xffffffffu);
    }
    one(0x0b6f0f66, 4); // movdqa
    one(0xc1fe0f66, 4); // paddd
    for (unsigned i = 0; i < 4; i++)
        CHECK(decode(vectors[0] + i * 4, 4) == i);
    one(0xc1ef0f66, 4);
    CHECK(decode(vectors[0] + 12, 4) == 7);
    one(0x1bc9700f66ul, 5); // in-place pshufd
    one(0x014b7f0ff3ul, 5); // unaligned movdqu
    for (unsigned i = 0; i < 4; i++)
        CHECK(load(STACK + 1 + 4 * i, 4) == 4 - i);
    arm = 1;
    one(0x6f00e400, 4); // movi v0.2d, #0 in STARTUPINFOW initialization
    CHECK(!decode(vectors[0], 8) && !decode(vectors[0] + 8, 8));
    one(0x6f05e443, 4);
    CHECK(decode(vectors[3], 8) == 0xff00ff000000ff00ul &&
          decode(vectors[3] + 8, 8) == 0xff00ff000000ff00ul);
    one(0x2f04e747, 4);
    CHECK(decode(vectors[7], 8) == 0xff0000ffff00ff00ul && !decode(vectors[7] + 8, 8));
    one(0x4f02e5a4, 4);
    CHECK(decode(vectors[4] + 8, 8) == 0x4d4d4d4d4d4d4d4dul);
    one(0x4f02a426, 4);
    CHECK(decode(vectors[6] + 8, 8) == 0x4100410041004100ul);
    one(0x4f074649, 4);
    CHECK(decode(vectors[9], 8) == 0x00f2000000f20000ul);
    one(0x0f01d4a2, 4);
    CHECK(decode(vectors[2], 8) == 0x0025ffff0025fffful && !decode(vectors[2] + 8, 8));
    one(0x6f002440, 4); // mvni
    CHECK(decode(vectors[0], 4) == 0xfffffdffu);
    one(0x4f003440, 4); // orr
    CHECK(decode(vectors[0], 4) == 0xffffffffu);
    one(0x6f001420, 4); // bic
    CHECK(decode(vectors[0] + 12, 4) == 0xfffffffeu);
    one(0x6f00c461, 4);
    CHECK(decode(vectors[1], 4) == 0xfffffc00u);
    encode(vectors[0], 8, 0x1234);
    encode(vectors[0] + 8, 8, 0x5678);
    one(0x6e004000, 4); // EXT swaps thread and process in the wait array
    CHECK(decode(vectors[0], 8) == 0x5678 && decode(vectors[0] + 8, 8) == 0x1234);
    encode(vectors[2], 8, 0x0706050403020100ul);
    encode(vectors[1], 8, 0x0f0e0d0c0b0a0908ul);
    one(0x2e011841, 4);
    CHECK(decode(vectors[1], 8) == 0x0a09080706050403ul && !decode(vectors[1] + 8, 8));
    reg[8] = STACK;
    reg[9] = 0x101;
    one(0x889ffd09, 4); // stlr
    one(0x88dffd0a, 4); // ldar
    CHECK(reg[10] == 0x101);
    one(0xd5033bbf, 4);
    save(STACK, 8, 5);
    one(0xc85ffd09, 4); // ldaxr
    CHECK(reg[9] == 5);
    one(0xc80bfd0a, 4); // stlxr
    CHECK(!reg[11] && load(STACK, 8) == 0x101);
    reg[10] = 42;
    one(0xc80bfd0a, 4);
    CHECK(reg[11] == 1 && load(STACK, 8) == 0x101);
    one(0x885f7d09, 4);
    one(0xd5033f5f, 4); // clrex
    one(0x880b7d0a, 4);
    CHECK(reg[11] == 1 && load(STACK, 4) == 0x101);
    one(0x885f7d09, 4);
    save(STACK + 1, 1, 0); // overlapping write invalidates reservation
    one(0x880b7d0a, 4);
    CHECK(reg[11] == 1 && load(STACK, 4) == 1);
    one(0x885f7d09, 4);
    one(0x880b7d0a, 4);
    CHECK(!reg[11] && load(STACK, 4) == 42);
    for (unsigned i = 0; i < 4; i++) {
        save(STACK + 4 * i, 4, 0xffffffff);
        encode(vectors[2] + 4 * i, 4, i + 1);
        encode(vectors[3] + 4 * i, 4, 0x70000000);
    }
    one(0x3dc00100, 4);
    one(0x4ea28401, 4);
    one(0x3d800501, 4);
    for (unsigned i = 0; i < 4; i++)
        CHECK(load(STACK + 16 + 4 * i, 4) == i);
    one(0x6e231c20, 4);
    one(0x0e143c09, 4);
    CHECK(reg[9] == 0x70000002ul);
    one(0x2e221c00, 4); // clear upper half on 64-bit vector operation
    CHECK(!decode(vectors[0] + 8, 8));
    reg[19] = STACK + 64;
    encode(vectors[0], 8, 0x100000004ul);
    encode(vectors[0] + 8, 8, 0x87654321ul);
    one(0xfc004260, 4); // stur d0,[x19,#4] updates two SERVICE_STATUS fields
    CHECK(load(STACK + 68, 4) == 4 && load(STACK + 72, 4) == 1 && load(STACK + 76, 4) == 0);
    reg[19] += 8;
    one(0xfc5fc261, 4); // ldur d1,[x19,#-4]
    CHECK(decode(vectors[1], 8) == 0x100000004ul && !decode(vectors[1] + 8, 8));
    one(0x3c9f0260, 4);
    one(0x3cdf0264, 4);
    CHECK(reg[19] == STACK + 72 && decode(vectors[4] + 8, 8) == 0x87654321ul);
    quit(0);
}
