// Vectored handlers belong to a guest process. They run as guest code on
// its current thread, without host signals or host exception callbacks.
enum { MaxVectored = 16, RecordBytes = 152 };
typedef struct {
    u64 token, target;
} Vectored;
static Vectored handlers[MaxVectored], continuations[MaxVectored];
static unsigned exception_depth, continue_count;
static u64 next_handler = 0x90000000;
static void validate_filter(u64 address) {
    if (arm && address % 4)
        fail("unaligned exception handler", address);
    access_at(address, arm ? 4 : 1, X);
}
static u64 exception_api(unsigned id, u64 *a) {
    if (id == ApiSetUnhandledExceptionFilter) {
        u64 previous = top_filter;
        if (a[0])
            validate_filter(a[0]);
        top_filter = a[0];
        return previous;
    }
    int resume = id == ApiAddVectoredContinueHandler || id == ApiRemoveVectoredContinueHandler;
    Vectored *list = resume ? continuations : handlers;
    unsigned *n = resume ? &continue_count : &handler_count;
    if (id == ApiAddVectoredExceptionHandler || id == ApiAddVectoredContinueHandler) {
        if (!a[1] || *n == MaxVectored)
            return 0;
        validate_filter(a[1]);
        unsigned at = (u32)a[0] ? 0 : *n;
        if (at < *n)
            memmove(list + 1, list, *n * sizeof(*list));
        list[at] = (Vectored){++next_handler, a[1]};
        (*n)++;
        return next_handler;
    }
    if (id != ApiRemoveVectoredExceptionHandler && id != ApiRemoveVectoredContinueHandler)
        fail("exception API", id);
    for (unsigned i = 0; i < *n; i++)
        if (list[i].token == a[0]) {
            (*n)--;
            memmove(list + i, list + i + 1, (*n - i) * sizeof(*list));
            return 1;
        }
    return 0;
}
static int dispatch_vectors(Vectored *list, const unsigned *size, u64 info) {
    // Snapshot identity, then recheck liveness. A handler can remove a
    // later one or install a handler for a subsequent exception.
    u64 order[MaxVectored];
    unsigned n = *size;
    for (unsigned i = 0; i < n; i++)
        order[i] = list[i].token;
    for (unsigned i = 0; i < n; i++) {
        unsigned j = 0;
        while (j < *size && list[j].token != order[i])
            j++;
        if (j == *size)
            continue;
        u32 result = call_guest4(list[j].target, info, 0, 0, 0);
        if (result == 0xffffffffu)
            return 1;
        if (result)
            fail("invalid vectored handler result", result);
    }
    return 0;
}
// Walk a copy. Search must not destroy the original resumption context.
// A missing .pdata row means a leaf frame, never "skip to the root".
static int reaches_thread_entry(const u8 *context, int after_call) {
    u8 ctx[X64ContextBytes];
    memcpy(ctx, context, context_bytes());
    u64 bottom = STACK_AT(running), top = bottom + StackSize;
    for (unsigned depth = 0; depth < 64; depth++) {
        u64 ip = decode(ctx + ctx_pc(), 8), sp = decode(ctx + ctx_sp(), 8);
        if (sp < bottom || sp > top)
            return 0;
        if (!ip || ip == THREAD_RETURN)
            return sp == (arm ? top : top - 32) && ip == (running ? THREAD_RETURN : 0);
        Module *m = module_at(ip);
        if (!m)
            return 0;
        u64 at = ip - (after_call ? (arm ? 4 : 1) : 0);
        u64 row = lookup_entry(m, at);
        if (row)
            unwind_context(m, at, row, ctx);
        else if (arm) {
            u64 lr = decode(ctx + ctx_gpr(30), 8);
            if (lr == ip)
                return 0;
            encode(ctx + ctx_pc(), 8, lr);
        } else {
            if (sp > top - 8)
                return 0;
            encode(ctx + ctx_pc(), 8, load(sp, 8));
            encode(ctx + ctx_sp(), 8, sp + 8);
        }
        after_call = 1;
    }
    fail("exception frame depth", 64);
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
static void dispatch_exception(u32 code, u32 flags, u32 count, const u8 *parameters, u64 address,
                               u64 ip, u64 sp, u64 parent) {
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
        memcpy(args, parameters, count * 8);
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
    int handled = dispatch_vectors(handlers, &handler_count, info);
    if (!handled && top_filter) {
        if (reaches_thread_entry(access_at(ctx, context_bytes(), R), flags & 0x80)) {
            u32 result = call_guest4(top_filter, info, 0, 0, 0);
            if (result == 1)
                finish_process(code);
            if (result && result != 0xffffffffu)
                fail("invalid unhandled exception filter result", result);
            handled = result != 0;
        } else {
            say("inchiki: exception cannot unwind to thread entry ");
            hex(code);
            say("\n");
            finish_process(code);
        }
    }
    if (!handled)
        fail(code == GuestDivide ? "unhandled x64 divide exception" : "unhandled guest exception",
             code);
    if (flags & 1u) {
        if (code == 0xc0000025u)
            fail("cannot resume noncontinuable exception", code);
        dispatch_exception(0xc0000025u, 1, 0, 0, address, ip, sp, record);
        fail("noncontinuable exception", code);
    }
    dispatch_vectors(continuations, &continue_count, info);
    continue_guest(access_at(ctx, context_bytes(), R));
    exception_depth--;
}
