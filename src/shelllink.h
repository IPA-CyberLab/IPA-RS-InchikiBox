// MS-SHLLINK 10.0, sections 2.1, 2.3, 2.4 and 2.5.4. This writer accepts
// canonical local file targets supplied by the caller. No ID list,
// environment expansion, UNC resolution or executable lookup.
#pragma once
#include "encoding.h"
#include "sjis.h"
typedef struct {
    const u16 *p;
    unsigned n;
} LinkString;
typedef struct {
    LinkString target, description, working, arguments, icon;
    u32 serial, size, show, icon_index, hotkey;
} LocalShortcut;
static int shortcut_string(LinkString s, int path) {
    if ((!s.p && s.n) || s.n > 259)
        return 0;
    if (path && (s.n < 4 || s.p[0] != 'C' || s.p[1] != ':' || s.p[2] != '\\'))
        return 0;
    unsigned start = 3;
    for (unsigned i = 0; i < s.n; i++) {
        unsigned c = s.p[i];
        if (c < 32 || c == 127)
            return 0;
        if (path && i >= start) {
            if (c == '\\') {
                if (i == start || s.p[i - 1] == ' ' || s.p[i - 1] == '.')
                    return 0;
                start = i + 1;
            } else if (c == '/' || c == ':' || c == '*' || c == '?' || c == '"' ||
                       c == '<' || c == '>' || c == '|')
                return 0;
        }
        if (c >= 0xd800 && c < 0xe000) {
            if (c >= 0xdc00 || ++i == s.n || s.p[i] < 0xdc00 || s.p[i] >= 0xe000)
                return 0;
        }
    }
    return !path || (start < s.n && s.p[s.n - 1] != '.' && s.p[s.n - 1] != ' ');
}
// Both LinkInfo and the fixed TargetAnsi field describe the same literal.
// Check the 260-byte field (including NUL) independently of the UTF-16 limit.
// No best-fit mappings, variable expansion or splitting on a DBCS trail byte.
static unsigned shortcut_ansi(LinkString target, u8 *out) {
    unsigned bytes = 0;
    for (unsigned i = 0; i < target.n; i++) {
        u8 pair[2];
        unsigned used, c = target.p[i];
        unsigned width = encode_sjis(c, pair);
        if (c == '%' || !width || bytes + width > 259 || decode_sjis(pair, width, &used) != c ||
            used != width)
            return 0;
        if (out)
            memcpy(out + bytes, pair, width);
        bytes += width;
    }
    return bytes;
}
static unsigned shortcut_write(u8 *out, unsigned capacity, const LocalShortcut *link) {
    const LinkString target = link->target;
    if (!shortcut_string(target, 1) || link->hotkey > 0xffff ||
        (link->show != 1 && link->show != 3 && link->show != 7) ||
        (!link->icon.n && link->icon_index))
        return 0;
    u8 ansi[259];
    unsigned ansi_bytes = shortcut_ansi(target, ansi);
    if (!ansi_bytes)
        return 0;
    enum { Header = 76, Info = 36, Volume = 17, Local = Info + Volume };
    const unsigned suffix = Local + ansi_bytes + 1, wide = suffix + 1;
    const unsigned wide_suffix = wide + 2 * (target.n + 1), bytes = wide_suffix + 2;
    const LinkString strings[] = {link->description, link->working, link->arguments, link->icon};
    const unsigned bits[] = {4, 16, 32, 64};
    // PreferEnvironmentPath lets IShellLinkW return a local path even
    // without an ID list. The second copy must be a literal, no variables.
    enum { Environment = 788 };
    unsigned flags = 0x02000282, total = Header + bytes + Environment + 4;
    for (unsigned i = 0; i < 4; i++) {
        if (!strings[i].n)
            continue;
        if (!shortcut_string(strings[i], i == 1 || i == 3))
            return 0;
        flags |= bits[i];
        total += 2 + 2 * strings[i].n;
    }
    if (!out || capacity < total)
        return 0;
    // Null-terminated fields, reserved fields and TerminalBlock start at zero.
    memset(out, 0, total);
    encode(out, 4, Header);
    encode(out + 4, 4, 0x21401);
    out[12] = 0xc0;
    out[19] = 0x46;
    encode(out + 20, 4, flags);
    encode(out + 24, 4, 0x20);
    encode(out + 52, 4, link->size);
    encode(out + 56, 4, link->icon_index);
    encode(out + 60, 4, link->show);
    encode(out + 64, 2, link->hotkey);
    u8 *info = out + Header;
    encode(info, 4, bytes);
    encode(info + 4, 4, Info);
    encode(info + 8, 4, 1);
    encode(info + 12, 4, Info);
    encode(info + 16, 4, Local);
    encode(info + 24, 4, suffix);
    encode(info + 28, 4, wide);
    encode(info + 32, 4, wide_suffix);
    encode(info + Info, 4, Volume);
    encode(info + Info + 4, 4, 3);
    encode(info + Info + 8, 4, link->serial);
    encode(info + Info + 12, 4, 16);
    memcpy(info + Local, ansi, ansi_bytes);
    for (unsigned i = 0; i < target.n; i++)
        encode(info + wide + 2 * i, 2, target.p[i]);
    u8 *at = info + bytes;
    for (unsigned i = 0; i < 4; i++) {
        if (!(flags & bits[i]))
            continue;
        encode(at, 2, strings[i].n);
        for (unsigned j = 0; j < strings[i].n; j++)
            encode(at + 2 + 2 * j, 2, strings[i].p[j]);
        at += 2 + 2 * strings[i].n;
    }
    encode(at, 4, Environment);
    encode(at + 4, 4, 0xa0000001);
    memcpy(at + 8, ansi, ansi_bytes);
    for (unsigned i = 0; i < target.n; i++)
        encode(at + 268 + 2 * i, 2, target.p[i]);
    return total;
}
