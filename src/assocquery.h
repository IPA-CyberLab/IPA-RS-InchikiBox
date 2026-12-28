// SHLWAPI queries are confined to the session's own software classes.
// Sizes include the trailing zero and count UTF-16 units or ANSI bytes.
enum {
    AssocNoTruncate = 0x20,
    AssocCommand = 1,
    AssocExecutable = 2,
    AssocDocName = 3,
    AssocProgId = 20,
    AssocPointer = 0x80004003u,
    AssocUnsupported = 0x80004001u
};
static u32 assoc_query(const u64 *a, int wide) {
    u32 flags = a[0], field = a[1];
    if (!a[2] || !a[5])
        return ShellArgument;
    if (flags & ~AssocNoTruncate)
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
    if (!class_default(value, bytes, 0, value, &bytes))
        return 0x80070000u | last_error;
    if (field == AssocDocName && !class_default(value, bytes, 0, value, &bytes))
        return 0x80070000u | last_error;
    const u8 *data = value;
    if (command) {
        if (!open_verb(a[3], wide) || !approved_command(value, bytes, value, &bytes))
            return 0x80070000u | last_error;
        if (field == AssocExecutable) {
            data = (const u8 *)image_paths[1].path;
            bytes = image_paths[1].length * 2;
        }
    }
    u32 needed = (wide ? bytes / 2 : ansi_bytes(data, bytes, 0)) + 1;
    if (!a[4]) {
        save(a[5], 4, needed);
        return 1; // S_FALSE
    }
    u32 capacity = load(a[5], 4);
    if (capacity < needed) {
        save(a[5], 4, needed);
        return AssocPointer;
    }
    if (text_result(data, bytes, wide, a[4], capacity, 1) != needed)
        return ShellFailure;
    save(a[5], 4, needed);
    return 0;
}
