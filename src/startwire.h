// Optional suffix of Launch and CommandLine. The only station accessible
// to the worker is its own virtual desktop. No name selects a host object.
// Strings are UTF-16LE, with lengths in bytes including the terminating NUL.
// Zero length denotes an omitted pointer. The tail is three little-endian
// words: desktop bytes, title bytes and show command (or no override).
enum {
    StartShow = 1,
    StartStandard = 0x100,
    StartExtra = 4,
    NoStartShow = 0xffff,
    DesktopUnits = 16,
    TitleUnits = 152,
    StartTail = 6,
    StartBytes = 2 * (DesktopUnits + TitleUnits) + StartTail
};
static const u16 station_desktop[] = u"WinSta0\\Default";
_Static_assert(sizeof station_desktop == 2 * DesktopUnits, "default desktop");
static int start_string(const u8 *s, unsigned bytes) {
    for (unsigned i = 0; i < bytes; i += 2)
        if ((decode(s + i, 2) == 0) != (i + 2 == bytes))
            return 0;
    return 1;
}
static int start_desktop(const u8 *s, unsigned bytes) {
    if (bytes <= 2)
        return 1;
    const u16 simple[] = u"Default";
    return !env_order(s, bytes, (const u8 *)station_desktop, sizeof station_desktop) ||
           !env_order(s, bytes, (const u8 *)simple, sizeof simple);
}
static unsigned start_bytes(const u8 *data, unsigned n) {
    if (n < StartTail)
        return 0;
    const u8 *end = data + n;
    unsigned desk = decode(end - 6, 2), title = decode(end - 4, 2), show = decode(end - 2, 2);
    if ((desk | title) & 1 || desk > 2 * DesktopUnits || title > 2 * TitleUnits ||
        desk + title > n - StartTail || (show != NoStartShow && (show > 11 || show == 10)))
        return 0;
    unsigned bytes = desk + title + StartTail;
    const u8 *p = end - bytes;
    if (!start_string(p, desk) || !start_desktop(p, desk) || !start_string(p + desk, title))
        return 0;
    return bytes;
}
