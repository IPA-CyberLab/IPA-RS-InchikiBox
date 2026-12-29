static int x64_preserved(unsigned r) {
    return r == 3 || (r >= 5 && r <= 7) || r >= 12;
}
// Recognize the canonical restore/return sequence, including control PCs
// in the middle of it. No guest instruction is executed by the walker.
static void x64_epilogue(const u8 *code, unsigned n, UnwindPlan *p) {
    unsigned i = 0, advance = 0;
    if (n >= 4 && code[0] == 0x48 && code[2] == 0xc4) {
        if (code[1] == 0x83 && code[3] < 128) {
            i = 4;
            advance = code[3];
        } else if (code[1] == 0x81 && n >= 7) {
            i = 7;
            advance = decode(code + 3, 4);
        }
    }
    u8 popped[8];
    unsigned count = 0;
    while (i < n && count < 8) {
        unsigned high = 0;
        if (code[i] == 0x41) {
            high = 8;
            i++;
        }
        if (i == n || (code[i] & 0xf8) != 0x58) {
            if (high)
                return;
            break;
        }
        unsigned r = high + (code[i++] & 7);
        if (!x64_preserved(r))
            return;
        popped[count++] = r;
    }
    if (i == n)
        return;
    if (code[i] == 0xc2 && n - i >= 3)
        p->return_bytes = decode(code + i + 1, 2);
    else if (code[i] != 0xc3 && !(n - i >= 2 && code[i] == 0xf3 && code[i + 1] == 0xc3))
        return;
    p->n = p->skip = p->body = 0;
    if (advance)
        add_restore(p, Up, 0, 0, 0, advance);
    for (unsigned j = 0; j < count; j++)
        add_restore(p, Restore, popped[j], 0, 0, 8);
}
// A CHAININFO record names an earlier full RUNTIME_FUNCTION entry.
// Resolve it through the already validated prefix, including EndAddress
// and UnwindData. Strictly decreasing starts also rule out all cycles.
enum { X64ChainLimit = 16 };
static const u8 *x64_parent(Module *m, const u8 *row) {
    u32 info = decode(row + 8, 4);
    const u8 *u = metadata(m, info, 4);
    if (u[0] != 0x21)
        return 0;
    const u8 *chain = metadata(m, (u64)info + 4 + 2 * ((u[2] + 1) & ~1u), 12);
    u32 begin = decode(chain, 4);
    if (begin >= decode(row, 4))
        fail("x64 unwind chain order", begin);
    u64 va = lookup_entry(m, m->va + begin);
    if (!va)
        fail("x64 unwind chain entry", begin);
    const u8 *parent = metadata(m, va - m->va, 12);
    if (decode(chain, 8) != decode(parent, 8) || decode(chain + 8, 4) != decode(parent + 8, 4))
        fail("x64 unwind chain mismatch", begin);
    if (u[3] != metadata(m, decode(parent + 8, 4), 4)[3])
        fail("x64 unwind chain frame", begin);
    return parent;
}
static const u8 *primary_row(Module *m, const u8 *row) {
    if (arm)
        return row;
    for (unsigned depth = 0; depth <= X64ChainLimit; ++depth) {
        const u8 *next = x64_parent(m, row);
        if (!next)
            return row;
        row = next;
    }
    fail("x64 unwind chain depth", decode(row, 4));
}
// Version 2 puts epilogue descriptors at the head of the unwind codes.
// The region starts AFTER the fixed allocation is released. Its size
// counts the compact POP sequence and the first byte of the transfer.
typedef struct {
    unsigned slots, size, offset;
    int inside;
} X64Ends;
static X64Ends x64_ends(const u8 *u, unsigned bytes, unsigned pos, FunctionBudget *budget) {
    unsigned n = u[2], last = 0, padding = 0;
    if (n < 2 || (u[5] & 15) != 6 || u[5] >> 4 > 1 || !u[4])
        fail("x64 unwind version 2 descriptor", n);
    X64Ends ends = {.size = u[4]};
    for (unsigned i = 0; i < n; i++) {
        const u8 *pair = u + 4 + i * 2;
        if ((pair[1] & 15) != 6)
            break;
        ends.slots++;
        if (padding)
            fail("x64 epilogue after padding", i);
        // First OpInfo=1 encodes a terminal region without an offset.
        if (!i && !(pair[1] & 16))
            continue;
        unsigned distance = i ? pair[0] + ((pair[1] >> 4) << 8) : ends.size;
        if (!distance) {
            padding = 1;
            continue;
        }
        if (distance > bytes || distance < last + ends.size || bytes - distance < u[1])
            fail("x64 epilogue range", distance);
        unsigned start = bytes - distance;
        if (pos >= start && pos - start < ends.size) {
            ends.inside = 1;
            ends.offset = pos - start;
        }
        last = distance;
    }
    if (!last || (ends.slots & 1))
        fail("x64 incomplete epilogue descriptors", ends.slots);
    if (budget)
        charge_validation(budget, ends.slots);
    return ends;
}
static void x64_end_plan(X64Ends ends, UnwindPlan *p) {
    unsigned first = p->n;
    while (first && p->ops[first - 1].kind == Restore && p->ops[first - 1].advance == 8)
        first--;
    unsigned at = 0;
    for (unsigned i = first; i < p->n; ++i) {
        if (ends.inside && ends.offset == at) {
            p->skip = i;
            p->body = 0;
        }
        at += p->ops[i].first >= 8 ? 2 : 1;
    }
    if (at + 1 != ends.size)
        fail("x64 epilogue pop length", ends.size);
    if (ends.inside && ends.offset == at) {
        p->skip = p->n;
        p->body = 0;
    }
    if (ends.inside && p->body)
        fail("x64 epilogue instruction boundary", ends.offset);
}
static void x64_fragment(Module *m, const u8 *row, unsigned bytes, unsigned pos, UnwindPlan *p,
                         FunctionBudget *budget) {
    u32 info = decode(row + 8, 4);
    if (!info || info % 4)
        fail("x64 unwind RVA", info);
    const u8 *u = metadata(m, info, 4);
    unsigned n = u[2], fp = u[3] & 15, bias = u[3] >> 4, previous = u[1], set = 0;
    int chained = u[0] == 0x21;
    if (pos < bytes)
        p->body = pos >= u[1];
    int version2 = (u[0] & ~0x18u) == 2;
    if (!chained && !version2 && (u[0] & ~0x18u) != 1)
        fail("x64 unwind version or handler flags", u[0]);
    if (previous > bytes || (fp ? !x64_preserved(fp) : bias != 0))
        fail("x64 prologue or frame register", info);
    metadata(m, info, 4 + ((n + 1) & ~1u) * 2);
    X64Ends ends = {0};
    if (version2)
        ends = x64_ends(u, bytes, pos, budget);
    for (unsigned i = ends.slots; i < n;) {
        unsigned off = u[4 + i * 2], op = u[5 + i * 2] & 15, arg = u[5 + i * 2] >> 4;
        // A chained region with no prologue can describe registers
        // already stored at the first byte. It cannot allocate a new
        // frame or change the effective frame register.
        int inherited_save = chained && !u[1] && op == 4;
        if ((!off && !inherited_save) || off > previous)
            fail("x64 unwind code order", off);
        previous = off;
        i++;
        unsigned extra = (op == 1                ? arg + 1
                          : (op == 4 || op == 8) ? 1
                          : (op == 5 || op == 9) ? 2
                                                 : 0);
        if (extra > 2 || i + extra > n)
            fail("x64 unwind slots", op);
        u32 value = decode(u + 4 + i * 2, extra * 2);
        i += extra;
        if ((op == 0 || op == 4 || op == 5) && !x64_preserved(arg))
            fail("x64 volatile unwind register", arg);
        if (chained && op != 4)
            fail("x64 unwind chain operation", op);
        switch (op) {
        case 0:
            add_restore(p, Restore, arg, 0, 0, 8);
            break;
        case 1:
            if (!value || (arg && value % 8))
                fail("x64 unwind allocation", value);
            add_restore(p, Up, 0, 0, 0, arg ? value : value * 8);
            break;
        case 2:
            add_restore(p, Up, 0, 0, 0, (arg + 1) * 8);
            break;
        case 3:
            // The scaled bias always comes from the UNWIND_INFO header.
            // Some producers repeat that nibble in the reserved OpInfo.
            // Never derive a stack address from the redundant value.
            if (!fp || (arg && arg != bias) || set++)
                fail("x64 unwind SET_FPREG", arg);
            add_restore(p, FramePointer, fp, 0, bias * 16, 0);
            break;
        case 4:
        case 5:
            add_restore(p, Restore, arg, 0, op == 4 ? value * 8 : value, 0);
            break;
        case 8:
        case 9:
            if (arg < 6)
                fail("x64 volatile XMM unwind register", arg);
            add_restore(p, RestoreQ, arg, 0, op == 8 ? value * 16 : value, 0);
            break;
        default:
            fail("unsupported x64 unwind opcode", op);
        }
        if (off > pos)
            p->skip++;
    }
    if (fp && !set && !chained)
        fail("x64 missing SET_FPREG", info);
    if (version2)
        x64_end_plan(ends, p);
}
static void x64_plan(Module *m, const u8 *row, unsigned bytes, unsigned pos, UnwindPlan *p,
                     FunctionBudget *budget) {
    p->n = p->skip = p->return_bytes = 0;
    const u8 *part = row;
    for (unsigned depth = 0;; ++depth) {
        if (depth > X64ChainLimit)
            fail("x64 unwind chain depth", decode(row, 4));
        unsigned length = depth ? decode(part + 4, 4) - decode(part, 4) : bytes;
        // Only the first fragment can be in a partial prologue. All
        // operations from earlier fragments have already taken place.
        x64_fragment(m, part, length, depth ? length : pos, p, budget);
        part = x64_parent(m, part);
        if (!part)
            break;
        if (budget)
            charge_validation(budget, 1);
    }
    if (p->body && (metadata(m, decode(row + 8, 4), 4)[0] & 7) == 1)
        x64_epilogue(image_table(m, decode(row, 4) + pos, bytes - pos), bytes - pos, p);
}
