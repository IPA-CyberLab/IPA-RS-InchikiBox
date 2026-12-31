// One inactive virtual console per worker. Its startup title is copied
// at launch so neither a PEB edit nor a later SetConsoleTitle can change
// the original. No title is ever sent to the Linux terminal.
enum { ConsoleTitleLimit = 65536 };
static u8 console_title[ConsoleTitleLimit];
static u32 console_title_bytes;
static int title_changed;
static u32 set_console_title(u64 address, int wide) {
    if (!address)
        return error(87);
    unsigned unit = wide ? 2 : 1;
    unsigned length = 0;
    while (length < ConsoleTitleLimit && load(address + length, unit))
        length += unit;
    if (length == ConsoleTitleLimit)
        return error(206);
    const u8 *in = length ? access_at(address, length, R) : 0;
    unsigned bytes = 0;
    if (wide) {
        if (length)
            memcpy(console_title, in, length);
        bytes = length;
    } else {
        // Keep an old title intact if the last sequence is malformed.
        for (unsigned i = 0; i < length;) {
            unsigned used;
            u32 cp = screen_decode(in + i, length - i, &used);
            if (cp == ~0u)
                return error(1113);
            unsigned n = encode_utf16(cp, nls_work.bytes + bytes);
            if (bytes + 2 * n >= ConsoleTitleLimit)
                return error(206);
            bytes += n * 2;
            i += used;
        }
        memcpy(console_title, nls_work.bytes, bytes);
    }
    console_title_bytes = bytes;
    title_changed = 1;
    return 1;
}
static u32 get_console_title(u64 dest, u32 capacity, int wide, int original) {
    if (!dest || !capacity)
        return error(87);
    int startup = original || !title_changed;
    const u8 *text = startup ? startup_info.console_title : console_title;
    unsigned bytes = startup ? startup_info.console_title_bytes : console_title_bytes;
    unsigned length = bytes / 2, copied = length < capacity ? length : capacity - 1;
    if (!wide) {
        // Convert the complete title even on truncation. Return its full
        // encoded size, never split a multibyte character before the NUL.
        _Static_assert(sizeof nls_work.bytes >= ConsoleTitleLimit * 2, "console title scratch");
        length = copied = 0;
        for (unsigned i = 0; i < bytes;) {
            unsigned units;
            u32 cp = decode_utf16(text + i, (bytes - i) / 2, &units);
            if (cp == ~0u)
                return error(1113);
            u8 *out = nls_work.bytes + length;
            unsigned n = console_output_page == UTF8 ? encode_utf8(cp, out) : encode_sjis(cp, out);
            if (!n)
                return error(1113);
            length += n;
            if (length < capacity)
                copied = length;
            i += 2 * units;
        }
        text = nls_work.bytes;
    }
    unsigned unit = wide ? 2 : 1;
    u8 *p = access_at(dest, (copied + 1) * unit, W);
    memcpy(p, text, copied * unit);
    encode(p + copied * unit, unit, 0);
    return length;
}
static u64 console_dispatch(unsigned id, const u64 *a) {
    switch (id) {
    case ApiSetConsoleCtrlHandler:
    case ApiGenerateConsoleCtrlEvent:
        return control_request(id, a);
    case ApiGetConsoleProcessList:
        if (!a[0] || !(u32)a[1])
            return error(87);
        if (exe.subsystem != 3)
            return error(InvalidHandle);
        // The shared parent/child console membership is not implemented.
        // --session gives each independent PE its own virtual console.
        if (child_mode)
            return error(50);
        save(a[0], 4, process_id);
        return 1;
    case ApiSetConsoleTitleW:
    case ApiSetConsoleTitleA:
        if (exe.subsystem != 3)
            return error(InvalidHandle);
        return set_console_title(a[0], id == ApiSetConsoleTitleW);
    case ApiGetConsoleTitleA:
    case ApiGetConsoleTitleW:
    case ApiGetConsoleOriginalTitleA:
    case ApiGetConsoleOriginalTitleW:
        if (exe.subsystem != 3)
            return error(InvalidHandle);
        return get_console_title(
            a[0], a[1], id == ApiGetConsoleTitleW || id == ApiGetConsoleOriginalTitleW,
            id == ApiGetConsoleOriginalTitleA || id == ApiGetConsoleOriginalTitleW);
    default:
        return console_api(id, a);
    }
}
