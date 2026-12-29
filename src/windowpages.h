// Code is never mapped as executable on the host. Pin pages for the
// lifetime of the image so a pointer held across a Win32 call stays valid.
static u16 code_offsets[WindowSize / Page];
static void (*fill_code_page)(unsigned page, u8 *out);

static u8 *code_page(unsigned page) {
    if (!fill_code_page || !exe.zero || page >= WindowSize / Page)
        fail("unavailable code page", page);
    if (!code_offsets[page]) {
        ZeroSection *z = exe.zero;
        if (!z->used || z->used % Page || z->used > z->limit || Page > z->limit - z->used)
            fail("code page storage quota", page);
        fill_code_page(page, exe.bytes + z->used);
        code_offsets[page] = z->used / Page;
        z->used += Page;
    }
    return exe.bytes + code_offsets[page] * Page;
}
// Call only after the full span has passed the virtual permission checks.
// Windows APIs need a stable contiguous pointer. Split CPU operands are
// consumed before the next read and may straddle a dense or pinned page.
static u8 *code_span(u64 off, u64 n, int cpu, int probe) {
    unsigned start = main_window.rva, end = start + WindowSize;
    if (!fill_code_page || !n || off >= end || off + n <= start) {
        if (probe)
            return 0;
        fail("unavailable code span", off);
    }
    static u8 operand[32];
    u8 *base = 0;
    unsigned copied = 0;
    while (copied < n) {
        unsigned pos = off + copied;
        unsigned take = Page - pos % Page;
        if (take > n - copied)
            take = n - copied;
        u8 *p;
        if (pos >= start && pos < end) {
            unsigned page = (pos - start) / Page;
            if (probe && !code_offsets[page])
                return 0;
            p = code_page(page) + pos % Page;
        } else {
            p = image_table(&exe, pos, take);
        }
        if (!copied)
            base = p;
        else if (p != base + copied) {
            if (probe)
                return 0;
            if (!cpu || n > sizeof operand || n != copied + take)
                fail("noncontiguous code span", off);
            memcpy(operand, base, copied);
            memcpy(operand + copied, p, take);
            return operand;
        }
        copied += take;
    }
    return base;
}
