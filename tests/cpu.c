#include "../src/linux.h"
static _Noreturn void fail(const char *s, u64 x) {
    (void)s;
    (void)x;
    quit(254);
}
#include "../src/memory.h"
#include "../src/nt.h"
#include "../src/flags.h"
#include "../src/arm.h"
#include "../src/x64.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
void boot(void) {
    static u8 bytes[2 * Page];
    exe.bytes = bytes;
    exe.va = 0x10000;
    exe.modes[0] = R | X;
    arm = 1;
    for (unsigned nz = 0; nz < 2; nz++)
        for (unsigned value = 0; value < 2; value++) {
            pc = fault_pc = exe.va;
            reg[0] = value;
            encode(exe.bytes, 4, 0x34000040 | (nz << 24)); // cb[z/nz] w0, +8
            step_arm();
            CHECK(pc == exe.va + (nz == value ? 8 : 4));
        }
    pc = exe.va;
    reg[8] = 3;
    reg[22] = 0;
    encode(exe.bytes, 4, 0x0b160116); // add w22,w8,w22
    step_arm();
    CHECK(reg[22] == 3);
    pc = exe.va;
    reg[31] = STACK + StackSize;
    reg[30] = 0x12345678;
    encode(exe.bytes, 4, 0xf81f0ffe); // str x30,[sp,#-16]!
    step_arm();
    CHECK(reg[31] == STACK + StackSize - 16 && load(reg[31], 8) == reg[30]);
    pc = exe.va;
    reg[8] = 0xdeadbeefUL;
    encode(exe.bytes, 4, 0x290123ff); // stp wzr,w8,[sp,#8]
    step_arm();
    CHECK(load(reg[31] + 8, 8) == 0xdeadbeef00000000ul);
    pc = exe.va;
    encode(exe.bytes, 4, 0x294127e8); // ldp w8,w9,[sp,#8]
    step_arm();
    CHECK(!reg[8] && reg[9] == 0xdeadbeef);
    CHECK(arithmetic(0, 1, 4, 1, 1) == 0xffffffff && !carry && negative);
    CHECK(arithmetic(0x7fffffff, 1, 4, 0, 1) == 0x80000000 && overflow);
    pc = exe.va;
    reg[8] = reg[9] = 0x672c65e5;
    zero = 1;
    encode(exe.bytes, 4, 0x7a480120); // ccmp w9,w8,#0,eq
    step_arm();
    CHECK(zero && carry);
    zero = 0;
    pc = exe.va;
    step_arm();
    CHECK(!zero && !negative && !overflow && !carry);
    pc = exe.va;
    reg[0] = ~0ul;
    encode(exe.bytes, 4, 0x12003c08);
    step_arm();
    CHECK(reg[8] == 65535);
    pc = exe.va;
    reg[31] = STACK;
    save(STACK + 48, 8, 0x123456789abcdef0ul);
    encode(exe.bytes, 4, 0xfd401be0);
    encode(exe.bytes + 4, 4, 0x9e660008);
    step_arm();
    step_arm();
    CHECK(reg[8] == 0x123456789abcdef0ul);
    arm = 0;
    CHECK(arithmetic(0, 1, 4, 1, 1) == 0xffffffff && carry && negative);
    CHECK(arithmetic(255, 1, 1, 0, 1) == 0 && zero && carry && parity);
    pc = exe.va;
    reg[0] = ~0ul;
    encode(exe.bytes, 2, 0xc031); // xor eax,eax
    step_x64();
    CHECK(!reg[0] && zero && !carry && !overflow);
    pc = exe.va;
    reg[0] = 258;
    encode(exe.bytes, 5, 0x1023d); // cmp eax, WAIT_TIMEOUT
    step_x64();
    CHECK(zero && !carry && reg[0] == 258);
    pc = exe.va;
    reg[0] = 0xff000411;
    encode(exe.bytes, 4, 0x04113d66);
    step_x64();
    CHECK(zero);
    pc = exe.va;
    reg[4] = STACK;
    encode(exe.bytes, 3, 0xc0570f);
    encode(exe.bytes + 3, 5, 0x302444110ful);
    step_x64();
    step_x64();
    CHECK(!load(STACK + 48, 8) && !load(STACK + 56, 8));
    exe.modes[1] = R | W;
    encode(exe.bytes + Page - 2, 4, 0x78563412);
    CHECK(load(exe.va + Page - 2, 4) == 0x78563412);
    save(exe.va + Page + 3, 8, ~0ul);
    CHECK(load(exe.va + Page + 3, 8) == ~0ul);
    CHECK(check_stream(4, 1) && check_stream(8, 0) && check_stream(12, 0));
    CHECK(!check_stream(8, 1) && last_error == AccessDenied);
    CHECK(close_handle(4) && !close_handle(4) && last_error == InvalidHandle);
    CHECK(!check_stream(4, 1) && !check_stream(~0ul, 0));
    quit(0);
}
