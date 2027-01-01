// FILE_RENAME_INFORMATION and FILE_RENAME_INFO are LLP64 on both guests.
// FileName begins at byte 20 even though the fixed structure size is 24.
static u32 rename_file(u64 handle, u64 input, unsigned size, unsigned kind) {
    if (size < 24)
        return 24;
    const u8 *header = access_at(input, 20, R);
    unsigned flags = kind == 65 || kind == 22 ? decode(header, 4) : !!header[0];
    if (flags & ~0x43u)
        return 50;
    u64 root = decode(header + 8, 8);
    unsigned bytes = decode(header + 16, 4);
    if (!bytes || bytes % 2 || bytes > size - 20)
        return 87;
    if (bytes > 520)
        return 206;
    if (root >> 32)
        return 6;
    Message m = {.op = RenameDisk, .value = handle, .a = flags, .b = root};
    if (kind == 3 || kind == 22) {
        if (root)
            return 87;
        // Win32 resolves a terminated DOS path relative to the current
        // directory. Never search beyond the caller's structure size.
        unsigned n = 0, available = (size - 20) / 2;
        u8 path_bytes[520];
        for (;;) {
            if (n == available)
                return 87;
            u16 c = load(input + 20 + 2 * n, 2);
            if (!c)
                break;
            if (n == sizeof path_bytes / 2)
                return 206;
            encode(path_bytes + 2 * n, 2, c);
            n++;
        }
        ResolvedPath path;
        if (!resolve_counted(path_bytes, 2 * n, 0, &path))
            return last_error;
        if (!path.relative.ch[0] || path.trailing)
            return 5;
        put_path(&m, &path.relative);
    } else {
        const u8 *text = access_at(input + 20, bytes, R);
        if (decode(text, 2) == '\\') {
            if (root)
                return 87;
            unsigned prefix = 0;
            if (!native_mount(text, bytes, &prefix) || bytes == prefix)
                return 3;
            text += prefix;
            bytes -= prefix;
        } else if (!root)
            m.c = 1;
        if (bytes >= 2 * NameUnits)
            return 206;
        memcpy(m.data, text, bytes);
        m.n = bytes;
    }
    return rpc(&m) ? 0 : m.error;
}
