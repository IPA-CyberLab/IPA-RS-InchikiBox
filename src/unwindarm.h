// ARM64 unwind bytecode runs in reverse prologue order. Each decoded step
// corresponds to a single instruction, even for a run of save_next codes.
static void arm_codes(const u8 *stream, unsigned n, unsigned start, UnwindPlan *p) {
    p->n = p->skip = 0;
    unsigned repeats = 0;
    for (unsigned i = start; i < n;) {
        unsigned op = stream[i++], k = Restore, a = 0, b = 0, offset = 0, pop = 0;
        unsigned extra = op == 0xe0 ? 3 : ((op >= 0xc0 && op <= 0xde) || op == 0xe2);
        if (extra > n - i)
            fail("truncated ARM64 unwind", op);
        unsigned v = extra ? stream[i] : 0;
        i += extra;
        if (op < 0x20) {
            k = Up;
            pop = op * 16;
        } else if (op < 0x40) {
            a = 19;
            b = 20;
            pop = (op & 31) * 8;
        } else if (op < 0x80) {
            a = 29;
            b = 30;
            offset = (op & 63) * 8;
        } else if (op < 0xc0) {
            a = 29;
            b = 30;
            pop = ((op & 63) + 1) * 8;
        } else if (op < 0xc8) {
            k = Up;
            pop = (((op & 7) << 8) + v) * 16;
        } else if (op < 0xd4) {
            a = 19 + ((op & 3) << 2) + (v >> 6);
            if (op < 0xd0)
                b = a + 1;
            if (op >= 0xcc && op < 0xd0)
                pop = ((v & 63) + 1) * 8;
            else
                offset = (v & 63) * 8;
        } else if (op < 0xd6 || op == 0xde) {
            if (op == 0xde) {
                k = RestoreD;
                a = 8 + (v >> 5);
            } else
                a = 19 + ((op & 1) << 3) + (v >> 5);
            pop = ((v & 31) + 1) * 8;
        } else if (op < 0xd8) {
            a = 19 + (((op & 1) << 2) + (v >> 6)) * 2;
            b = 30;
            offset = (v & 63) * 8;
        } else if (op < 0xde) {
            k = RestoreD;
            a = 8 + ((op & 1) << 2) + (v >> 6);
            if (op < 0xdc)
                b = a + 1;
            if (op >= 0xda && op < 0xdc)
                pop = ((v & 63) + 1) * 8;
            else
                offset = (v & 63) * 8;
        } else if (op == 0xe0) {
            k = Up;
            pop = ((v << 16) | (stream[i - 2] << 8) | stream[i - 1]) * 16;
        } else if (op == 0xe1 || op == 0xe2) {
            k = FramePointer;
            a = 29;
            offset = v * 8;
        } else if (op == 0xe3 || op == 0xfc)
            k = Hint; // NOP or pac_sign_lr on this CPU without FEAT_PAuth
        else if (op == 0xec)
            k = ClearCall; // MSFT_OP_CLEAR_UNWOUND_TO_CALL
        else if (op == 0xe4) {
            if (repeats)
                fail("ARM64 save_next without pair", i);
            return;
        } else if (op == 0xe6) {
            add_restore(p, MorePairs, 0, 0, 0, 0);
            repeats++;
            continue;
        } else
            fail("unsupported ARM64 unwind opcode", op);
        unsigned last = k == RestoreD ? 15 : 30;
        if (a > last || b > last ||
            (repeats && (b != a + 1 || b + 2 * repeats > last ||
                         !(op < 0x40 || (op >= 0xc8 && op < 0xd0) || (op >= 0xd8 && op < 0xdc)))))
            fail("ARM64 unwind register range", op);
        for (unsigned r = 1; r <= repeats; r++)
            p->ops[p->n - r] = (RestoreStep){k, a + 2 * r, b + 2 * r, offset + 16 * r, 0};
        repeats = 0;
        add_restore(p, k, a, b, offset, pop);
    }
    fail("ARM64 unwind missing end", start);
}
static void packed_plan(u32 word, unsigned length, unsigned pos, UnwindPlan *p) {
    unsigned ints = (word >> 16) & 15, floats = (word >> 13) & 7, chain = (word >> 21) & 3,
             frame = (word >> 23) * 16;
    if (floats)
        floats++;
    unsigned int_bytes = (ints + (chain == 1)) * 8, saved = (int_bytes + floats * 8 + 15) & ~15u;
    unsigned linked = chain >= 2;
    if (ints > 10 || (word & (1u << 20)) || frame < saved + (linked ? 16 : 0))
        fail("unsupported ARM64 packed frame", word);
    unsigned local = frame - saved;
    p->n = p->skip = 0;
    if (linked) {
        // mov fp,sp in the prologue has no counterpart in this epilogue.
        add_restore(p, Hint, 0, 0, 0, 0);
        add_restore(p, Restore, 29, 30, 0, local <= 512 ? local : 0);
        if (local <= 512)
            local = 0;
    }
    if (local > 4080) {
        add_restore(p, Up, 0, 0, 0, local - 4080);
        local = 4080;
    }
    if (local)
        add_restore(p, Up, 0, 0, 0, local);
    for (unsigned i = floats; i;) {
        unsigned pair = !(i & 1);
        i -= 1 + pair;
        add_restore(p, RestoreD, 8 + i, pair ? 9 + i : 0, int_bytes + i * 8,
                    i || int_bytes ? 0 : saved);
    }
    if (chain == 1 && !(ints & 1))
        add_restore(p, Restore, 30, 0, ints * 8, ints ? 0 : saved);
    for (unsigned i = ints; i;) {
        unsigned pair = !(i & 1);
        i -= 1 + pair;
        add_restore(p, Restore, 19 + i, pair ? 20 + i : (chain == 1 ? 30 : 0), i * 8,
                    i ? 0 : saved);
    }
    // CR=2 has a leading PACIBSP and a trailing AUTIBSP. They take
    // instruction positions even when they operate as architectural hints.
    if (chain == 2)
        add_restore(p, Hint, 0, 0, 0, 0);
    if ((word & 3) == 2)
        return;
    unsigned tail = p->n + 1 - linked;
    if (p->n + tail > length)
        fail("overlapping ARM64 packed prologue and epilogue", word);
    if (pos < p->n)
        p->skip = p->n - pos;
    else if (pos >= length - tail)
        p->skip = pos - (length - tail) + linked;
}
static void arm_plan(Module *m, const u8 *row, unsigned bytes, unsigned location, UnwindPlan *p,
                     FunctionBudget *budget) {
    p->body = 0;
    unsigned pos = location / 4, length = bytes / 4;
    u32 word = decode(row + 4, 4);
    if ((word & 3) == 3 || !word || location % 4)
        fail("ARM64 function link or misalignment", word);
    if (word & 3) {
        packed_plan(word, length, pos, p);
        return;
    }
    u32 header = decode(metadata(m, word, 4), 4);
    if (header & (3u << 18))
        fail("ARM64 unwind version", header);
    unsigned packed = (header >> 21) & 1, scopes = (header >> 22) & 31, words = header >> 27;
    u64 at = (u64)word + 4;
    if (!words && !scopes) {
        u32 extension = decode(metadata(m, at, 4), 4);
        if (extension >> 24)
            fail("reserved unwind bits", extension);
        scopes = extension & 65535;
        words = extension >> 16;
        at += 4;
    }
    if (!words || (!packed && scopes > 32))
        fail("ARM64 unwind sizes", header);
    const u8 *table = metadata(m, at, 4 * (words + (packed ? 0 : scopes)));
    const u8 *codes = table + (packed ? 0 : 4 * scopes);
    arm_codes(codes, words * 4, 0, p);
    if (p->n > length)
        fail("ARM64 prologue length", p->n);
    if (pos < p->n)
        p->skip = p->n - pos;
    else
        p->body = 1;
    unsigned previous = p->n;
    UnwindPlan ep;
    for (unsigned i = 0; i < (packed ? 1 : scopes); i++) {
        u32 scope = packed ? 0 : decode(table + 4 * i, 4);
        unsigned index = packed ? scopes : scope >> 22;
        if (scope & (15u << 18))
            fail("ARM64 unwind reserved field", scope);
        arm_codes(codes, words * 4, index, &ep);
        unsigned start = packed ? length - ep.n - 1 : scope & 0x3ffff;
        if (start < previous || start >= length || ep.n >= length - start)
            fail("ARM64 epilogue range", start);
        previous = start + ep.n + 1;
        if (budget)
            charge_validation(budget, 1 + ep.n);
        else if (pos >= start && pos < previous) {
            p->body = 0;
            memcpy(p->ops, ep.ops, ep.n * sizeof(*p->ops));
            p->n = ep.n;
            p->skip = pos - start;
            return;
        }
    }
}
