// Vectored handlers belong to a guest process. They run as guest code on
// its current thread, without host signals or host exception callbacks.
enum { MaxVectored = 16, RecordBytes = 152 };
typedef struct {
    u64 token, target;
} Vectored;
static Vectored handlers[MaxVectored];
static unsigned handler_count, exception_depth;
static u64 next_handler = 0x90000000;
static u64 exception_api(unsigned id, u64 *a) {
    if (id == ApiAddVectoredExceptionHandler) {
        if (!a[1] || handler_count == MaxVectored)
            return 0;
        if (arm && a[1] % 4)
            fail("unaligned exception handler", a[1]);
        access_at(a[1], arm ? 4 : 1, X);
        unsigned at = (u32)a[0] ? 0 : handler_count;
        if (at < handler_count)
            memmove(handlers + 1, handlers, handler_count * sizeof(*handlers));
        handlers[at] = (Vectored){++next_handler, a[1]};
        handler_count++;
        return next_handler;
    }
    if (id != ApiRemoveVectoredExceptionHandler)
        fail("exception API", id);
    for (unsigned i = 0; i < handler_count; i++)
        if (handlers[i].token == a[0]) {
            handler_count--;
            memmove(handlers + i, handlers + i + 1, (handler_count - i) * sizeof(*handlers));
            return 1;
        }
    return 0;
}
static void continue_guest(const u8 *ctx) {
    u64 ip = decode(ctx + ctx_pc(), 8), sp = decode(ctx + ctx_sp(), 8);
    unsigned flags = decode(ctx + (arm ? 0 : 48), 4);
    if (flags != (arm ? 0x400007u : 0x10000bu))
        fail("unsupported exception context flags", flags);
    if (sp - STACK_AT(running) > StackSize || (arm && ((sp & 15) || (ip & 3))))
        fail("invalid exception resume stack or alignment", sp);
    access_at(ip, arm ? 4 : 1, X);
    for (unsigned r = 0; r < (arm ? 31u : 16u); r++)
        reg[r] = decode(ctx + ctx_gpr(r), 8);
    reg[arm ? 31 : 4] = sp;
    pc = ip;
    memcpy(vectors, ctx + ctx_vec(0), arm ? 512 : 256);
    if (arm) {
        unsigned nzcv = decode(ctx + 4, 4);
        if ((nzcv & 0x0fffffff) || decode(ctx + 784, 8))
            fail("unsupported ARM64 state", nzcv);
        negative = !!(nzcv & (1u << 31));
        zero = !!(nzcv & (1u << 30));
        carry = !!(nzcv & (1u << 29));
        overflow = !!(nzcv & (1u << 28));
    } else {
        unsigned bits = decode(ctx + 68, 4);
        if ((bits & ~0x8c5u) != 0x202 || decode(ctx + 52, 4) != 0x1f80 ||
            decode(ctx + 280, 4) != 0x1f80)
            fail("unsupported x64 exception flags or MXCSR", bits);
        carry = bits & 1;
        parity = !!(bits & 4);
        zero = !!(bits & 64);
        negative = !!(bits & 128);
        overflow = !!(bits & 2048);
    }
    exclusive_bytes = 0;
}
static void dispatch_exception(u32 code, u32 flags, u32 count, u64 parameters, u64 address, u64 ip,
                               u64 sp, u64 parent) {
    if ((flags & ~0x81u) || count > 15 || (count && !parameters))
        fail("invalid RaiseException parameters", count);
    if (++exception_depth > 4)
        fail("nested exception limit", code);
    u64 base = STACK_AT(running);
    unsigned area = 16 + 160 + context_bytes();
    u64 top = reg[arm ? 31 : 4];
    if (top - base > StackSize || top - base < area + 512)
        fail("exception stack", top);
    u64 info = (top - area) & ~15ul, record = info + 16, ctx = record + 160;
    u8 args[120];
    if (count)
        memcpy(args, access_at(parameters, count * 8, R), count * 8);
    save(info, 8, record);
    save(info + 8, 8, ctx);
    memset(access_at(record, RecordBytes, W), 0, RecordBytes);
    save(record, 4, code);
    save(record + 4, 4, flags);
    save(record + 8, 8, parent);
    save(record + 16, 8, address);
    save(record + 24, 4, count);
    if (count)
        memcpy(access_at(record + 32, count * 8, W), args, count * 8);
    capture_context(access_at(ctx, context_bytes(), W), ip, sp);
    reg[arm ? 31 : 4] = info;
    exclusive_bytes = 0;
    // Snapshot identity, then recheck liveness. A handler can remove a
    // later one or install a handler for a subsequent exception.
    u64 order[MaxVectored];
    unsigned n = handler_count;
    for (unsigned i = 0; i < n; i++)
        order[i] = handlers[i].token;
    for (unsigned i = 0; i < n; i++) {
        unsigned j = 0;
        while (j < handler_count && handlers[j].token != order[i])
            j++;
        if (j == handler_count)
            continue;
        u32 result = call_guest4(handlers[j].target, info, 0, 0, 0);
        if (!result)
            continue;
        if (result != 0xffffffffu)
            fail("invalid vectored handler result", result);
        if (flags & 1u) {
            if (code == 0xc0000025u)
                fail("cannot resume noncontinuable exception", code);
            dispatch_exception(0xc0000025u, 1, 0, 0, address, ip, sp, record);
            fail("noncontinuable exception", code);
        }
        continue_guest(access_at(ctx, context_bytes(), R));
        exception_depth--;
        return;
    }
    fail(code == GuestDivide ? "unhandled x64 divide exception" : "unhandled guest exception",
         code);
}
