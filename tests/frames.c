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
static void pointers(unsigned pos, u64 sp) {
    u64 out = STACK + 4096, slots = STACK + 6144;
    capture_context(access_at(out, context_bytes(), W), ip + pos, sp);
    memset(access_at(slots, 256, W), 0xff, 256);
    u64 args[] = {1, exe.va, ip + pos, exe.va + 256, out, STACK, STACK + 8, slots};
    CHECK(!unwind_api(ApiRtlVirtualUnwind, args));
    CHECK(load(out + ctx_sp(), 8) == original);
    CHECK(load(out + ctx_pc(), 8) == 0x12345);
    if (arm) {
        CHECK(load(slots, 8) == original - 32 && load(slots + 8, 8) == original - 24);
        CHECK(load(slots + 88, 8) == original - 16);
        CHECK(load(slots + 16, 8) == ~0ul && load(slots + 160, 8) == ~0ul);
    } else {
        CHECK(load(slots + 19 * 8, 8) == original - 16);
        CHECK(load(slots + 18 * 8, 8) == ~0ul && load(slots + 20 * 8, 8) == ~0ul);
    }
}
void boot(void) {
    FunctionBudget budget = {0};
    exe.bytes = image;
    exe.va = 0x10000;
    exe.modes[0] = R;
    exe.modes[1] = R | X;
    encode(image + 256, 4, 4096);
    encode(image + 260, 4, 4096 + 32);
    encode(image + 264, 4, 512);
    memcpy(image + 512, (u8[]){1, 5, 2, 0, 5, 0x32, 1, 0x30}, 8);
    memcpy(image + 4096 + 26, (u8[]){0x48, 0x83, 0xc4, 0x20, 0x5b, 0xc3}, 6);
    prepare_functions(&exe, 256, 12, &budget);
    CHECK(!lookup_entry(&exe, ip - 1) && lookup_entry(&exe, ip) == exe.va + 256);
    CHECK(lookup_entry(&exe, ip + 31) && !lookup_entry(&exe, ip + 32));
    save(original - 8, 8, 0x12345);
    save(original - 16, 8, 0x6789);
    check(0, original - 8);
    CHECK(!decode(context + ctx_gpr(3), 8));
    check(1, original - 16);
    CHECK(decode(context + ctx_gpr(3), 8) == 0x6789);
    check(5, original - 48);
    pointers(5, original - 48);
    check(26, original - 48);
    check(30, original - 16);
    check(31, original - 8);
    // RET imm16 first reads the caller PC and then releases extra bytes.
    // The walker may start at ADD, the POP or the RET itself.
    memcpy(image + 4096 + 24, (u8[]){0x48, 0x83, 0xc4, 0x20, 0x5b, 0xc2, 16, 0}, 8);
    for (unsigned i = 0; i < 3; ++i) {
        u64 address = ip + (i ? 27 + i : 24);
        capture_context(context, address, original - (i == 0 ? 48 : i == 1 ? 16 : 8));
        unwind_context(&exe, address, exe.va + 256, context);
        CHECK(decode(context + ctx_sp(), 8) == original + 16);
        CHECK(decode(context + ctx_pc(), 8) == 0x12345);
    }
    UnwindPlan truncated = {.body = 1};
    x64_epilogue(image + 4096 + 29, 2, &truncated);
    CHECK(truncated.body && !truncated.return_bytes);
    // A fixed allocation of 56 bytes with RBP pointing 48 bytes into
    // the frame. The current RSP has moved and must not determine it.
    for (unsigned i = 0; i < 2; i++) {
        FunctionBudget separate = {0};
        memcpy(image + 512, (u8[]){1, 9, 2, 0x35, 9, i ? 0x33 : 3, 4, 0x62}, 8);
        prepare_functions(&exe, 256, 12, &separate);
        reg[5] = original - 16;
        check(9, original - 96);
        reg[5] = 0;
    }
    // SAVE_XMM128 xmm8 at +16 in a 40-byte x64 frame.
    memcpy(image + 512, (u8[]){1, 10, 3, 0, 10, 0x88, 1, 0, 4, 0x42, 0, 0}, 12);
    prepare_functions(&exe, 256, 12, &budget);
    save(original - 32, 8, 801);
    save(original - 24, 8, 802);
    capture_context(context, ip + 10, original - 48);
    WalkOutput x = {0};
    CHECK(walk_context(&exe, ip + 10, exe.va + 256, context, &x) == original - 48);
    CHECK(decode(context + ctx_vec(8), 8) == 801 && decode(context + ctx_vec(8) + 8, 8) == 802);
    CHECK(x.saved[8] == original - 32 && !x.saved[7] && !x.saved[9]);
    CHECK(decode(context + ctx_sp(), 8) == original && decode(context + ctx_pc(), 8) == 0x12345);
    arm = 1;
    // 12 instructions, x19,x20 and lr, 64-byte frame.
    encode(image + 260, 4, 1 | (12 << 2) | (2 << 16) | (1 << 21) | (4 << 23));
    prepare_functions(&exe, 256, 8, &budget);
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
    pointers(12, original - 64);
    check(32, original - 64);
    check(36, original - 32);
    reg[30] = 0x12345;
    check(40, original - 32);
    check(44, original);
    // A packed ARM64 entry saves only the low halves of V8 and V9.
    encode(image + 260, 4, 1 | (12 << 2) | (1 << 13) | (2 << 23));
    prepare_functions(&exe, 256, 8, &budget);
    save(original - 16, 8, 83);
    save(original - 8, 8, 93);
    encode(vectors[8] + 8, 8, 0xabcdef);
    capture_context(context, ip + 12, original - 32);
    WalkOutput a = {0};
    CHECK(walk_context(&exe, ip + 12, exe.va + 256, context, &a) == original);
    CHECK(decode(context + ctx_vec(8), 8) == 83 && decode(context + ctx_vec(9), 8) == 93);
    CHECK(decode(context + ctx_vec(8) + 8, 8) == 0xabcdef);
    CHECK(a.saved[12] == original - 16 && a.saved[13] == original - 8 && !a.saved[14]);
    CHECK(budget.rows == 4 && budget.operations > 0);
    // Two prologue operations and an overlapping epilogue stream.
    // Only the body has executed the marker. The epilogue uses the
    // same alloc_s without the marker.
    encode(image + 260, 4, 512);
    encode(image + 512, 4, 0x08600005);
    memcpy(image + 516, (u8[]){0xec, 1, 0xe4, 0xe3}, 4);
    prepare_functions(&exe, 256, 8, &budget);
    for (unsigned i = 0; i < 5; ++i) {
        check(i * 4, i && i != 4 ? original - 16 : original);
        CHECK(!!(decode(context, 4) & UnwoundToCall) == (i != 2));
    }
    for (unsigned bit = 0; bit <= 1; ++bit) {
        capture_context(context, ip + 8, original - 16);
        u32 initial = decode(context, 4) | (bit ? UnwoundToCall : 0);
        encode(context, 4, initial);
        CHECK(unwind_context(&exe, ip + 8, exe.va + 256, context) == original);
        CHECK(decode(context, 4) == (initial & ~UnwoundToCall));
    }
    // PACIBSP, STP, MOV, three body instructions, LDP, AUTIBSP, RET.
    // Both encodings restore the same FP/LR pair only while it is saved.
    save(original - 16, 8, 0x9999);
    save(original - 8, 8, 0x12345);
    for (unsigned packed = 0; packed < 2; ++packed) {
        encode(image + 260, 4, packed ? 0x00c00025 : 512);
        encode(image + 512, 4, 0x08600009);
        memcpy(image + 516, (u8[]){0xe1, 0x81, 0xfc, 0xe4}, 4);
        prepare_functions(&exe, 256, 8, &budget);
        for (unsigned pos = 0; pos < 9; ++pos) {
            int pair = pos >= 2 && pos <= 6;
            reg[30] = pair ? 0x77777 : 0x12345;
            reg[29] = pair ? original - 16 : 0x9999;
            check(pos * 4, pair ? original - 16 : original);
            CHECK(decode(context + ctx_gpr(29), 8) == 0x9999);
        }
    }
    quit(0);
}
