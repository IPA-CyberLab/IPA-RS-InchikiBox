// SHLWAPI queries are confined to the session's own software classes.
// Sizes include the trailing zero and count UTF-16 units or ANSI bytes.
enum {
    AssocNoTruncate = 0x20,
    AssocIgnoreUnknown = 0x400,
    AssocCommand = 1,
    AssocExecutable = 2,
    AssocDocName = 3,
    AssocProgId = 20,
    AssocPointer = 0x80004003u,
    AssocUnsupported = 0x80004001u
};
// The ANSI wrapper has different sizing and clipping rules. Windows reports
// an allocation bound of two bytes per UTF-16 unit on a NULL ANSI output,
// even for a purely ASCII value. It counts bytes actually written otherwise.
static u32 assoc_output(const u8 *text, unsigned bytes, int wide, u32 flags, u64 dest, u64 count) {
    unsigned units = bytes / 2 + 1;
    if (!dest) {
        save(count, 4, wide ? units : 2 * units);
        return 1; // S_FALSE
    }
    u32 capacity = load(count, 4);
    if (!wide) {
        u8 encoded[ValueBytes + 1];
        if (bytes > ValueBytes)
            return ShellFailure;
        unsigned n = ansi_bytes(text, bytes, encoded);
        if (capacity <= n) {
            // Do not end an ANSI string between the bytes of a CP932 character.
            unsigned used, offset = 0;
            while (offset + 1 < capacity) {
                decode_sjis(encoded + offset, n - offset, &used);
                if (!used || used >= capacity - offset)
                    break;
                offset += used;
            }
            n = offset;
        }
        if (capacity) {
            encoded[n++] = 0;
            memcpy(access_at(dest, n, W), encoded, n);
        }
        save(count, 4, n);
        return 0;
    }
    u32 result = 0;
    unsigned copied = units;
    if (capacity < units) {
        if (flags & AssocNoTruncate) {
            result = AssocPointer;
            copied = capacity != 0;
        } else {
            result = capacity ? 0x8007007au : ShellArgument;
            copied = capacity;
        }
    }
    if (copied) {
        u8 *p = access_at(dest, 2 * copied, W);
        memcpy(p, text, 2 * (copied - 1));
        encode(p + 2 * (copied - 1), 2, 0);
    }
    save(count, 4, units);
    return result;
}

static u32 assoc_query(const u64 *a, int wide) {
    u32 flags = a[0], field = a[1];
    if (!a[2] || !a[5])
        return ShellArgument;
    if (flags & ~(AssocNoTruncate | AssocIgnoreUnknown))
        return AssocUnsupported;
    int command = field == AssocCommand || field == AssocExecutable;
    if (!command && field != AssocDocName && field != AssocProgId)
        return AssocUnsupported;
    if (!command && a[3])
        return ShellArgument;
    u64 input = a[2];
    unsigned bytes;
    u8 value[ValueBytes];
    if (!guest_text(&input, wide, value, sizeof value, &bytes))
        return 0x80070000u | last_error;
    if (bytes < 4 || decode(value, 2) != '.')
        return AssocUnsupported;
    int missing;
    if (!class_lookup(value, bytes, 0, value, &bytes, &missing)) {
        // The fallback is informational only. Never route an open or a
        // command query through Unknown, or hide a malformed registry value.
        if (missing && field == AssocProgId) {
            if (!(flags & AssocIgnoreUnknown)) {
                static const u16 fallback[] = u"Unknown";
                return assoc_output((const u8 *)fallback, sizeof fallback - 2, wide, flags, a[4],
                                    a[5]);
            }
            if (wide && a[4] && load(a[5], 4))
                save(a[4], 2, 0);
        }
        return 0x80070000u | last_error;
    }
    if (field == AssocDocName && !class_default(value, bytes, 0, value, &bytes))
        return 0x80070000u | last_error;
    const u8 *data = value;
    if (command) {
        unsigned slot;
        if (!open_verb(a[3], wide) || !approved_command(value, bytes, value, &bytes, &slot))
            return 0x80070000u | last_error;
        if (field == AssocExecutable) {
            data = (const u8 *)image_paths[slot].path;
            bytes = image_paths[slot].length * 2;
        }
    }
    return assoc_output(data, bytes, wide, flags, a[4], a[5]);
}
