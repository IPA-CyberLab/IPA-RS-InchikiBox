#include "encoding.h"
// A filtered reader still receives the entire immutable file, in order.
// Drop only an interior range of an RX section from the dense copy.
// The full PE validator checks the same section again before use.
enum { WindowPrefix = 65536, WindowBase = 512 * 1024, WindowSize = 8 * 1024 * 1024 };
typedef struct {
    unsigned raw, rva;
} CodeWindow;
static CodeWindow main_window;
static unsigned window_size(const Module *m) {
    return m == &exe && main_window.rva ? WindowSize : 0;
}
static int choose_window(CodeWindow *win, const u8 *head, unsigned bytes) {
    if (bytes <= LargeExeLimit || bytes > PagedExeLimit || decode(head, 2) != 0x5a4d)
        return 0;
    u64 h = decode(head + 60, 4);
    if (h < 64 || h + 264 > WindowPrefix || decode(head + h, 4) != 0x4550 ||
        decode(head + h + 20, 2) != 240 || decode(head + h + 24, 2) != 523)
        return 0;
    unsigned count = decode(head + h + 6, 2);
    u64 headers = decode(head + h + 24 + 60, 4);
    if (!count || count > 96 || headers > WindowPrefix || h + 264 + count * 40 > headers)
        return 0;
    for (unsigned i = 0; i < count; i++) {
        const u8 *s = head + h + 264 + 40 * i;
        u64 raw = decode(s + 20, 4), n = decode(s + 16, 4);
        u64 va = decode(s + 12, 4), mem = decode(s + 8, 4);
        // Round up in RVA space, never to a host page boundary.
        u64 first = WindowBase + raw % Page;
        if ((decode(s + 36, 4) & 0xe0000000u) != 0x60000000u ||
            raw < headers || raw % 512 || raw >= first || va < headers || va % Page ||
            raw + n > bytes || first + WindowSize >= raw + n ||
            first + WindowSize >= raw + mem || va + mem > ImageSpanLimit)
            continue;
        *win = (CodeWindow){first, va + first - raw};
        return 1;
    }
    return 0;
}
// Private storage is fixed before the first byte is read. Neither a file
// offset nor an RVA can resize the destination. Input chunks need not be
// aligned to the prefix or to either edge of the code interval.
static int store_window(CodeWindow *win, u8 *dest, unsigned total, unsigned pos,
                        const u8 *data, unsigned n) {
    if (!n || total <= LargeExeLimit || total > PagedExeLimit || pos >= total || n > total - pos)
        return 0;
    if (pos < WindowPrefix) {
        unsigned part = n < WindowPrefix - pos ? n : WindowPrefix - pos;
        memcpy(dest + pos, data, part);
        data += part;
        pos += part;
        n -= part;
        if (pos == WindowPrefix && !choose_window(win, dest, total))
            return 0;
        if (!n)
            return 1;
    }
    if (!win->rva || win->raw < WindowBase || win->raw >= WindowBase + Page)
        return 0;
    if (pos < win->raw) {
        unsigned part = n < win->raw - pos ? n : win->raw - pos;
        memcpy(dest + pos, data, part);
        pos += part;
        data += part;
        n -= part;
    }
    unsigned end = win->raw + WindowSize;
    if (n && pos + n > end) {
        unsigned skip = pos < end ? end - pos : 0;
        unsigned at = pos + skip - WindowSize;
        if (at >= LargeExeLimit || n - skip > LargeExeLimit - at)
            return 0;
        memcpy(dest + at, data + skip, n - skip);
    }
    return 1;
}
