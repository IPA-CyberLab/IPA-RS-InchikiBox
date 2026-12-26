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
static void protect(void) {
    static u8 data[2 * Page];
    private_bytes = data;
    virtual_pages[0].protect = 4;
    virtual_pages[1].protect = 1;
    u64 boundary = VIRTUAL_BASE + Page;
    handler_count = 1;
    reg[0] = 0x9911;
    reg[2] = 0x6742;
    reg[1] = boundary;
    arm = 1;
    trap(0xb9400020, 4, 0, boundary);
    CHECK(reg[0] == 0x9911);
    reg[1] = boundary - 12;
    trap(0x29810820, 4, 1, boundary); // stp w0,w2,[x1,#8]!
    CHECK(reg[1] == boundary - 12 && load(boundary - 4, 4) == 0);
    reg[1] = boundary - 4;
    trap(0x28c10820, 4, 0, boundary); // ldp w0,w2,[x1],#8
    CHECK(reg[1] == boundary - 4 && reg[2] == 0x6742 && reg[0] == 0x9911);
    trap(0x3d800021, 4, 1, boundary);
    CHECK(load(boundary - 4, 4) == 0);
    pc = VIRTUAL_BASE;
    step_arm();
    CHECK(pending_trap == GuestAccess && access_parameters[0] == 8 && access_parameters[1] == pc);
    pending_trap = 0;
    arm = 0;
    reg[3] = boundary - 2;
    trap(0x0389, 2, 1, boundary);
    CHECK(load(boundary - 2, 2) == 0);
    trap(0x036348, 3, 0, boundary); // movsxd rax,dword ptr [rbx]
    CHECK(reg[0] == 0x9911);
    reg[3] = boundary - 4;
    save(boundary - 4, 4, 0x80000002);
    one(0x0b634c, 3); // movsxd r9,dword ptr [rbx]
    CHECK(reg[9] == 0xffffffff80000002ul);
    virtual_pages[1].protect = 2;
    reg[3] = boundary;
    zero = carry = overflow = 1;
    trap(0x03c10ff0, 4, 1, boundary); // lock xadd [rbx],eax
    CHECK(reg[0] == 0x9911 && zero && carry && overflow && load(boundary, 4) == 0);
    trap(0x0b7f0ff3, 4, 1, boundary); // movdqu [rbx],xmm1
    reg[4] = STACK;
    trap(0x000c448b, 4, 0, reg[4] + reg[1]); // mov eax,[rsp+rcx]
    reg[4] = boundary + 8;
    trap(0x50, 1, 1, boundary);
    CHECK(reg[4] == boundary + 8);
    pc = exe.va + Page - 1;
    exe.bytes[Page - 1] = 0xb8; // MOV EAX,imm32 with inaccessible immediate
    step_x64();
    CHECK(pending_trap == GuestAccess && access_parameters[0] == 8 &&
          access_parameters[1] == exe.va + Page);
    CHECK(reg[0] == 0x9911);
}
static void shuffle(void) {
    encode(vectors[0], 8, 0x8000000500000004ul);
    encode(vectors[0] + 8, 8, 0x8000000700000006ul);
    encode(vectors[1], 8, 0x0000000180000000ul);
    encode(vectors[1] + 8, 8, 0x0000000300000002ul);
    one(0xc86c0f66, 4); // punpcklqdq xmm1,xmm0
    CHECK(decode(vectors[1], 8) == 0x0000000180000000ul &&
          decode(vectors[1] + 8, 8) == 0x8000000500000004ul);
    one(0xddc1c60f, 4); // shufps xmm0,xmm1,0xdd
    CHECK(decode(vectors[0], 8) == 0x8000000780000005ul &&
          decode(vectors[0] + 8, 8) == 0x8000000500000001ul);
    reg[0] = ~0ul;
    one(0xc0500f, 3); // movmskps eax,xmm0
    CHECK(reg[0] == 11);
    one(0xc0500f66, 4); // movmskpd eax,xmm0
    CHECK(reg[0] == 3);
    one(0xc0d70f66, 4); // pmovmskb eax,xmm0
    CHECK(reg[0] == 0x8088);
    one(0xc06d0f66, 4); // punpckhqdq xmm0,xmm0
    CHECK(decode(vectors[0], 8) == 0x8000000500000001ul &&
          decode(vectors[0] + 8, 8) == decode(vectors[0], 8));
    one(0x01c9c60f66ul, 5); // shufpd xmm1,xmm1,1
    CHECK(decode(vectors[1], 8) == 0x8000000500000004ul &&
          decode(vectors[1] + 8, 8) == 0x0000000180000000ul);
    one(0xc1600f66, 4); // punpcklbw xmm0,xmm1
    CHECK(decode(vectors[0], 8) == 0x401 && decode(vectors[0] + 8, 8) == 0x8080000000000505ul);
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
    shuffle();
    arm = 1;
    // The raster PE swaps the two 32-bit VirtualQuery fields in place.
    encode(vectors[0], 8, 0x0706050403020100ul);
    encode(vectors[0] + 8, 8, ~0ul);
    one(0x0ea00800, 4); // rev64 v0.2s, v0.2s
    CHECK(decode(vectors[0], 8) == 0x0302010007060504ul && !decode(vectors[0] + 8, 8));
    for (unsigned i = 0; i < 16; i++)
        vectors[0][i] = vectors[2][i] = i;
    one(0x4e600800, 4); // rev64 v0.8h, v0.8h
    CHECK(decode(vectors[0], 8) == 0x0100030205040706ul &&
          decode(vectors[0] + 8, 8) == 0x09080b0a0d0c0f0eul);
    one(0x6e200841, 4); // rev32 v1.16b, v2.16b
    CHECK(decode(vectors[1], 8) == 0x0405060700010203ul &&
          decode(vectors[1] + 8, 8) == 0x0c0d0e0f08090a0bul);
    one(0x4e201841, 4); // rev16 v1.16b, v2.16b
    CHECK(decode(vectors[1], 8) == 0x0607040502030001ul &&
          decode(vectors[1] + 8, 8) == 0x0e0f0c0d0a0b0809ul);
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
    reg[31] = STACK;
    encode(vectors[1] + 8, 8, 0xdeadbeeful);
    one(0xad0307e1, 4); // stp q1,q1,[sp,#96] in redirect's STARTUPINFO
    CHECK(load(STACK + 96, 8) == 0x0a09080706050403ul && load(STACK + 120, 8) == 0xdeadbeeful);
    one(0xad4317e4, 4);
    CHECK(decode(vectors[4] + 8, 8) == 0xdeadbeeful &&
          decode(vectors[5], 8) == load(STACK + 96, 8));
    reg[8] = STACK + 80;
    one(0x2dbe8901, 4); // stp s1,s2,[x8,#-12]!
    CHECK(reg[8] == STACK + 68 && load(STACK + 72, 4) == 0x03020100u);
    one(0x2cc19504, 4); // ldp s4,s5,[x8],#12
    CHECK(reg[8] == STACK + 80 && decode(vectors[4], 8) == 0x06050403u &&
          !decode(vectors[4] + 8, 8) && decode(vectors[5], 8) == 0x03020100u);
    one(0x6c008901, 4); // stnp d1,d2,[x8,#8]
    one(0x6c409504, 4);
    CHECK(reg[8] == STACK + 80 && decode(vectors[5], 8) == 0x0706050403020100ul &&
          decode(vectors[4], 8) == 0x0a09080706050403ul && !decode(vectors[4] + 8, 8));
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
    // Byte comparison in the anonymous pipe reader, including d == n.
    encode(vectors[0], 8, 0x0080ff01672c65e5ul);
    one(0x2f08a400, 4); // ushll v0.8h,v0.8b,#0
    CHECK(decode(vectors[0], 8) == 0x0067002c006500e5ul);
    CHECK(decode(vectors[0] + 8, 8) == 0x0000008000ff0001ul);
    one(0x0e212800, 4); // xtn v0.8b,v0.8h
    CHECK(decode(vectors[0], 8) == 0x0080ff01672c65e5ul && !decode(vectors[0] + 8, 8));
    one(0x1e260008, 4);
    CHECK(reg[8] == 0x672c65e5);
    encode(vectors[1], 8, 0x00007fffffff8000ul);
    one(0x0f15a422, 4); // sshll v2.4s,v1.4h,#5
    CHECK(decode(vectors[2], 8) == 0xffffffe0fff00000ul && decode(vectors[2] + 8, 8) == 0xfffe0);
    one(0x0e612847, 4); // xtn v7.4h,v2.4s
    CHECK(decode(vectors[7], 8) == 0x0000ffe0ffe00000ul && !decode(vectors[7] + 8, 8));
    encode(vectors[1] + 8, 8, 0x00000001fffffffful);
    one(0x4f3fa421, 4); // sshll2 v1.2d,v1.4s,#31
    CHECK(decode(vectors[1], 8) == 0xffffffff80000000ul &&
          decode(vectors[1] + 8, 8) == 0x80000000ul);
    encode(vectors[4] + 8, 8, 0xfe07060504030201ul);
    one(0x6f0ca487, 4); // ushll2 v7.8h,v4.16b,#4
    CHECK(decode(vectors[7] + 8, 8) == 0x0fe0007000600050ul);
    encode(vectors[0], 8, 0xefcdab8967452301ul);
    encode(vectors[0] + 8, 8, 0x2468ace013579bdf);
    one(0x4e212800, 4); // xtn2 v0.16b,v0.8h
    CHECK(decode(vectors[0], 8) == 0xefcdab8967452301ul &&
          decode(vectors[0] + 8, 8) == 0x68e057dfcd894501ul);
    for (unsigned i = 0; i < 4; i++) {
        encode(vectors[0] + 4 * i, 4, i);
        encode(vectors[1] + 4 * i, 4, i == 3 ? 99 : i);
    }
    one(0x6ea18c00, 4); // cmeq v0.4s,v0.4s,v1.4s
    CHECK(decode(vectors[0], 8) == ~0ul && decode(vectors[0] + 8, 8) == 0xffffffffu);
    one(0x6e205800, 4); // mvn v0.16b,v0.16b
    CHECK(!decode(vectors[0], 8) && decode(vectors[0] + 8, 8) == 0xffffffff00000000ul);
    one(0x0e612800, 4);
    one(0x2e70a800, 4); // umaxv h0,v0.4h
    CHECK(decode(vectors[0], 8) == 0xffff && !decode(vectors[0] + 8, 8));
    one(0x4e30a801, 4); // smaxv b1,v0.16b
    CHECK(!decode(vectors[1], 8) && !decode(vectors[1] + 8, 8));
    one(0x4e71a801, 4); // sminv h1,v0.8h
    CHECK(decode(vectors[1], 8) == 0xffff);
    encode(vectors[3], 8, 0x100000002ul);
    encode(vectors[3] + 8, 8, 0x80000000fffffffful);
    one(0x6eb1a862, 4); // uminv s2,v3.4s
    CHECK(decode(vectors[2], 8) == 1 && !decode(vectors[2] + 8, 8));
    one(0x4eb1b863, 4); // addv s3,v3.4s
    CHECK(decode(vectors[3], 8) == 0x80000002u && !decode(vectors[3] + 8, 8));
    protect();
    quit(0);
}
