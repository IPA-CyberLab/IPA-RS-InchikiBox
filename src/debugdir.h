// The sections have passed file bounds and access-mode checks. Require
// the whole metadata span to be present in one read-only raw section.
static u64 immutable_payload(u64 sections, unsigned count, u64 rva, u64 bytes, int config) {
    for (unsigned i = 0; i < count; i++) {
        u64 row = sections + 40 * i;
        u64 va = field(row + 12, 4), raw = field(row + 16, 4);
        if (rva < va || rva - va >= raw)
            continue;
        if (bytes > raw - (rva - va))
            fail(config ? "load configuration extent" : "debug record extent", rva);
        if ((field(row + 36, 4) & 0xe0000000u) != 0x40000000u)
            fail(config ? "load configuration protection" : "debug record protection", rva);
        return field(row + 20, 4) + (rva - va);
    }
    fail(config ? "unmapped load configuration" : "unmapped debug record", rva);
}
// Validate debug records before the in-place move. Never use a path to
// open a host file, load symbols or contact a server.
static u64 debug_offset(u64 sections, unsigned count, u64 rva, u64 bytes) {
    return immutable_payload(sections, count, rva, bytes, 0);
}
static void debug_disjoint(u64 directories, u64 rva, u64 bytes) {
    for (unsigned i = 0; i < 16; i++) {
        if (i == 4 || i == 6)
            continue;
        u64 other = field(directories + i * 8, 4), size = field(directories + i * 8 + 4, 4);
        if (size && rva < other + size && other < rva + bytes)
            fail("debug record overlaps directory", i);
    }
}
static void debug_directory(u64 sections, unsigned count, u64 directories) {
    u64 table = field(directories + 48, 4), bytes = field(directories + 52, 4);
    if (!table && !bytes)
        return;
    enum { MaxDebugEntries = 32 };
    if (!table || table % 4 || !bytes || bytes % 28 || bytes > 28 * MaxDebugEntries)
        fail("debug directory layout", table);
    debug_disjoint(directories, table, bytes);
    u64 raw = debug_offset(sections, count, table, bytes);
    u64 begin[MaxDebugEntries + 1], end[MaxDebugEntries + 1];
    begin[0] = table;
    end[0] = table + bytes;
    unsigned used = 1;
    for (u64 row = raw; row < raw + bytes; row += 28) {
        u32 kind = field(row + 12, 4);
        u64 n = field(row + 16, 4), address = field(row + 20, 4), pos = field(row + 24, 4);
        if (field(row, 4))
            fail("debug directory reserved", row);
        // CODEVIEW, VC_FEATURE and POGO describe symbols, build metrics
        // and optimization data. REPRO can have an empty payload. Never
        // discard execution policy such as EX_DLLCHARACTERISTICS.
        if (kind != 2 && kind != 12 && kind != 13 && kind != 16)
            fail("unsupported debug type", kind);
        if (kind == 16 && !n && !address && !pos)
            continue;
        if (!n || n > 1024 * 1024 || !address || !pos)
            fail("debug payload layout", row);
        if (debug_offset(sections, count, address, n) != pos)
            fail("debug file offset", pos);
        debug_disjoint(directories, address, n);
        for (unsigned i = 0; i < used; i++)
            if (address < end[i] && begin[i] < address + n)
                fail("overlapping debug records", address);
        begin[used] = address;
        end[used++] = address + n;
        if (kind == 2) {
            if (n < 26 || n > 4096 || field(pos, 4) != 0x53445352u || !field(pos + 20, 4))
                fail("CodeView record", address);
            // Some linkers pad the name with zeroes.
            u64 at = pos + 24;
            if (!field(at, 1))
                fail("empty CodeView path", address);
            while (at < pos + n && field(at, 1))
                at++;
            if (at == pos + n)
                fail("unterminated CodeView path", address);
            while (at < pos + n)
                if (field(at++, 1))
                    fail("CodeView padding", address);
        }
        if (kind == 16 && (n < 4 || field(pos, 4) != n - 4))
            fail("debug reproducibility length", n);
    }
}
