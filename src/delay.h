// Only an application-supplied PE helper decides when to resolve a delay
// import. Validate the on-disk layout, leave the guest's executable thunks
// and IAT intact, and never consult the host filesystem on first use.
enum { DelayLimit = 15, DelayEntries = 512 };
typedef struct {
    unsigned first, end;
} DelayRange;
typedef struct {
    DelayRange parts[1 + 3 * DelayLimit];
    unsigned used;
} DelayTables;

static void delay_region(u64 at, unsigned count, unsigned mode) {
    if (at < Page || at >= current->extent || !count || count > current->extent - at)
        fail("delay region outside image", at);
    for (unsigned i = at / Page; i <= (at + count - 1) / Page; ++i)
        if (image_mode(current, i) != mode)
            fail("delay region permissions", at);
}
static void delay_disjoint(const DelayTables *tables, u64 at, unsigned count) {
    for (unsigned i = 0; i < 16; ++i) {
        u64 other = current->dir[i];
        if (current->size[i] && at < other + current->size[i] && other < at + count)
            fail("delay field overlaps PE directory", at);
    }
    for (unsigned i = 0; i < tables->used; ++i)
        if (at < tables->parts[i].end && tables->parts[i].first < at + count)
            fail("overlapping delay fields", at);
}
static void delay_part(DelayTables *tables, u64 at, unsigned count, unsigned mode) {
    if (at % 8 || tables->used == 1 + 3 * DelayLimit)
        fail("delay field alignment or count", at);
    delay_region(at, count, mode);
    delay_disjoint(tables, at, count);
    tables->parts[tables->used++] = (DelayRange){at, at + count};
}
static void delay_text(const DelayTables *tables, u64 at, unsigned hint) {
    char name[128];
    delay_region(at, hint + 1, R);
    delay_disjoint(tables, at, hint + 1);
    if (hint && (at & 1))
        fail("unaligned delay hint", at);
    unsigned n = symbol(name, at + hint, 0);
    delay_region(at, hint + n + 1, R);
    delay_disjoint(tables, at, hint + n + 1);
    if (!hint) {
        for (unsigned i = 0; i < n; ++i)
            if (name[i] == '/' || name[i] == '\\' || name[i] == ':')
                fail("delay DLL path", at);
        if (owner_of(at) == NtKernel)
            fail("user/kernel delay import mismatch", at);
    }
}
static void validate_delay_imports(u64 headers) {
    u64 start = current->dir[13], size = current->size[13];
    if (!size)
        return;
    if (start % 4 || size < 64 || size % 32 || size > 32 * (DelayLimit + 1))
        fail("delay descriptor layout", start);
    delay_region(start, size, R);
    for (unsigned i = 0; i < 16; ++i) {
        u64 d = current->dir[i];
        if (i != 13 && current->size[i] && d < start + size && start < d + current->size[i])
            fail("overlapping delay directory", d);
    }
    u64 end = start + size - 32;
    for (unsigned j = 0; j < 32; j += 4)
        if (rva(end + j, 4))
            fail("delay descriptor terminator", end + j);
    // SizeOfHeaders can span more than one guest page.
    DelayTables tables = {.parts = {{0, (headers + Page - 1) & ~(Page - 1ul)}}, .used = 1};
    unsigned entries = 0;
    for (u64 d = start; d < end; d += 32) {
        if (rva(d, 4) != 1)
            fail("delay descriptor must use RVAs", d);
        if (rva(d + 20, 4) || rva(d + 24, 4) || rva(d + 28, 4))
            fail("unsupported delay binding or unload table", d);
        u64 cell = rva(d + 8, 4), iat = rva(d + 12, 4), names = rva(d + 16, 4);
        delay_part(&tables, cell, 8, R | W);
        if (rva(cell, 8))
            fail("nonempty delay module handle", cell);
        for (unsigned i = 0;; i += 8) {
            if (++entries > DelayEntries)
                fail("delay import limit", entries);
            delay_region(iat + i, 8, R | W);
            delay_region(names + i, 8, R);
            u64 target = rva(iat + i, 8), key = rva(names + i, 8);
            if (!target || !key) {
                if (target != key || !i)
                    fail("delay table terminator", iat + i);
                delay_part(&tables, iat, i + 8, R | W);
                delay_part(&tables, names, i + 8, R);
                break;
            }
            // A relocated initial slot must point to code in this image,
            // never to a host address, another DLL or a service gate.
            if (arm && target % 4)
                fail("unaligned ARM64 delay thunk", target);
            delay_region(target - current->va, arm ? 4 : 1, R | X);
            if (key >> 63) {
                if (!(key & 65535) || key & 0x7fffffffffff0000ul)
                    fail("invalid delay ordinal", key);
            }
        }
    }
    // Name bytes may be shared by imports. Check all tables first so that
    // a name cannot refer to a later descriptor's mutable slot or INT.
    for (u64 d = start; d < end; d += 32) {
        delay_text(&tables, rva(d + 4, 4), 0);
        u64 at = rva(d + 16, 4);
        for (u64 key = rva(at, 8); key; key = rva(at += 8, 8))
            if (!(key >> 63))
                delay_text(&tables, key, 2);
    }
}
