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
    if (i == n || (code[i] != 0xc3 && !(n - i >= 2 && code[i] == 0xf3 && code[i + 1] == 0xc3)))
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
static void x64_fragment(Module *m, const u8 *row, unsigned bytes, unsigned pos, UnwindPlan *p) {
    u32 info = decode(row + 8, 4);
    if (!info || info % 4)
        fail("x64 unwind RVA", info);
    const u8 *u = metadata(m, info, 4);
    unsigned n = u[2], fp = u[3] & 15, bias = u[3] >> 4, previous = u[1], set = 0;
    int chained = u[0] == 0x21;
    if (pos < bytes)
        p->body = pos >= u[1];
    if (!chained && (u[0] & ~0x18u) != 1)
        fail("x64 unwind version or handler flags", u[0]);
    if (previous > bytes || (fp ? !x64_preserved(fp) : bias != 0))
        fail("x64 prologue or frame register", info);
    metadata(m, info, 4 + ((n + 1) & ~1u) * 2);
    for (unsigned i = 0; i < n;) {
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
}
static void x64_plan(Module *m, const u8 *row, unsigned bytes, unsigned pos, UnwindPlan *p,
                     FunctionBudget *budget) {
    p->n = p->skip = 0;
    const u8 *part = row;
    for (unsigned depth = 0;; ++depth) {
        if (depth > X64ChainLimit)
            fail("x64 unwind chain depth", decode(row, 4));
        unsigned length = depth ? decode(part + 4, 4) - decode(part, 4) : bytes;
        // Only the first fragment can be in a partial prologue. All
        // operations from earlier fragments have already taken place.
        x64_fragment(m, part, length, depth ? length : pos, p);
        part = x64_parent(m, part);
        if (!part)
            break;
        if (budget)
            charge_validation(budget, 1);
    }
    if (p->body)
        x64_epilogue(image_table(m, decode(row, 4) + pos, bytes - pos), bytes - pos, p);
}
