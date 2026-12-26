// Validate Windows static function tables at load time and decode a bounded
// plan per walk. We never register guest addresses with a host unwinder.
enum { Up, Restore, RestoreD, RestoreQ, FramePointer, Hint, MorePairs, MaxSteps = 128 };
typedef struct {
    u32 kind, first, second, offset, advance;
} RestoreStep;
typedef struct {
    unsigned n, skip;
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
    if (!n || at >= Capacity || n > Capacity - at)
        fail("unwind metadata bounds", at);
    for (unsigned i = at / Page; i <= (at + n - 1) / Page; i++)
        if ((m->modes[i] & (R | W)) != R)
            fail("unwind metadata protection", at);
    return m->bytes + at;
}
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
static void prepare_functions(Module *m, u32 table, u32 bytes) {
    if (!bytes)
        return;
    unsigned stride = function_stride();
    if (table % 4 || bytes % stride || bytes / stride > 4096)
        fail("function table size or alignment", bytes);
    const u8 *row = metadata(m, table, bytes);
    u32 previous = 0;
    for (u32 off = 0; off < bytes; off += stride, row += stride) {
        u32 start = decode(row, 4), end = function_end(m, row);
        if (start < previous || start >= end || end > Capacity || (arm && start % 4))
            fail("invalid function range", start);
        access_at(m->va + start, end - start, X);
        UnwindPlan plan;
        if (arm)
            arm_plan(m, row, end - start, 0, &plan, 1);
        else
            x64_plan(m, row, end - start, 0, &plan);
        previous = end;
    }
    m->functions_rva = table;
    m->function_count = bytes / stride;
}
static Module *module_at(u64 ip) {
    if (exe.va && ip - exe.va < Capacity)
        return &exe;
    if (library.va && ip - library.va < Capacity)
        return &library;
    return 0;
}
static u64 lookup_entry(Module *m, u64 ip) {
    if (!m)
        return 0;
    unsigned lo = 0, hi = m->function_count;
    while (lo < hi) {
        unsigned mid = lo + (hi - lo) / 2;
        unsigned at = m->functions_rva + mid * function_stride();
        const u8 *row = m->bytes + at;
        if (ip - m->va < decode(row, 4))
            hi = mid;
        else if (ip - m->va >= function_end(m, row))
            lo = mid + 1;
        else
            return m->va + at;
    }
    return 0;
}
static u64 unwind_context(Module *m, u64 ip, u64 row_va, u8 *ctx) {
    if (!row_va || lookup_entry(m, ip) != row_va)
        fail("invalid function entry", row_va);
    const u8 *row = m->bytes + (row_va - m->va);
    unsigned start = decode(row, 4), pos = (ip - m->va) - start,
             bytes = function_end(m, row) - start;
    UnwindPlan p;
    if (arm)
        arm_plan(m, row, bytes, pos, &p, 0);
    else
        x64_plan(m, row, bytes, pos, &p);
    u64 sp = decode(ctx + ctx_sp(), 8), frame = sp;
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
                memcpy(ctx + to, slots + j * width, width);
            }
        } else if (s->kind != Up && s->kind != Hint)
            fail("incomplete unwind plan", i);
        sp += s->advance;
    }
    if (arm) {
        encode(ctx + ctx_pc(), 8, decode(ctx + ctx_gpr(30), 8));
        encode(ctx, 4, decode(ctx, 4) | 0x20000000);
        frame = sp;
    } else {
        encode(ctx + ctx_pc(), 8, load(sp, 8));
        sp += 8;
    }
    encode(ctx + ctx_sp(), 8, sp);
    return frame;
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
    if (a[0] || a[7])
        fail("unwind handler or context pointers", a[0] ? a[0] : a[7]);
    if (!m || m->va != a[1] || (a[4] & 15))
        fail("unwind base or CONTEXT alignment", a[1]);
    u8 ctx[X64ContextBytes];
    unsigned n = context_bytes();
    u8 *out = access_at(a[4], n, R | W);
    memcpy(ctx, out, n);
    u64 frame = unwind_context(m, a[2], a[3], ctx);
    memcpy(out, ctx, n);
    save(a[5], 8, 0);
    save(a[6], 8, frame);
    return 0; // this subset has no language handler
}
