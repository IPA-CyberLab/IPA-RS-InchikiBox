// Some linkers include referenced tables and strings after the null
// descriptor in the import directory's declared byte range. Only accept
// complete, disjoint records plus zero padding in that extra span.
enum { ImportLimit = 4096, DescriptorLimit = 15 };
typedef struct {
    u64 begin, extra, end;
    u64 claimed[ImportLimit / 64];
    unsigned records;
} ImportSpan;
static u64 import_terminator(u64 start, u64 bytes) {
    for (unsigned i = 0; i <= DescriptorLimit && 20 * (i + 1) <= bytes; i++) {
        u64 at = start + i * 20;
        if (!rva(at, 8) && !rva(at + 8, 8) && !rva(at + 16, 4)) {
            if (!i)
                fail("empty import directory", start);
            return at;
        }
        if (!rva(at, 4) || !rva(at + 12, 4) || !rva(at + 16, 4))
            fail("invalid import descriptor", at);
    }
    fail("import terminator", start);
}
static void claim_import(ImportSpan *span, u64 address, unsigned bytes) {
    if (address >= span->end || address + bytes <= span->begin)
        return;
    if (address < span->extra || address + bytes > span->end)
        fail("partial import record", address);
    for (unsigned i = 0; i < bytes; i++) {
        unsigned pos = address - span->begin + i;
        u64 bit = 1ull << (pos % 64);
        if (span->claimed[pos / 64] & bit)
            fail("overlapping import record", address);
        span->claimed[pos / 64] |= bit;
    }
    span->records++;
}
static void claim_import_name(ImportSpan *span, u64 address, unsigned hint) {
    if (address >= span->end || address + 128 + hint <= span->begin)
        return;
    char temp[128];
    unsigned n = symbol(temp, address + hint, 0);
    claim_import(span, address, n + hint + 1);
}
// Some linkers retain a group of aligned descriptor references directly
// before each module name. Account for the entire group only when there
// is exactly one copy of this descriptor's RVA per non-null lookup slot.
// A partial or unrelated group remains subject to the padding check.
static void claim_descriptor_refs(ImportSpan *span, u64 descriptor, u64 name, unsigned slots) {
    u64 length = 4ull * slots;
    if (!slots || name % 4 || name >= span->end || name < span->extra + length)
        return;
    u64 begin = name - length;
    for (u64 at = begin; at < name; at += 4)
        if (rva(at, 4) != descriptor)
            return;
    claim_import(span, begin, length);
}
static void finish_import_span(const ImportSpan *span) {
    if (span->extra == span->end)
        return;
    if (!span->records)
        fail("empty import extension", span->extra);
    for (u64 at = span->extra; at < span->end; at++) {
        unsigned pos = at - span->begin;
        if (!(span->claimed[pos / 64] & (1ull << (pos % 64))) && rva(at, 1))
            fail("unclaimed import byte", at);
    }
}
