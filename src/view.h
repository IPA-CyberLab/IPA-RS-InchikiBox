// The interpreter never maps another process's bytes into its host memory.
// A bounded snapshot lasts just one instruction or I/O copy fragment.
static int executing;
static unsigned reserved_revision;
static struct {
    u64 base;
    unsigned slot, length, revision, low, high;
    u8 bytes[ViewTransfer];
} transfer_view;
static unsigned checked_view(u64 addr, u64 n, int mode) {
    u64 off = addr - VIEW_BASE;
    if (off >= VIEW_SPAN)
        fail("unmapped view", addr);
    unsigned index = off / ViewStep, start = off % ViewStep;
    GuestView *v = &mappings[index];
    if (!n || start >= v->length || n > v->length - start)
        fail("mapped view bounds", addr);
    if ((mode & v->rights) != (unsigned)mode)
        fail("mapped view permission", addr);
    return index;
}
static u8 *section_access(u64 addr, u64 n, int mode) {
    unsigned slot = checked_view(addr, n, mode);
    if (!executing)
        fail("unsupported API argument in mapped view", addr);
    if (!transfer_view.slot) {
        unsigned offset = (addr - VIEW_BASE) % ViewStep;
        unsigned left = mappings[slot].length - offset;
        Message m = {.op = AcquireView,
                     .a = offset,
                     .value = slot + 1,
                     .n = left < ViewTransfer ? left : ViewTransfer};
        unsigned asked = m.n;
        if (rpc(&m) != slot + 1 || m.n != asked)
            fail("mapped load", addr);
        transfer_view.slot = slot + 1;
        transfer_view.base = addr;
        transfer_view.length = m.n;
        transfer_view.revision = m.a;
        transfer_view.low = m.n;
        transfer_view.high = 0;
        memcpy(transfer_view.bytes, m.data, m.n);
        if (exclusive_bytes && reservation - (VIEW_BASE + slot * ViewStep) < ViewStep &&
            reserved_revision != m.a)
            exclusive_bytes = 0;
    }
    u64 delta = addr - transfer_view.base;
    if (delta >= transfer_view.length || n > transfer_view.length - delta)
        fail("multiple mapped ranges in one instruction", addr);
    if (mode & W) {
        if (delta < transfer_view.low)
            transfer_view.low = delta;
        if (delta + n > transfer_view.high)
            transfer_view.high = delta + n;
    }
    return transfer_view.bytes + delta;
}
static void end_access(void) {
    Message m = {.op = FinishView, .value = transfer_view.slot};
    if (transfer_view.high) {
        m.a = transfer_view.low;
        m.n = transfer_view.high - transfer_view.low;
        memcpy(m.data, transfer_view.bytes + m.a, m.n);
    }
    if (exclusive_bytes && reservation - transfer_view.base < transfer_view.length)
        reserved_revision = transfer_view.revision;
    if (rpc(&m) != transfer_view.slot)
        fail("mapped store", transfer_view.base);
    transfer_view.slot = 0;
}
// Validate the entire range before a stream can advance. Release the
// grant between fragments, especially before a potentially blocking RPC.
static void io_buffer(u64 addr, u32 n, int mode) {
    if (!n)
        return;
    if (addr - VIEW_BASE < VIEW_SPAN)
        checked_view(addr, n, mode);
    else
        access_at(addr, n, mode);
}
static void copy_buffer(u64 addr, u8 *bytes, u32 n, int mode) {
    while (n) {
        int mapped = addr - VIEW_BASE < VIEW_SPAN;
        unsigned part = mapped && n > ViewTransfer ? ViewTransfer : n;
        executing = 1;
        u8 *p = access_at(addr, part, mode);
        if (mode == R)
            memcpy(bytes, p, part);
        else
            memcpy(p, bytes, part);
        executing = 0;
        if (mapped)
            end_access();
        addr += part;
        bytes += part;
        n -= part;
    }
}
static u64 section_api(unsigned id, const u64 *a) {
    Message m = {0};
    if (id == ApiCreateFileMappingW) {
        if (!a[0])
            return error(6);
        m.value = a[0] == ~0ul ? 0 : a[0];
        if (!default_security(a[1], &m.inherit))
            return 0;
        if ((u32)a[3] || (u32)a[4] > (m.value ? VolumeBytes : FileBytes))
            return error(8);
        m.op = CreateSection;
        m.a = (u32)a[2] & ~0x08000000u; // SEC_COMMIT is the default
        m.b = a[4];
        if (a[5])
            name_argument(&m, a[5]);
        return rpc(&m);
    }
    if (id == ApiOpenFileMappingW) {
        m.inherit = !!(u32)a[1];
        if (!a[2])
            return error(87);
        m.op = FindSection;
        m.a = a[0];
        name_argument(&m, a[2]);
        return rpc(&m);
    }
    if (id == ApiMapViewOfFile) {
        if ((u32)a[3] & (ViewStep - 1))
            return error(1132);
        if ((u32)a[2] || (u32)a[3] || a[4] > ViewStep)
            return error(87);
        m.op = MapSection;
        m.value = a[0];
        m.a = a[1];
        m.b = a[4];
        u64 slot = rpc(&m);
        if (!slot)
            return 0;
        if (slot > ViewCount || mappings[slot - 1].length || !m.a || m.a > ViewStep ||
            (m.b != R && m.b != (R | W)))
            fail("invalid mapped view", slot);
        mappings[slot - 1] = (GuestView){m.a, m.b};
        return VIEW_BASE + (slot - 1) * ViewStep;
    }
    if (id == ApiFlushViewOfFile) {
        u64 off = a[0] - VIEW_BASE;
        if (off >= VIEW_SPAN)
            return error(487);
        unsigned start = off % ViewStep, length = mappings[off / ViewStep].length;
        if (start >= length || a[1] > length - start)
            return error(487);
        m.op = FlushSection;
        m.value = off / ViewStep + 1;
        m.a = start;
        m.b = a[1];
        return rpc(&m);
    }
    if (id == ApiUnmapViewOfFile) {
        u64 off = a[0] - VIEW_BASE;
        if (off >= VIEW_SPAN || off % ViewStep || !mappings[off / ViewStep].length)
            return error(487);
        m.op = UnmapSection;
        m.value = off / ViewStep + 1;
        if (!rpc(&m))
            return 0;
        mappings[off / ViewStep] = (GuestView){0};
        exclusive_bytes = 0;
        return 1;
    }
    fail("unknown section API", id);
}
