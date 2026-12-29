// Validate Windows static function tables at load time and decode a bounded
// plan per walk. We never register guest addresses with a host unwinder.
enum { Up, Restore, RestoreD, RestoreQ, FramePointer, Hint, MorePairs, ClearCall, MaxSteps = 128 };
typedef struct {
    u32 kind, first, second, offset, advance;
} RestoreStep;
typedef struct {
    unsigned n, skip, body, return_bytes;
    RestoreStep ops[MaxSteps];
} UnwindPlan;
static void add_restore(UnwindPlan *p, unsigned kind, unsigned first, unsigned second,
                        unsigned offset, unsigned advance) {
    if (p->n == MaxSteps)
        fail("unwind operation quota", p->n);
    if (offset > StackSize || advance > StackSize)
        fail("unwind frame too large", offset + advance);
    p->ops[p->n++] = (RestoreStep){kind, first, second, offset, advance};
}
static const u8 *metadata(Module *m, u64 at, u64 n) {
    if (!n || at >= module_room(m) || n > module_room(m) - at)
        fail("unwind metadata bounds", at);
    for (unsigned i = at / Page; i <= (at + n - 1) / Page; i++)
        if ((image_mode(m, i) & (R | W)) != R)
            fail("unwind metadata protection", at);
    return image_table(m, at, n);
}
// All images in one worker share both limits. Entries remain in the
// read-only guest image. Never size a host allocation from their count.
enum { FunctionLimit = 32768, ValidationLimit = 1u << 20 };
typedef struct {
    unsigned rows, operations;
} FunctionBudget;
static void charge_validation(FunctionBudget *budget, unsigned count) {
    if (count > ValidationLimit - budget->operations)
        fail("unwind validation budget", count);
    budget->operations += count;
}
static u64 lookup_entry(Module *m, u64 ip);
#include "unwind64.h"
#include "unwindarm.h"
static unsigned function_stride(void) {
    return arm ? 8 : 12;
}
static u32 function_end(Module *m, const u8 *row) {
    if (!arm)
        return decode(row + 4, 4);
    u32 word = decode(row + 4, 4);
    if ((word & 3) == 3 || !word)
        fail("ARM64 function link or empty unwind reference", word);
    unsigned count =
        (word & 3) ? ((word >> 2) & 2047) : (decode(metadata(m, word, 4), 4) & 0x3ffff);
    return decode(row, 4) + count * 4;
}
#include "scopes.h"
static void prepare_functions(Module *m, u32 table, u32 bytes, FunctionBudget *budget) {
    if (!bytes)
        return;
    unsigned stride = function_stride();
    if (table % 4 || bytes % stride)
        fail("function table size or alignment", bytes);
    if (bytes / stride > FunctionLimit - budget->rows)
        fail("function table record budget", bytes / stride);
    budget->rows += bytes / stride;
    const u8 *row = metadata(m, table, bytes);
    m->functions_rva = table;
    m->function_count = 0;
    u32 previous = 0;
    for (u32 off = 0; off < bytes; off += stride, row += stride) {
        u32 start = decode(row, 4), end = function_end(m, row);
        if (start < previous || start >= end || end > module_room(m) || (arm && start % 4))
            fail("invalid function range", start);
        if (window_size(m))
            executable_span(m, start, end - start);
        else
            access_at(m->va + start, end - start, X);
        UnwindPlan plan;
        if (arm)
            arm_plan(m, row, end - start, 0, &plan, budget);
        else
            x64_plan(m, row, end - start, 0, &plan, budget);
        charge_validation(budget, plan.n);
        previous = end;
        m->function_count++;
    }
    // A local exception routine can be later in the same table. Validate
    // the complete sorted, immutable index before resolving any handler.
    row = metadata(m, table, bytes);
    for (u32 off = 0; off < bytes; off += stride, row += stride)
        validate_scopes(m, row, decode(row, 4), function_end(m, row), budget);
}
static u64 lookup_entry(Module *m, u64 ip) {
    if (!m)
        return 0;
    unsigned lo = 0, hi = m->function_count;
    while (lo < hi) {
        unsigned mid = lo + (hi - lo) / 2;
        unsigned at = m->functions_rva + mid * function_stride();
        const u8 *row = image_table(m, at, function_stride());
        if (ip - m->va < decode(row, 4))
            hi = mid;
        else if (ip - m->va >= function_end(m, row))
            lo = mid + 1;
        else
            return m->va + at;
    }
    return 0;
}
// ContextPointers describes the locations of saved registers, not the
// register values. Unchanged registers leave their caller's slots alone.
typedef struct {
    u64 saved[32], data, routine;
    u32 kind;
} WalkOutput;
static unsigned saved_slot(int integer, unsigned r) {
    if (arm) {
        if (integer ? (r < 19 || r > 30) : (r < 8 || r > 15))
            fail("ARM64 context pointer index", r);
        return integer ? r - 19 : 12 + r - 8;
    }
    if (r >= 16)
        fail("x64 context pointer index", r);
    return integer ? r + 16 : r;
}
enum { UnwoundToCall = 0x20000000u };
static u64 walk_context(Module *m, u64 ip, u64 row_va, u8 *ctx, WalkOutput *output) {
    if (!row_va || lookup_entry(m, ip) != row_va)
        fail("invalid function entry", row_va);
    const u8 *row = image_table(m, row_va - m->va, function_stride());
    unsigned start = decode(row, 4), pos = (ip - m->va) - start,
             bytes = function_end(m, row) - start;
    UnwindPlan p;
    if (arm)
        arm_plan(m, row, bytes, pos, &p, 0);
    else
        x64_plan(m, row, bytes, pos, &p, 0);
    u64 sp = decode(ctx + ctx_sp(), 8), frame = sp;
    unsigned exact_pc = 0;
    for (unsigned i = p.skip; i < p.n; i++) {
        RestoreStep *s = p.ops + i;
        if (s->kind == FramePointer) {
            sp = decode(ctx + ctx_gpr(s->first), 8) - s->offset;
            frame = sp;
        } else if (s->kind == Restore || s->kind == RestoreD || s->kind == RestoreQ) {
            unsigned width = s->kind == RestoreQ ? 16 : 8;
            unsigned count = s->second ? 2 : 1;
            const u8 *slots = access_at(sp + s->offset, width * count, R);
            for (unsigned j = 0; j < count; j++) {
                unsigned r = j ? s->second : s->first;
                unsigned to = s->kind == Restore ? ctx_gpr(r) : ctx_vec(r);
                if (output)
                    output->saved[saved_slot(s->kind == Restore, r)] = sp + s->offset + j * width;
                memcpy(ctx + to, slots + j * width, width);
            }
        } else if (arm && s->kind == ClearCall)
            exact_pc = 1;
        else if (s->kind != Up && s->kind != Hint)
            fail("incomplete unwind plan", i);
        sp += s->advance;
    }
    if (arm) {
        encode(ctx + ctx_pc(), 8, decode(ctx + ctx_gpr(30), 8));
        u32 flags = decode(ctx, 4);
        encode(ctx, 4, exact_pc ? flags & ~UnwoundToCall : flags | UnwoundToCall);
        frame = sp;
    } else {
        encode(ctx + ctx_pc(), 8, load(sp, 8));
        sp += 8 + p.return_bytes;
    }
    encode(ctx + ctx_sp(), 8, sp);
    if (output && p.body) {
        row = primary_row(m, row);
        unsigned handler = handler_rva(m, row);
        if (handler && (arm || (metadata(m, decode(row + 8, 4), 4)[0] >> 3 & output->kind))) {
            output->routine = m->va + decode(metadata(m, handler, 4), 4);
            output->data = m->va + handler + 4;
        }
    }
    return frame;
}
static u64 unwind_context(Module *m, u64 ip, u64 row_va, u8 *ctx) {
    return walk_context(m, ip, row_va, ctx, 0);
}
static u64 unwind_api(unsigned id, u64 *a) {
    if (id == ApiRtlCaptureContext) {
        if (a[0] & 15)
            fail("misaligned CONTEXT", a[0]);
        capture_context(access_at(a[0], context_bytes(), W), caller_pc(), caller_sp());
        return 0; // void
    }
    if (id == ApiRtlLookupFunctionEntry) {
        if (a[2])
            fail("unsupported unwind history table", a[2]);
        Module *m = module_at(a[0]);
        u64 found = lookup_entry(m, a[0]);
        if (found)
            save(a[1], 8, m->va);
        return found;
    }
    if (id != ApiRtlVirtualUnwind)
        fail("unwind API", id);
    Module *m = module_at(a[2]);
    if ((u32)a[0] & ~3u)
        fail("unsupported unwind handler type", (u32)a[0]);
    if (!m || m->va != a[1] || (a[4] & 15))
        fail("unwind base or CONTEXT alignment", a[1]);
    u8 ctx[X64ContextBytes];
    unsigned n = context_bytes();
    u8 *out = access_at(a[4], n, R | W);
    memcpy(ctx, out, n);
    WalkOutput result = {.kind = a[0]};
    u64 frame = walk_context(m, a[2], a[3], ctx, &result);
    if (a[7])
        for (unsigned i = 0; i < (arm ? 20u : 32u); i++)
            if (result.saved[i])
                save(a[7] + 8 * i, 8, result.saved[i]);
    memcpy(out, ctx, n);
    save(a[5], 8, result.data);
    save(a[6], 8, frame);
    return result.routine;
}
