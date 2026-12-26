// Search a copy of the CPU context. A negative filter resumes the original
// context and must not execute any abnormal termination callbacks.
enum { NoRoot, AtRoot, ResumeFault, EnteredHandler };
typedef struct {
    u64 target, frame, begin, limit;
    unsigned depth;
} Cleanup;

static int search_frames(u64 info, const u8 *original, int after_call, u32 code) {
    u8 ctx[X64ContextBytes], caller[X64ContextBytes];
    memcpy(ctx, original, context_bytes());
    Cleanup pending[ScopeLimit];
    unsigned cleanups = 0;
    u64 bottom = STACK_AT(running), top = bottom + StackSize;
    for (unsigned depth = 0; depth < 64; depth++) {
        u64 ip = decode(ctx + ctx_pc(), 8), sp = decode(ctx + ctx_sp(), 8);
        if (sp < bottom || sp > top)
            return NoRoot;
        if (!ip || ip == THREAD_RETURN) {
            if (sp == (arm ? top : top - 32) && ip == (running ? THREAD_RETURN : 0))
                return AtRoot;
            return NoRoot;
        }
        // A return address is immediately past the protected call. A
        // hardware fault, by contrast, already names the faulting instruction.
        u64 at = ip - (after_call ? (arm ? 4 : 1) : 0);
        Module *m = module_at(at);
        if (!m || !(m->modes[(at - m->va) / Page] & X))
            return NoRoot;
        u64 row = lookup_entry(m, at);
        after_call = 1;
        if (!row) {
            // No .pdata row describes a leaf, not a shortcut to the root.
            if (arm) {
                u64 lr = decode(ctx + ctx_gpr(30), 8);
                if (lr == ip)
                    return NoRoot;
                encode(ctx + ctx_pc(), 8, lr);
            } else {
                if (sp > top - 8)
                    return NoRoot;
                encode(ctx + ctx_pc(), 8, load(sp, 8));
                encode(ctx + ctx_sp(), 8, sp + 8);
            }
            continue;
        }
        memcpy(caller, ctx, context_bytes());
        u64 frame = unwind_context(m, at, row, caller);
        unsigned handler = handler_rva(m, m->bytes + (row - m->va));
        if (handler) {
            if (arm)
                frame = decode(ctx + ctx_gpr(29), 8);
            if (frame < sp || frame > top)
                fail("SEH establisher frame", frame);
            const u8 *data = metadata(m, handler, 8);
            unsigned count = decode(data + 4, 4);
            for (unsigned i = 0; i < count; i++) {
                const u8 *s = data + 8 + 16 * i;
                u64 begin = m->va + decode(s, 4), end = m->va + decode(s + 4, 4);
                if (at < begin || at >= end)
                    continue;
                u32 func = decode(s + 8, 4), jump = decode(s + 12, 4);
                if (!jump) {
                    if (cleanups == ScopeLimit)
                        fail("SEH cleanup limit", cleanups);
                    pending[cleanups++] = (Cleanup){m->va + func, frame, begin, end, depth};
                    continue;
                }
                u32 action = func == 1 ? 1 : call_guest4(m->va + func, info, frame, 0, 0);
                if (!action)
                    continue;
                if (action & 0x80000000u)
                    return ResumeFault;
                u64 target = m->va + jump;
                // Only unwind scopes actually left by the transfer.
                for (unsigned j = 0; j < cleanups; j++) {
                    const Cleanup *c = pending + j;
                    if (c->depth != depth || target < c->begin || target >= c->limit)
                        call_guest4(c->target, 1, c->frame, 0, 0);
                }
                encode(ctx + ctx_gpr(0), 8, code);
                encode(ctx + ctx_pc(), 8, target);
                if (arm)
                    encode(ctx, 4, decode(ctx, 4) & ~0x20000000u);
                continue_guest(ctx);
                return EnteredHandler;
            }
        }
        memcpy(ctx, caller, context_bytes());
    }
    fail("exception frame depth", 64);
}
