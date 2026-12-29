// Public PE control-flow guard records. We instrument no guest code:
// the compiler's own calls go through read-only slots fixed up here.
// The target table is not in the import address range or in writable
// storage and remains valid only while its owning image is attached.
#define GUARD_CHECK (CTRL_GATE + 512u * GateStride)
#define GUARD_DISPATCH (GUARD_CHECK + GateStride)
#define GUARD_AUX (GUARD_DISPATCH + GateStride)
enum { AuxiliaryGuards = 5 };
static _Noreturn void unsupported_guard(unsigned slot) {
    static const char *const reason[AuxiliaryGuards] = {
        "unsupported Guard XFG check", "unsupported Guard XFG dispatch",
        "unsupported Guard XFG table dispatch", "unsupported CastGuard",
        "unsupported Guard memcpy"};
    fail(reason[slot], pc);
}
static int guard_code(const Module *m, u64 offset) {
    return offset < m->extent && (!arm || !(offset % 4)) && image_mode(m, offset / Page) == (R | X);
}
static u32 guard_data(Module *m, u64 sections, unsigned count, u64 address, u64 bytes) {
    u64 offset = address - m->va;
    if (!bytes || offset >= m->extent || bytes > m->extent - offset)
        fail("Guard CF metadata bounds", offset);
    immutable_payload(sections, count, offset, bytes, 1);
    config_disjoint(m, offset, bytes, 16);
    // None of the loader-written call slots or checked tables may
    // double as the read-only landing point of a volatile hint.
    u64 hint = decode(image_table(m, m->dir[10] + VolatileVA, 8), 8);
    if (hint && address < hint + HintAlignment && hint < address + bytes)
        fail("volatile metadata overlaps Guard CF", offset);
    return offset;
}
static u32 guard_slot(Module *m, u64 sections, unsigned count, u64 address, unsigned table,
                      unsigned bytes, int inactive_cast) {
    u32 offset = guard_data(m, sections, count, address, 8);
    if (offset % 8 || (offset < table + bytes && table < offset + 8))
        fail("Guard CF slot placement", offset);
    u64 original = decode(image_table(m, offset, 8), 8);
    // A disabled CastGuard can have a reserved OS failure-mode
    // pointer with no initializer. Its slot still has to be distinct
    // and immutable. It receives the same trap as other unused slots.
    if (!(inactive_cast && !original) && !guard_code(m, original - m->va))
        fail("Guard CF slot initializer", offset);
    return offset;
}
// A second, equally strided table can enumerate imports whose addresses
// the application takes. Their entries refer to IAT slots, never to host
// functions. Validate before bind_imports changes any slot.
static void guard_imports(Module *m, const u8 *config, u32 flags, u64 sections, unsigned count,
                          u32 table, unsigned bytes, unsigned check, unsigned dispatch) {
    u64 base = decode(config + 160, 8), n = decode(config + 168, 8);
    if (!base && !n)
        return;
    unsigned stride = 4 + (flags >> 28);
    if (!(flags & 0x4000) || !base || !n || n > 512 || n > m->size[12] / 8)
        fail("Guard CF taken import count", n);
    unsigned length = n * stride;
    u32 start = guard_data(m, sections, count, base, length);
    if ((start < table + bytes && table < start + length) ||
        (start < check + 8 && check < start + length) ||
        (dispatch && start < dispatch + 8 && dispatch < start + length))
        fail("Guard CF import metadata overlap", start);
    const u8 *records = image_table(m, start, length);
    u32 last = 0;
    for (unsigned i = 0; i < n; i++) {
        const u8 *row = records + stride * i;
        u32 slot = decode(row, 4);
        if ((stride == 5 && row[4]) || slot % 8 || slot <= last || slot < m->dir[12] ||
            (u64)slot + 8 > m->dir[12] + m->size[12] || !decode(image_table(m, slot, 8), 8))
            fail("Guard CF taken import entry", i);
        last = slot;
    }
}
// Some PE32+ images reserve these indirect call slots without enabling
// the corresponding instrumentation. Only accept an immutable slot with
// a local code initializer or an inactive CastGuard zero. Never forward
// calls to an unchecked fallback.
static void guard_reservations(Module *m, const u8 *config, u32 flags, u64 sections, unsigned count,
                               unsigned table, unsigned bytes, unsigned check, unsigned dispatch) {
    unsigned slots[AuxiliaryGuards] = {0};
    u64 imports = decode(config + 160, 8) - m->va;
    // guard_imports has already checked the bounds and count.
    u64 length = decode(config + 168, 8) * (4 + (flags >> 28));
    for (unsigned i = 0; i < AuxiliaryGuards; ++i) {
        u64 address = decode(config + 280 + i * 8, 8);
        if (!address)
            continue;
        int inactive_cast = i == 3 && !(flags & 0x01000000);
        u32 rva = guard_slot(m, sections, count, address, table, bytes, inactive_cast);
        if (rva == check || rva == dispatch ||
            (length && rva < imports + length && imports < rva + 8))
            fail("Guard CF auxiliary slot overlap", rva);
        for (unsigned j = 0; j < i; ++j)
            if (slots[j] == rva)
                fail("Guard CF duplicate auxiliary slot", rva);
        slots[i] = rva;
    }
    if (!!slots[0] != !!slots[1] || !!slots[0] != !!slots[2])
        fail("incomplete Guard XFG slots", m->va);
    for (unsigned i = 0; i < AuxiliaryGuards; ++i)
        if (slots[i])
            encode(image_table(m, slots[i], 8), 8, GUARD_AUX + i * GateStride);
}
static void prepare_guard(Module *m, const u8 *config, u32 flags, u64 sections, unsigned count) {
    if (flags & 0x00800000)
        fail("unsupported Guard XFG enabled", flags);
    if (flags & 0x01000000)
        fail("unsupported CastGuard enabled", flags);
    if (flags & 0x02000000)
        fail("unsupported Guard memcpy enabled", flags);
    // Supporting export suppression metadata is distinct from activating
    // process-wide export suppression. Reject the latter for now.
    if ((flags & 0x500) != 0x500 || (flags & ~0x10017d00u) ||
        ((flags & 0x2000) && !(flags & 0x1000)))
        fail("unsupported Guard CF flags", flags);
    if ((flags & 0x1000) && m->size[13])
        fail("unsupported protected delay imports", m->dir[13]);
    u64 check = decode(config + 112, 8), dispatch = decode(config + 120, 8);
    u64 base = decode(config + 128, 8), n = decode(config + 136, 8);
    if (!check || dispatch % 8 || check == dispatch)
        fail("Guard CF check and dispatch", 0);
    if (!n || n > 4096)
        fail("Guard CF function count", n);
    unsigned stride = 4 + (flags >> 28);
    unsigned bytes = stride * n;
    u32 table = guard_data(m, sections, count, base, bytes);
    const u8 *data = image_table(m, table, bytes);
    u32 previous = 0;
    for (unsigned i = 0; i < n; i++) {
        u32 target = decode(data + stride * i, 4);
        unsigned attributes = stride == 5 ? data[stride * i + 4] : 0;
        if ((attributes & ~3u) ||
            ((attributes & 2) && (!(flags & 0x4000) || target % 16 || !m->size[0])))
            fail("Guard CF function attributes", i);
        if (target <= previous || !guard_code(m, target))
            fail("Guard CF function table", i);
        previous = target;
    }
    unsigned first = guard_slot(m, sections, count, check, table, bytes, 0);
    unsigned second = dispatch ? guard_slot(m, sections, count, dispatch, table, bytes, 0) : 0;
    guard_imports(m, config, flags, sections, count, table, bytes, first, second);
    guard_reservations(m, config, flags, sections, count, table, bytes, first, second);
    m->guard_flags = flags;
    m->guard_table = table;
    m->guard_count = n;
    // A native ARM64 producer can reserve a second slot even though
    // its checked calls use X15. Do not leave the image's fallback
    // callable through it. The dispatch gate traps on that ISA.
    m->guard_dispatch = !!dispatch;
    encode(image_table(m, first, 8), 8, GUARD_CHECK);
    if (second)
        encode(image_table(m, second, 8), 8, GUARD_DISPATCH);
}
static int allowed_guard_target(u64 address) {
    Module *m = module_at(address);
    if (!m)
        return 0;
    u64 offset = address - m->va;
    if (address - SYSTEM_START < SystemSpan * SystemLimit) {
        // Admit only already-bound, exact guest service entry points.
        unsigned module = (address - SYSTEM_START) / SystemSpan;
        u64 slot = offset - SystemText;
        return slot < ApiCount * GateStride && !(slot % GateStride) &&
               (imports[slot / GateStride] & (1u << module));
    }
    if (!m->guard_count || !guard_code(m, offset))
        return 0;
    u32 low = 0, high = m->guard_count;
    unsigned stride = 4 + (m->guard_flags >> 28);
    const u8 *table = image_table(m, m->guard_table, stride * high);
    while (low < high) {
        unsigned middle = low + (high - low) / 2;
        const u8 *record = table + stride * middle;
        u32 target = decode(record, 4);
        if (target == offset)
            return stride == 4 || !(record[4] & 1); // IMAGE_GUARD_FLAG_FID_SUPPRESSED
        if (target < offset)
            low = middle + 1;
        else
            high = middle;
    }
    return 0;
}
// The checker preserves all guest arguments. AMD64 dispatch tail-jumps
// through RAX with the original return address still on the guest stack.
// Classic ARM64 checks X15 and returns to the compiler's branch site.
static void guard_call(void) {
    int dispatch = pc == GUARD_DISPATCH;
    if (arm && dispatch)
        fail("unsupported ARM64 Guard CF dispatch", pc);
    if (arm ? (reg[31] & 15) : (reg[4] & 15) != 8)
        fail("Guard CF stack alignment", pc);
    u64 caller = arm ? reg[30] : load(reg[4], 8);
    Module *m = module_at(caller);
    if (!m || !m->guard_count || !guard_code(m, caller - m->va) || (dispatch && !m->guard_dispatch))
        fail("unpublished Guard CF entry", pc);
    u64 target = arm ? reg[15] : reg[dispatch ? 0 : 1];
    if (!allowed_guard_target(target))
        fail("Guard CF target", target);
    pc = dispatch ? target : caller;
    if (!dispatch && !arm)
        reg[4] += 8;
}
