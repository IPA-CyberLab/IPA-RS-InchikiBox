// Keep guest-owned, non-executable strings in the unused tail of this
// process's environment page, beyond the environment and ANSI command line.
#define START_DATA (ANSI_ARGUMENTS + 2 * CommandUnits)
#define START_TITLE (START_DATA + 2 * DesktopUnits)
#define ANSI_DESKTOP (START_TITLE + 2 * TitleUnits)
#define ANSI_TITLE (ANSI_DESKTOP + 2 * DesktopUnits)
#define START_RESERVED (ANSI_TITLE + 2 * ImageUnits)
#define ANSI_RESERVED (START_RESERVED + 2)
_Static_assert(ANSI_RESERVED + 1 <= VARIABLES + Page, "startup strings");
_Static_assert(TitleUnits <= ImageUnits, "title CP932 capacity");

static struct {
    u64 title;
    u8 console_title[ImageUnits * 2];
    u32 console_title_bytes;
    u64 ansi_streams[3];
    unsigned flags, show, first, ansi_ready;
} startup_info;

static int append_startup(Message *m, const u8 *si, int wide, unsigned flags) {
    u64 desk = decode(si + 16, 8), title = decode(si + 24, 8);
    if (!desk && !title && !(flags & StartShow))
        return 1;
    if (m->n > FileBytes - StartBytes)
        return error(87);
    u8 *p = m->data + m->n;
    unsigned d = 0, t = 0, show = NoStartShow;
    if (desk) {
        if (!guest_text(&desk, wide, p, 2 * DesktopUnits - 2, &d))
            return 0;
        encode(p + d, 2, 0);
        d += 2;
        if (!start_desktop(p, d))
            return error(50);
    }
    if (title) {
        if (!guest_text(&title, wide, p + d, 2 * TitleUnits - 2, &t))
            return 0;
        encode(p + d + t, 2, 0);
        t += 2;
    }
    if (flags & StartShow) {
        show = decode(si + 64, 2);
        if (show > 11 || show == 10)
            return error(87);
    }
    u8 *end = p + d + t;
    encode(end, 2, d);
    encode(end + 2, 2, t);
    encode(end + 4, 2, show);
    m->n += d + t + StartTail;
    m->c |= StartExtra;
    return 1;
}
static void startup_ansi(u64 address, const u8 *src, unsigned size) {
    u8 *text = access_at(address, size, W);
    text[ansi_bytes(src, size - 2, text)] = 0;
}
static void prepare_startup(const GuestImage *image, const u8 *p, unsigned n, int redirect) {
    if (n && start_bytes(p, n) != n)
        fail("child startup data", n);
    unsigned d = n ? decode(p + n - 6, 2) : 0;
    unsigned t = n ? decode(p + n - 4, 2) : 0;
    unsigned show = n ? decode(p + n - 2, 2) : NoStartShow;
    const u8 *desktop = d ? p : (const u8 *)station_desktop;
    const u8 *title = t ? p + d : (const u8 *)image->path;
    d = d ? d : sizeof station_desktop;
    unsigned title_bytes = t ? t : (image->length + 1) * 2;
    startup_info.title = t ? START_TITLE : IMAGE_PATH;
    if (title_bytes < 2 || title_bytes > sizeof startup_info.console_title)
        fail("startup console title", title_bytes);
    memcpy(startup_info.console_title, title, title_bytes);
    startup_info.console_title_bytes = title_bytes - 2;
    startup_info.flags = (redirect ? StartStandard : 0) | (show != NoStartShow ? StartShow : 0);
    startup_info.show = show == NoStartShow ? 0 : show;
    startup_info.first = show != NoStartShow;
    startup_info.ansi_ready = 0;
    for (unsigned i = 0; i < 3; i++)
        save(PROCESS_PARAMETERS + 32 + i * 8, 8, standard[i]);
    save(PROCESS_PARAMETERS + 164, 4, startup_info.flags);
    save(PROCESS_PARAMETERS + 168, 4, startup_info.show);
    process_string(PROCESS_PARAMETERS + 176, startup_info.title, title, title_bytes - 2);
    process_string(PROCESS_PARAMETERS + 192, START_DATA, desktop, d - 2);
    // Both APIs expose a stable non-null lpReserved in the reference.
    // Keep it private, separate from the optional binary data at offset 72.
    process_string(PROCESS_PARAMETERS + 208, START_RESERVED, (const u8 *)u"", 0);
    save(ANSI_RESERVED, 1, 0);
    startup_ansi(ANSI_TITLE, title, title_bytes);
    startup_ansi(ANSI_DESKTOP, desktop, d);
}
static u64 get_startup(u64 dest, int wide) {
    u8 *s = access_at(dest, 104, W);
    memset(s, 0, 104);
    encode(s, 4, 104);
    encode(s + 8, 8, wide ? START_RESERVED : ANSI_RESERVED);
    encode(s + 16, 8, wide ? START_DATA : ANSI_DESKTOP);
    encode(s + 24, 8, wide ? startup_info.title : ANSI_TITLE);
    encode(s + 60, 4, startup_info.flags);
    encode(s + 64, 2, startup_info.show);
    if (startup_info.flags & StartStandard) {
        // The ANSI result persists across later SetStdHandle calls.
        if (!wide && !startup_info.ansi_ready) {
            memcpy(startup_info.ansi_streams, standard, sizeof standard);
            startup_info.ansi_ready = 1;
        }
        const u64 *handles = wide ? standard : startup_info.ansi_streams;
        for (unsigned i = 0; i < 3; i++)
            encode(s + 80 + i * 8, 8, handles[i]);
    }
    return 0;
}
