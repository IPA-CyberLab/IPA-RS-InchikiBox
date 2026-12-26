// Partial prologues, bodies and partial epilogues. Synthetic stack slots
// make it possible to test each instruction boundary without host signals.
#include "../src/linux.h"
#include "../src/bytes.h"
static _Noreturn void fail(const char *why, u64 arg) {
    (void)arg;
    unsigned n = 0;
    while (why[n])
        n++;
    call(Write, 2, why, n);
    quit(254);
}
#include "../src/memory.h"
#include "../src/apis.h"
#include "../src/flags.h"
#include "../src/context.h"
#include "../src/unwind.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
static u8 image[Page * 2], context[X64ContextBytes];
static const u64 original = STACK + 1024, ip = 0x11000;
static void check(unsigned pos, u64 sp) {
    capture_context(context, ip + pos, sp);
    unwind_context(&exe, ip + pos, exe.va + 256, context);
    CHECK(decode(context + ctx_sp(), 8) == original);
    CHECK(decode(context + ctx_pc(), 8) == 0x12345);
}
void boot(void) {
    exe.bytes = image;
    exe.va = 0x10000;
    exe.modes[0] = R;
    exe.modes[1] = R | X;
    encode(image + 256, 4, 4096);
    encode(image + 260, 4, 4096 + 32);
    encode(image + 264, 4, 512);
    memcpy(image + 512, (u8[]){1, 5, 2, 0, 5, 0x32, 1, 0x30}, 8);
    memcpy(image + 4096 + 26, (u8[]){0x48, 0x83, 0xc4, 0x20, 0x5b, 0xc3}, 6);
    prepare_functions(&exe, 256, 12);
    CHECK(!lookup_entry(&exe, ip - 1) && lookup_entry(&exe, ip) == exe.va + 256);
    CHECK(lookup_entry(&exe, ip + 31) && !lookup_entry(&exe, ip + 32));
    save(original - 8, 8, 0x12345);
    save(original - 16, 8, 0x6789);
    check(0, original - 8);
    CHECK(!decode(context + ctx_gpr(3), 8));
    check(1, original - 16);
    CHECK(decode(context + ctx_gpr(3), 8) == 0x6789);
    check(5, original - 48);
    check(26, original - 48);
    check(30, original - 16);
    check(31, original - 8);
    arm = 1;
    // 12 instructions, x19,x20 and lr, 64-byte frame.
    encode(image + 260, 4, 1 | (12 << 2) | (2 << 16) | (1 << 21) | (4 << 23));
    prepare_functions(&exe, 256, 8);
    reg[30] = 0x12345;
    save(original - 32, 8, 19);
    save(original - 24, 8, 20);
    save(original - 16, 8, 0x12345);
    check(0, original);
    check(4, original - 32);
    CHECK(decode(context + ctx_gpr(20), 8) == 20);
    reg[30] = 0x77777;
    check(8, original - 32);
    check(12, original - 64);
    check(32, original - 64);
    check(36, original - 32);
    reg[30] = 0x12345;
    check(40, original - 32);
    check(44, original);
    quit(0);
}
