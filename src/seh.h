// Search a copy of the CPU context. A negative filter resumes the original
// context and must not execute any abnormal termination callbacks.
enum { NoRoot, AtRoot, ResumeFault, EnteredHandler };
typedef struct {
    u64 target, frame, begin, limit;
    unsigned depth;
} Cleanup;

typedef struct {
    u64 frame, target, value, context, record;
} ExplicitUnwind;
static void transfer_frames(u8 *ctx, const Cleanup *pending, unsigned count, unsigned depth,
                            u64 target, u64 value, u64 context, const u8 *caller) {
    // Only unwind scopes actually left by the transfer. No termination
    // code is called while searching for a valid destination.
    for (unsigned j = 0; j < count; j++) {
        const Cleanup *c = pending + j;
        if (c->depth != depth || target < c->begin || target >= c->limit)
            call_guest4(c->target, 1, c->frame, 0, 0);
    }
    encode(ctx + ctx_gpr(0), 8, value);
    encode(ctx + ctx_pc(), 8, target);
    if (arm)
        encode(ctx, 4, decode(ctx, 4) & ~UnwoundToCall);
    if (context) {
        // The supplied working CONTEXT alternates with a second
        // buffer as the stack is traversed. At even depths the working
        // copy describes the caller of the target. The live transfer
        // must always use the target itself, even if these copies differ.
        u8 *output = access_at(context, context_bytes(), W);
        memcpy(output, depth & 1 ? ctx : caller, context_bytes());
        encode(output + ctx_gpr(0), 8, value);
        if (arm)
            encode(output, 4, decode(output, 4) | UnwoundToCall);
        else
            encode(output + 48, 4, decode(output + 48, 4) | 4u); // CONTEXT_SEGMENTS
    }
    continue_guest(ctx);
}
// Search-phase language routines use the current Windows thread stack.
// Dispatcher pointers refer exclusively to guest memory. HandlerData is
// opaque, and the dispatcher itself cannot override the saved host walk.
static u32 language_search(u64 info, u64 control, unsigned after_call, Module *m, u64 row,
                           u64 frame, const WalkOutput *walk, const u8 *here, const u8 *caller) {
    if (!info || exception_depth != 1)
        fail("nested local exception search", control);
    u64 top = reg[arm ? 31 : 4];
    unsigned bytes = (arm ? 256 : 80) + context_bytes();
    if (!guest_stack_room(top, bytes + 512))
        fail("language handler stack", top);
    u64 block = (top - bytes) & ~15ul;
    u64 copy = block + (arm ? 256 : 80);
    u8 *p = access_at(block, bytes, W);
    memset(p, 0, bytes);
    encode(p, 8, control);
    encode(p + 8, 8, m->va);
    encode(p + 16, 8, row);
    encode(p + 24, 8, frame);
    encode(p + 40, 8, copy);
    encode(p + 48, 8, walk->routine);
    encode(p + 56, 8, walk->data);
    if (arm) {
        p[76] = !!after_call;
        encode(p + 80, 8, block + 96);
        // x19..x29 followed by the low 64 bits of V8..V15.
        for (unsigned i = 0; i < 11; i++)
            memcpy(p + 96 + i * 8, here + ctx_gpr(19 + i), 8);
        for (unsigned i = 0; i < 8; i++)
            memcpy(p + 184 + i * 8, here + ctx_vec(8 + i), 8);
    }
    memcpy(p + (copy - block), caller, context_bytes());
    reg[arm ? 31 : 4] = block;
    // Use the original record and context from dispatch_exception,
    // independent of writes to the guest EXCEPTION_POINTERS wrapper.
    u32 action = call_guest4(walk->routine, info + 16, frame, info + 176, block);
    reg[arm ? 31 : 4] = top;
    if (action > 1)
        fail("unsupported local exception disposition", action);
    return action;
}
static int trace_frames(u64 info, const u8 *original, int after_call, u32 code,
                        const ExplicitUnwind *request) {
    u8 ctx[X64ContextBytes], caller[X64ContextBytes];
    memcpy(ctx, original, context_bytes());
    Cleanup pending[ScopeLimit];
    unsigned cleanups = 0, opaque_cleanup = 0;
    u64 bottom, top;
    if (!guest_stack_bounds(reg[arm ? 31 : 4], &bottom, &top))
        return NoRoot;
    for (unsigned depth = 0; depth < 64; depth++) {
        u64 ip = decode(ctx + ctx_pc(), 8), sp = decode(ctx + ctx_sp(), 8);
        if (sp < bottom || sp > top)
            return NoRoot;
        if (!ip || ip == THREAD_RETURN) {
            if (top == stack_top(running) && sp == (arm ? top : top - 32) && ip == THREAD_RETURN)
                return AtRoot;
            return NoRoot;
        }
        // A return address is immediately past the protected call. A
        // hardware fault, by contrast, already names the faulting instruction.
        u64 at = ip - (after_call ? (arm ? 4 : 1) : 0);
        Module *m = module_at(at);
        if (!m || !(image_mode(m, (at - m->va) / Page) & X))
            return NoRoot;
        u64 row = lookup_entry(m, at);
        int came_from_call = after_call;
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
        const u8 *primary = primary_row(m, image_table(m, row - m->va, function_stride()));
        unsigned handler = handler_rva(m, primary);
        WalkOutput walk = {.kind = 1};
        int local = handler && !m->handler_slot;
        u64 frame = local ? walk_context(m, at, row, caller, &walk)
                          : unwind_context(m, at, row, caller);
        // A custom ARM64 frame can restore an exact PC. In that case
        // the next lookup must include this instruction, even at the
        // first byte of another function.
        if (arm)
            after_call = !!(decode(caller, 4) & UnwoundToCall);
        u64 establisher = frame;
        if (local) {
            if (request)
                fail("unsupported local termination handler", handler);
            if (frame < sp || frame > top)
                fail("local establisher frame", frame);
            if (walk.routine &&
                !language_search(info, ip, came_from_call, m, row, frame, &walk, ctx, caller))
                return ResumeFault;
            // ContinueSearch does not authorize skipping a language
            // termination pass if a C filter in an outer frame matches.
            if (arm || (metadata(m, decode(primary + 8, 4), 4)[0] & 16))
                opaque_cleanup = handler;
        } else if (handler) {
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
                // An explicit unwind never searches for a filter.
                if (request)
                    continue;
                u32 action = func == 1 ? 1 : call_guest4(m->va + func, info, frame, 0, 0);
                if (!action)
                    continue;
                if (action & 0x80000000u)
                    return ResumeFault;
                if (opaque_cleanup)
                    fail("unsupported local termination handler", opaque_cleanup);
                transfer_frames(ctx, pending, cleanups, depth, m->va + jump, code, 0, caller);
                return EnteredHandler;
            }
        }
        if (request && request->frame == establisher) {
            // The supported subset transfers within the same validated
            // function table entry. Cross-function jumps need a separate
            // ABI (for example, a saved jump environment).
            if (module_at(request->target) != m || lookup_entry(m, request->target) != row)
                fail("RtlUnwindEx target outside frame", request->target);
            if (request->record)
                save(request->record + 4, 4, load(request->record + 4, 4) | 2u);
            transfer_frames(ctx, pending, cleanups, depth, request->target, request->value,
                            request->context, caller);
            return EnteredHandler;
        }
        memcpy(ctx, caller, context_bytes());
    }
    fail("exception frame depth", 64);
}
static int search_frames(u64 info, const u8 *original, int after_call, u32 code) {
    return trace_frames(info, original, after_call, code, 0);
}
