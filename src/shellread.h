// MS-SHLLINK 10.0. A bounded local-volume subset, shared by stream
// and file persistence. Never consult the filesystem during decoding.
#pragma once
#include "shelllink.h"
enum { LinkPath, LinkDescription, LinkWorking, LinkArguments, LinkIcon, LinkParts };
typedef struct {
    u16 text[260];
    unsigned length;
} ShellPart;
typedef struct {
    ShellPart part[LinkParts];
    u32 size, serial, show, icon_index, hotkey;
    unsigned raw, preferred;
} ShellLinkValues;
static LinkString shell_part_view(const ShellPart *s) {
    return (LinkString){s->text, s->length};
}
// The two target encodings must agree losslessly. The writer supports
// ASCII local targets; description, folder, arguments and icon are UTF-16.
static int shell_literal(ShellPart *dest, const u8 *ansi, const u8 *wide, unsigned capacity) {
    unsigned n = 0;
    for (; n < capacity; n++) {
        unsigned c = ansi[n];
        if (c > 0x7e || c == '%' || c != decode(wide + 2 * n, 2))
            return 0;
        if (!c)
            break;
        if (dest->length && dest->text[n] != c)
            return 0;
        dest->text[n] = c;
    }
    if (n == capacity || (dest->length && n != dest->length))
        return 0;
    for (unsigned i = n + 1; i < capacity; i++)
        if (ansi[i] || decode(wide + 2 * i, 2))
            return 0;
    dest->length = n;
    return shortcut_string(shell_part_view(dest), 1);
}
static unsigned shell_local_info(ShellLinkValues *v, const u8 *p, unsigned left) {
    // VolumeID: fixed drive, empty ANSI label. Both common suffixes
    // are empty. Reject aliasing offsets before using any variable index.
    if (left < 59)
        return 0;
    unsigned bytes = decode(p, 4);
    if (bytes > left || bytes < 59 || (bytes - 59) % 3)
        return 0;
    unsigned n = (bytes - 59) / 3;
    if (!n || n > 259 || decode(p + 4, 4) != 36 || decode(p + 8, 4) != 1 ||
        decode(p + 12, 4) != 36 || decode(p + 16, 4) != 53 || decode(p + 20, 4) ||
        decode(p + 24, 4) != 54 + n || decode(p + 28, 4) != 55 + n ||
        decode(p + 32, 4) != bytes - 2 || decode(p + 36, 4) != 17 || decode(p + 40, 4) != 3 ||
        decode(p + 48, 4) != 16 || p[52] || p[54 + n] || decode(p + bytes - 2, 2))
        return 0;
    if (!shell_literal(&v->part[LinkPath], p + 53, p + 55 + n, n + 1) ||
        v->part[LinkPath].length != n)
        return 0;
    v->serial = decode(p + 44, 4);
    return bytes;
}
static unsigned shell_link_read(ShellLinkValues *out, const u8 *data, unsigned bytes) {
    if (bytes < 76 || decode(data, 4) != 76 || decode(data + 4, 8) != 0x21401 ||
        decode(data + 12, 8) != 0x46000000000000c0ul || decode(data + 66, 2) ||
        decode(data + 68, 8))
        return 0;
    unsigned flags = decode(data + 20, 4);
    if ((flags & ~0x020002f6u) || !(flags & 0x80) || !(flags & 0x202) ||
        ((flags & 0x02000000) && !(flags & 0x200)))
        return 0;
    ShellLinkValues value = {.size = decode(data + 52, 4),
                             .show = decode(data + 60, 4),
                             .hotkey = decode(data + 64, 2),
                             .icon_index = decode(data + 56, 4),
                             .preferred = !!(flags & 0x02000000),
                             .raw = !!(flags & 0x200)};
    if ((value.show != 1 && value.show != 3 && value.show != 7) ||
        (!(flags & 64) && value.icon_index))
        return 0;
    unsigned at = 76;
    if (flags & 2) {
        unsigned n = shell_local_info(&value, data + at, bytes - at);
        if (!n)
            return 0;
        at += n;
    }
    const unsigned bits[LinkParts] = {0, 4, 16, 32, 64};
    for (unsigned i = 1; i < LinkParts; i++) {
        if (!(flags & bits[i]))
            continue;
        if (bytes - at < 2)
            return 0;
        unsigned count = decode(data + at, 2);
        at += 2;
        if (!count || count > 259 || 2 * count > bytes - at)
            return 0;
        ShellPart *part = &value.part[i];
        for (unsigned j = 0; j < count; j++)
            part->text[j] = decode(data + at + 2 * j, 2);
        part->length = count;
        if (!shortcut_string(shell_part_view(part), i == LinkWorking || i == LinkIcon))
            return 0;
        at += 2 * count;
    }
    if (value.raw) {
        if (bytes - at < 788 || decode(data + at, 4) != 788 ||
            decode(data + at + 4, 4) != 0xa0000001 ||
            !shell_literal(&value.part[LinkPath], data + at + 8, data + at + 268, 260))
            return 0;
        at += 788;
    }
    if (bytes - at < 4 || decode(data + at, 4))
        return 0;
    *out = value;
    return at + 4;
}
