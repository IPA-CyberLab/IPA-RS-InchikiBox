// Process-local, inactive text-mode screen buffers. They have no host
// descriptor. In particular, a redirected standard stream never becomes
// a console screen just because it is a character device on Linux.
enum {
    ConsoleColumns = 80,
    ConsoleRows = 25,
    ConsoleCells = ConsoleColumns * ConsoleRows,
    ConsoleBuffers = 4,
    ConsoleBase = 0x61000,
    ConsoleEnd = 0x62000,
    ScreenRead = 0x80000000u,
    ScreenWrite = 0x40000000u,
    ScreenLead = 256,
    ScreenTail = 512,
    ScreenProcess = 1,
    ScreenWrap = 2
};
typedef struct {
    u16 ch, attr;
} ConsoleCell;
typedef struct {
    u32 handle, access, mode, x, y, attr, origin;
    u32 cursor_size, cursor_visible;
    ConsoleCell cells[ConsoleCells];
} TextScreen;
static TextScreen screens[ConsoleBuffers];
static unsigned screen_sequence;
// The private console has its own input and output code pages. Neither
// changes the process ACP, the Linux locale or a redirected byte stream.
static u32 console_input_page = Japanese, console_output_page = Japanese;
static u32 console_page(unsigned id, const u64 *args) {
    if (exe.subsystem != 3)
        return error(InvalidHandle);
    u32 *page = (id == ApiGetConsoleCP || id == ApiSetConsoleCP) ? &console_input_page
                                                                 : &console_output_page;
    if (id == ApiGetConsoleCP || id == ApiGetConsoleOutputCP)
        return *page;
    u32 value = args[0];
    if (!installed_page(value))
        return error(87);
    *page = value;
    return 1;
}
static u32 screen_decode(const u8 *source, unsigned left, unsigned *used) {
    return console_output_page == UTF8 ? decode_utf8(source, left, used)
                                       : decode_sjis(source, left, used);
}
static int screen_range(u64 h) {
    return h >= ConsoleBase && h < ConsoleEnd;
}
static TextScreen *lookup_screen(u64 h, u32 wanted) {
    if (screen_range(h))
        for (unsigned i = 0; i < ConsoleBuffers; i++) {
            TextScreen *s = &screens[i];
            if (s->handle != h)
                continue;
            if ((s->access & wanted) != wanted) {
                error(AccessDenied);
                return 0;
            }
            return s;
        }
    error(InvalidHandle);
    return 0;
}
static u64 create_screen(const u64 *a) {
    u32 access = a[0], share = a[1];
    if (exe.subsystem != 3)
        return error(InvalidHandle), ~0ul;
    if ((u32)a[3] != 1 || a[4] || (access & ~(ScreenRead | ScreenWrite)) || (share & ~3u))
        return error(87), ~0ul;
    u32 inherit = 0;
    if (!default_security(a[2], &inherit))
        return ~0ul;
    if (inherit)
        return error(50), ~0ul;
    for (unsigned i = 0; i < ConsoleBuffers; i++) {
        TextScreen *s = &screens[i];
        if (s->handle)
            continue;
        if (screen_sequence >= (ConsoleEnd - ConsoleBase) / 4)
            break;
        s->handle = ConsoleBase + 4 * screen_sequence++;
        s->access = access;
        s->mode = ScreenProcess | ScreenWrap;
        s->attr = 7;
        s->cursor_size = 25;
        s->cursor_visible = 1;
        s->origin = s->x = s->y = 0;
        for (unsigned j = 0; j < ConsoleCells; j++)
            s->cells[j] = (ConsoleCell){' ', 7};
        return s->handle;
    }
    return error(4), ~0ul;
}
static u32 screen_close(u64 h) {
    TextScreen *s = lookup_screen(h, 0);
    if (!s)
        return 0;
    memset(s, 0, sizeof *s);
    return 1;
}
static int screen_position(u32 xy) {
    unsigned x = xy & 65535, y = xy >> 16;
    if (x >= ConsoleColumns || y >= ConsoleRows)
        return -1;
    return y * ConsoleColumns + x;
}
static u32 screen_info(TextScreen *s, u64 dst) {
    if (!dst)
        return error(87);
    u8 *out = access_at(dst, 22, W);
    u32 size = (ConsoleRows << 16) | ConsoleColumns;
    encode(out, 4, size);
    encode(out + 4, 4, s->x | (s->y << 16));
    encode(out + 8, 2, s->attr);
    encode(out + 10, 4, 0);
    encode(out + 14, 4, size - 0x10001);
    encode(out + 18, 4, size);
    return 1;
}
static void screen_next_row(TextScreen *s) {
    s->x = 0;
    if (++s->y < ConsoleRows)
        return;
    s->y--;
    // A ring of rows avoids copying the whole display for every LF.
    unsigned first = s->origin;
    s->origin = (first + ConsoleColumns) % ConsoleCells;
    for (unsigned i = first; i < first + ConsoleColumns; i++)
        s->cells[i] = (ConsoleCell){' ', s->attr};
}
// Remove the other half of any wide cell that is overwritten in place.
static void clear_pair(TextScreen *s, unsigned at) {
    if ((s->cells[at].attr & ScreenLead) && at % ConsoleColumns + 1 < ConsoleColumns)
        s->cells[at + 1] = (ConsoleCell){' ', s->attr};
    if ((s->cells[at].attr & ScreenTail) && at % ConsoleColumns)
        s->cells[at - 1] = (ConsoleCell){' ', s->attr};
}
static unsigned screen_width(u16 ch) {
    if (ch < 127 || (ch >= 0xff61 && ch <= 0xff9f))
        return 1;
    if ((ch >= 0x3000 && ch <= 0x30ff) || (ch >= 0x4e00 && ch <= 0x9fff) ||
        (ch >= 0xff01 && ch <= 0xff60))
        return 2;
    return 0;
}
static void screen_put(TextScreen *s, u16 c, unsigned width) {
    if (s->x + width > ConsoleColumns) {
        if (s->mode & ScreenWrap)
            screen_next_row(s);
        else
            s->x = ConsoleColumns - width;
    }
    unsigned at = (s->origin + s->y * ConsoleColumns + s->x) % ConsoleCells;
    clear_pair(s, at);
    if (width == 2)
        clear_pair(s, at + 1);
    s->cells[at] = (ConsoleCell){c, s->attr | (width == 2 ? ScreenLead : 0)};
    if (width == 2)
        s->cells[at + 1] = (ConsoleCell){c, s->attr | ScreenTail};
    s->x += width;
    if (s->x == ConsoleColumns) {
        if (s->mode & ScreenWrap)
            screen_next_row(s);
        else
            s->x--;
    }
}
static void screen_emit(TextScreen *s, u16 c) {
    if ((s->mode & ScreenProcess) && c < 32) {
        if (c == '\r')
            s->x = 0;
        else if (c == '\n')
            screen_next_row(s);
        else if (c == '\b') {
            if (s->x)
                s->x--;
        } else if (c == '\t') {
            unsigned n = 8 - (s->x % 8);
            for (unsigned z = 0; z < n; z++)
                screen_put(s, ' ', 1);
        }
        return;
    }
    screen_put(s, c, screen_width(c));
}
static u32 screen_write(u64 handle, u64 buf, u32 n, u64 written, u64 reserved, int wide) {
    if (slot(handle) >= 0)
        return error(1); // redirected stream, not a console output buffer
    TextScreen *s = lookup_screen(handle, ScreenWrite);
    if (!s)
        return 0;
    if (reserved || (n && !buf))
        return error(87);
    if (n > ConversionLimit)
        return error(8);
    u8 *out = written ? access_at(written, 4, W) : 0;
    if (!n) {
        if (out)
            encode(out, 4, 0);
        return 1;
    }
    unsigned unit = wide ? 2 : 1;
    const u8 *src = access_at(buf, n * unit, R);
    // Validate a single snapshot before scrolling or changing attributes.
    // In the ANSI API the count is bytes, including multibyte sequences.
    unsigned units = 0;
    for (unsigned i = 0; i < n;) {
        unsigned used = 1;
        u32 ch = wide ? decode(src + 2 * i, 2) : screen_decode(src + i, n - i, &used);
        if (ch == ~0u)
            return error(1113);
        if (ch > 0xffff || !screen_width(ch) ||
            ((s->mode & ScreenProcess) && ch < 32 && ch != '\r' && ch != '\n' && ch != '\t' &&
             ch != '\b'))
            return error(50);
        encode(nls_work.bytes + 2 * units++, 2, ch);
        i += used;
    }
    for (unsigned i = 0; i < units; i++)
        screen_emit(s, decode(nls_work.bytes + 2 * i, 2));
    if (out)
        encode(out, 4, n);
    return 1;
}
#include "screenarea.h"
static u32 screen_read(TextScreen *s, const u64 *a, int attrs) {
    int start = screen_position(a[3]);
    unsigned n = a[2];
    if (start < 0 || !a[4] || (n && !a[1]))
        return error(87);
    if (n > ConsoleCells - (unsigned)start)
        n = ConsoleCells - start;
    u8 *count = access_at(a[4], 4, W);
    if (n) {
        u8 *dest = access_at(a[1], 2 * n, W);
        unsigned copied = 0;
        for (unsigned i = 0; i < n; i++) {
            ConsoleCell cell = *screen_cell(s, (unsigned)start + i);
            int ch = attrs ? cell.attr : screen_char_in_span(cell, i, n);
            if (ch >= 0) {
                encode(dest + 2 * copied, 2, ch);
                ++copied;
            }
        }
        // Attribute reads retain both halves. Wide character reads
        // emit one UTF-16 unit per represented BMP character.
        if (copied < n)
            memset(dest + 2 * copied, 0, 2 * (n - copied));
        n = copied;
    }
    encode(count, 4, n);
    return 1;
}
static u64 console_api(unsigned id, const u64 *a) {
    if (id == ApiCreateConsoleScreenBuffer)
        return create_screen(a);
    if (id == ApiGetConsoleCP || id == ApiGetConsoleOutputCP || id == ApiSetConsoleCP ||
        id == ApiSetConsoleOutputCP)
        return console_page(id, a);
    if (id == ApiWriteConsoleW || id == ApiWriteConsoleA)
        return screen_write(a[0], a[1], a[2], a[3], a[4], id == ApiWriteConsoleW);
    int linear = id == ApiWriteConsoleOutputCharacterA || id == ApiFillConsoleOutputCharacterA ||
                 id == ApiWriteConsoleOutputCharacterW || id == ApiWriteConsoleOutputAttribute ||
                 id == ApiFillConsoleOutputCharacterW || id == ApiFillConsoleOutputAttribute;
    u32 rights = linear || id == ApiWriteConsoleOutputW ? ScreenWrite : ScreenRead;
    TextScreen *s = lookup_screen(a[0], rights);
    if (!s)
        return 0;
    if (linear)
        return screen_linear(s, a, id);
    switch (id) {
    case ApiReadConsoleOutputCharacterA:
        return screen_read_bytes(s, a);
    case ApiScrollConsoleScreenBufferW:
        return screen_scroll(s, a);
    case ApiGetConsoleCursorInfo:
    case ApiSetConsoleCursorInfo:
        return screen_cursor(s, a[1], id == ApiSetConsoleCursorInfo);
    case ApiReadConsoleOutputW:
    case ApiWriteConsoleOutputW:
        return screen_region(s, a, id == ApiWriteConsoleOutputW);
    case ApiGetConsoleMode:
        if (!a[1])
            return error(87);
        save(a[1], 4, s->mode);
        return 1;
    case ApiSetConsoleMode:
        if ((u32)a[1] & ~(ScreenWrap | ScreenProcess))
            return error(50);
        s->mode = a[1];
        return 1;
    case ApiGetConsoleScreenBufferInfo:
        return screen_info(s, a[1]);
    case ApiSetConsoleCursorPosition: {
        int pos = screen_position(a[1]);
        if (pos < 0)
            return error(87);
        s->x = pos % ConsoleColumns;
        s->y = pos / ConsoleColumns;
        return 1;
    }
    case ApiSetConsoleTextAttribute:
        if ((u16)a[1] & ~255u)
            return error(50);
        s->attr = (u16)a[1];
        return 1;
    case ApiReadConsoleOutputCharacterW:
    case ApiReadConsoleOutputAttribute:
        return screen_read(s, a, id == ApiReadConsoleOutputAttribute);
    default:
        fail("unsupported console operation", id);
    }
}
