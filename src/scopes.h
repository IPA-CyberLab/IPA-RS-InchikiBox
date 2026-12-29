// A language-specific record follows the padded unwind codes. Only the
// matching imported C handler lets us interpret data as a scope table.
// An image-local routine owns the interpretation of its private bytes.
static u32 handler_rva(Module *m, const u8 *row) {
    if (!arm) {
        unsigned at = decode(row + 8, 4);
        const u8 *u = metadata(m, at, 4);
        if (!(u[0] & 0x18))
            return 0;
        return at + 4 + 2 * ((u[2] + 1) & ~1u);
    }
    unsigned at = decode(row + 4, 4);
    if (at & 3)
        return 0;
    unsigned header = decode(metadata(m, at, 4), 4);
    if (!(header & (1 << 20)))
        return 0;
    unsigned packed = (header >> 21) & 1, count = (header >> 22) & 31, words = header >> 27;
    at += 4;
    if (!count && !words) {
        unsigned extra = decode(metadata(m, at, 4), 4);
        count = extra & 65535;
        words = extra >> 16;
        at += 4;
    }
    return at + 4 * (words + (packed ? 0 : count));
}
static int scope_code(Module *m, unsigned offset) {
    return offset < m->extent && (!arm || !(offset & 3)) && (image_mode(m, offset / Page) & X);
}
static int c_handler_thunk(Module *m, u32 start) {
    if (!scope_code(m, start) || !m->handler_slot)
        return 0;
    const u8 *code = metadata(m, start, arm ? 12 : 6);
    u64 offset;
    if (!arm) {
        if (decode(code, 2) != 0x25ff)
            return 0;
        offset = start + 6 + sext(decode(code + 2, 4), 32);
    } else {
        u32 page = decode(code, 4), load_word = decode(code + 4, 4);
        if ((page & 0x9f00001f) != 0x90000010 || (load_word & 0xffc003ff) != 0xf9400210 ||
            decode(code + 8, 4) != 0xd61f0200)
            return 0;
        u64 delta = sext((((page >> 5) & 0x7ffff) << 2) | ((page >> 29) & 3), 21);
        offset = (start & ~4095u) + 4096 * delta + 8 * ((load_word >> 10) & 4095);
    }
    return offset == m->handler_slot && decode(metadata(m, offset, 8), 8) == LANGUAGE_GATE;
}
enum { ScopeLimit = 64 };
static void validate_scopes(Module *m, const u8 *row, u32 start, u32 end, FunctionBudget *budget) {
    u32 at = handler_rva(m, row);
    if (!at)
        return;
    const u8 *handler = metadata(m, at, 8);
    u32 address = decode(handler, 4);
    if (!m->handler_slot) {
        // Require the exact start of a different validated RX function
        // in this image. No external address, imported gate, leaf without
        // metadata, writable code, or arbitrary interior offset.
        charge_validation(budget, 1);
        if (address == start || !scope_code(m, address) ||
            image_mode(m, address / Page) != (R | X))
            fail("invalid local exception handler", address);
        u64 va = lookup_entry(m, m->va + address);
        if (!va || decode(metadata(m, va - m->va, function_stride()), 4) != address)
            fail("local exception handler entry", address);
        has_scopes = 1;
        return;
    }
    if (!c_handler_thunk(m, address))
        fail("unsupported exception handler thunk", at);
    u32 count = decode(handler + 4, 4);
    if (count > ScopeLimit)
        fail("SEH scope count", count);
    if (!count)
        return;
    charge_validation(budget, count);
    const u8 *scope = metadata(m, at + 8, 16 * count);
    for (unsigned i = 0; i < count; i++, scope += 16) {
        u32 begin = decode(scope, 4), limit = decode(scope + 4, 4);
        u32 filter = decode(scope + 8, 4), jump = decode(scope + 12, 4);
        // LLVM encodes the exclusive upper bound as an end label plus 1,
        // which need not have instruction alignment even on ARM64.
        if (begin < start || limit > end + 1 || begin >= limit || !scope_code(m, begin))
            fail("SEH scope range", begin);
        if (!(jump && filter == 1) && !scope_code(m, filter))
            fail("SEH callback", filter);
        if (jump && (jump < start || jump >= end || !scope_code(m, jump)))
            fail("SEH jump target", jump);
    }
    has_scopes = 1;
}
