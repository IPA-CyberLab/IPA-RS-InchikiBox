// Both APIs use the same per-open enumeration and counted names. Bound
// the output by the largest possible reply, even for a DWORD_MAX capacity.
static u32 query_directory(u64 handle, u32 kind, u32 flags, u64 filter, u64 output, u32 size,
                           unsigned *written) {
    if (!directory_header(kind) || (flags & ~(ScanRestart | ScanSingle)))
        return 0xc00000bbu;
    Message m = {.op = QueryDirectory, .value = handle, .a = kind, .b = flags, .c = size};
    if (filter) {
        unsigned n = load(filter, 2);
        if (!n || n % 2 || n > load(filter + 2, 2) || n >= NameUnits * 2)
            return 0xc0000033u;
        u64 text = load(filter + 8, 8);
        if (!text)
            return 0xc0000005u;
        memcpy(m.data, access_at(text, n, R), n);
        m.n = n;
    }
    if (!output)
        return 0xc0000005u;
    io_buffer(output, size > FileBytes ? FileBytes : size, W);
    u32 status = rpc(&m);
    if (m.n > size)
        fail("directory output length", m.n);
    if (m.n)
        copy_buffer(output, m.data, m.n, W);
    *written = m.n;
    return status;
}
static u32 win_directory(const u64 *a) {
    unsigned kind = a[1], written = 0;
    unsigned info = kind <= 11 ? 37 : kind <= 15 ? 2 : 60;
    unsigned restart = kind == 11 || kind == 15 || kind == 20;
    u32 status = query_directory(a[0], info, restart, 0, a[2], a[3], &written);
    switch (status) {
    case 0:
        return written ? 1 : error(122);
    case ScanEnd:
        return error(18);
    case ScanShort:
        return error(24);
    case ScanOverflow:
        return error(234);
    case 0xc0000022u:
        return error(5);
    case 0xc0000008u:
        return error(6);
    case 0xc000000du:
    case 0xc0000005u:
        return error(87);
    default:
        return error(50);
    }
}
