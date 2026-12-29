#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
static _Noreturn void fail(const char *s, u64 value) {
    (void)s;
    (void)value;
    quit(254);
}
#include "../src/memory.h"
#include "../src/nt.h"
#include "../src/apis.h"
#include "../src/flags.h"
#include "../src/context.h"
#include "../src/unwind.h"
static _Noreturn void finish_process(u32 status) {
    quit(status);
}
static u64 call_guest4(u64 target, u64 a, u64 b, u64 c, u64 d);
#include "../src/exception.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
static u64 stale, trace;
static u64 install_handler(u64 offset) {
    return exception_api(ApiAddVectoredExceptionHandler, (u64[]){0, exe.va + offset});
}
static u64 remove_handler(u64 token) {
    return exception_api(ApiRemoveVectoredExceptionHandler, &token);
}
// The PE test covers real code execution. This fixture inspects the records
// while the handler list is mutated, including during a nested exception.
static u64 call_guest4(u64 target, u64 info, u64 b, u64 c, u64 d) {
    CHECK(!b && !c && !d);
    u64 record = load(info, 8), context = load(info + 8, 8);
    u32 code = load(record, 4);
    CHECK(!(context & 15));
    trace = trace * 10 + (target - exe.va) / 4;
    if (code == 3) {
        CHECK(target == exe.va + 20 || target == exe.va + 24);
        if (target == exe.va + 24)
            save(context + ctx_gpr(0), 8, 321);
        return -1;
    }
    if (code == 1) {
        if (target == exe.va + 4) {
            CHECK(remove_handler(stale));
            CHECK(!remove_handler(stale));
            CHECK(install_handler(16));
            return 0;
        }
        CHECK(target == exe.va + 12);
        save(context + ctx_gpr(0), 8, 123456);
        save(context + ctx_pc(), 8, exe.va + 64);
        return -1;
    }
    if (code == 0xc0000025u) {
        u64 parent = load(record + 8, 8);
        CHECK(parent && load(parent, 4) == 2 && load(parent + 4, 4) == 1);
        CHECK(load(record + 4, 4) == 1 && load(record + 24, 4) == 0);
        CHECK(exception_depth == 2 && trace == 1311);
        quit(0);
    }
    CHECK(code == 2 && target == exe.va + 4);
    return -1;
}
static void status_context(void) {
    static u8 ctx[X64ContextBytes];
    u64 sp = STACK + StackSize;
    CHECK(!permitted_resume(exe.va, sp));
    reg[4] = reg[31] = sp;
    CHECK(permitted_resume(exe.va, sp) && !permitted_resume(exe.va, 0));
    set_x64_status(0xed7);
    capture_context(ctx, exe.va, sp);
    CHECK(decode(ctx + 68, 4) == 0xed7);
    set_x64_status(0);
    continue_guest(ctx);
    CHECK(carry && auxiliary && direction_flag && zero && negative && overflow && parity);
    encode(ctx + 68, 4, 0x202);
    continue_guest(ctx);
    CHECK(x64_status() == 0x202 && !auxiliary && !direction_flag);
    arm = 1;
    for (unsigned value = 0; value < 16; value++) {
        set_arm_nzcv(value << 28);
        capture_context(ctx, exe.va, sp);
        CHECK(decode(ctx + 4, 4) == value << 28);
        set_arm_nzcv(~(value << 28));
        continue_guest(ctx);
        CHECK(arm_nzcv() == value << 28);
    }
    arm = 0;
    set_x64_status(0);
}
static void entry_marker(void) {
    static u8 ctx[X64ContextBytes];
    for (unsigned isa = 0; isa < 2; isa++) {
        arm = isa;
        u64 top = STACK + StackSize - (arm ? 0 : 32);
        capture_context(ctx, THREAD_RETURN, top);
        CHECK(search_frames(0, ctx, 0, 3) == AtRoot);
        capture_context(ctx, 0, top);
        CHECK(search_frames(0, ctx, 0, 3) == NoRoot);
        capture_context(ctx, THREAD_RETURN, top - 16);
        CHECK(search_frames(0, ctx, 0, 3) == NoRoot);
    }
    arm = 0;
}
void boot(void) {
    static u8 code[Page];
    exe.bytes = code;
    exe.va = 0x10000;
    exe.modes[0] = R | X;
    status_context();
    u64 handler = exception_api(ApiRtlAddVectoredExceptionHandler, (u64[]){0, exe.va + 4});
    u64 continuation = exception_api(ApiAddVectoredContinueHandler, (u64[]){1, exe.va + 8});
    CHECK(handler && continuation && handler != continuation);
    CHECK(!exception_api(ApiRtlRemoveVectoredContinueHandler, &handler));
    CHECK(!exception_api(ApiRtlRemoveVectoredExceptionHandler, &continuation));
    CHECK(handler_count == 1 && continue_count == 1);
    CHECK(exception_api(ApiRtlRemoveVectoredContinueHandler, &continuation));
    CHECK(remove_handler(handler) && !handler_count && !continue_count);
    u64 leaf = STACK + StackSize - 40;
    entry_marker();
    save(leaf, 8, THREAD_RETURN);
    CHECK(!exception_api(ApiSetUnhandledExceptionFilter, (u64[]){exe.va + 20}));
    u64 cont = exception_api(ApiAddVectoredContinueHandler, (u64[]){0, exe.va + 24});
    CHECK(cont && !remove_handler(cont));
    handler_count = 0;
    reg[4] = leaf;
    // A memory exception can reach the top filter with no VEH installed.
    CHECK(!cpu_access(1, 4, R) && pending_trap == GuestAccess);
    pending_trap = 0;
    dispatch_exception(3, 0, 0, 0, exe.va, exe.va, leaf, 0);
    CHECK(trace == 56 && reg[0] == 321 && !exception_depth && reg[4] == leaf);
    CHECK(exception_api(ApiRemoveVectoredContinueHandler, &cont));
    CHECK(!exception_api(ApiRemoveVectoredContinueHandler, &cont));
    CHECK(exception_api(ApiSetUnhandledExceptionFilter, (u64[]){0}) == exe.va + 20);
    trace = 0;
    CHECK(install_handler(4));
    stale = install_handler(8);
    CHECK(stale && install_handler(12));
    reg[4] = STACK + StackSize;
    dispatch_exception(1, 0, 0, 0, exe.va, exe.va, reg[4], 0);
    CHECK(trace == 13 && handler_count == 3 && !exception_depth);
    CHECK(reg[0] == 123456 && pc == exe.va + 64 && reg[4] == STACK + StackSize);
    for (unsigned i = 3; i < MaxVectored; i++)
        CHECK(install_handler(20));
    CHECK(!install_handler(24));
    dispatch_exception(2, 1, 0, 0, exe.va, exe.va, reg[4], 0);
    quit(255);
}
