#include "shlparts.h"
// Decode DBCS before scanning separators. The A entry points count bytes,
// W entry points count UTF-16 code units. Neither returns a host pointer.
static int shl_read(u64 address, int wide, ShellPath *path) {
    u64 source = address;
    unsigned bytes;
    if (!guest_text(&source, wide, (u8 *)path->s, sizeof path->s - 2, &bytes))
        return 0;
    if (!wide && source - address > ShellPathLimit)
        return error(206);
    path->n = bytes / 2;
    path->s[path->n] = 0;
    return 1;
}
static unsigned shl_bytes(const u16 *s, unsigned n, int wide) {
    return wide ? 2 * n : ansi_bytes((const u8 *)s, n * 2, 0);
}
static int shl_write(u64 dest, int wide, const u16 *s, unsigned n) {
    if (!dest)
        return error(87);
    if (n >= ShellPathLimit || (!wide && shl_bytes(s, n, 0) >= ShellPathLimit))
        return error(206);
    text_result((const u8 *)s, 2 * n, wide, dest, ShellPathLimit, 0);
    return 1;
}
static u64 shl_cut(u64 base, int wide, const ShellPath *p, unsigned n) {
    if (n > p->n)
        fail("shell path boundary", n);
    u64 at = base + shl_bytes(p->s, n, wide);
    if (n < p->n)
        save(at, wide ? 2 : 1, 0);
    return at;
}
static int shl_empty_directory(Name dir) {
    unsigned used = units(&dir);
    if (used + 2 >= NameUnits)
        return error(206);
    if (used)
        dir.ch[used++] = '\\';
    dir.ch[used++] = '*';
    dir.ch[used] = 0;
    Message scan = {.op = ScanFolder};
    put_path(&scan, &dir);
    if (!rpc(&scan))
        return 0;
    if (scan.n > sizeof scan.data)
        fail("shell directory reply", scan.n);
    for (unsigned i = 0; i < scan.n;) {
        unsigned left = scan.n - i;
        if (left < DirectoryRow)
            fail("shell directory row", left);
        const u8 *row = scan.data + i;
        unsigned bytes = decode(row + DiskStatBytes, 2);
        if (!bytes || (bytes & 1) || bytes >= 2 * NameUnits || bytes > left - DirectoryRow)
            fail("shell directory name", bytes);
        const u8 *name = row + DirectoryRow;
        if (!((bytes == 2 && decode(name, 2) == '.') ||
              (bytes == 4 && decode(name, 4) == 0x002e002e)))
            return 0;
        i += DirectoryRow + bytes;
    }
    return 1;
}
static int shl_check_file(unsigned id, const ShellPath *p) {
    ResolvedPath path;
    if (!resolve_counted((const u8 *)p->s, p->n * 2, 0, &path))
        return 0;
    Message query = {.op = AttributesDisk};
    put_path(&query, &path.relative);
    u32 attributes = rpc(&query);
    if (attributes == 0xffffffffu)
        return 0;
    if (!(attributes & 16) && path.trailing)
        return error(3);
    if (id == ApiPathFileExistsW)
        return 1;
    if (id == ApiPathIsDirectoryW)
        return attributes & 16;
    return (attributes & 16) && shl_empty_directory(path.relative);
}
static int shl_change_extension(unsigned id, u64 base, u64 extension, int wide, ShellPath *p) {
    unsigned start = shl_extension(p->s, p->n);
    if (id == ApiPathAddExtensionW && start < p->n)
        return 0;
    if (id == ApiPathRemoveExtensionW) {
        shl_cut(base, wide, p, start);
        return 0; // void
    }
    ShellPath add;
    if (extension) {
        if (!shl_read(extension, wide, &add))
            return 0;
    } else if (id == ApiPathAddExtensionW) {
        memcpy(add.s, u".exe", 10);
        add.n = 4;
    } else
        return error(87);
    if (start + add.n >= ShellPathLimit)
        return error(206);
    memcpy(p->s + start, add.s, 2 * add.n);
    return shl_write(base, wide, p->s, start + add.n);
}
static int shl_quotes(unsigned id, u64 base, int wide, ShellPath *p) {
    unsigned n = p->n;
    if (id == ApiPathUnquoteSpacesW) {
        if (n < 2 || p->s[0] != '"' || p->s[n - 1] != '"')
            return 0;
        return shl_write(base, wide, p->s + 1, n - 2);
    }
    unsigned i = 0;
    while (i < n && p->s[i] != ' ')
        ++i;
    if (i == n)
        return 0;
    if (n + 2 >= ShellPathLimit)
        return error(206);
    memmove(p->s + 1, p->s, n * 2);
    p->s[0] = p->s[n + 1] = '"';
    return shl_write(base, wide, p->s, n + 2);
}
#include "shlcombine.h"
static u64 shl_combine(unsigned id, const u64 *a, int wide) {
    ShellPath dir = {0}, file = {0}, result;
    int append = id == ApiPathAppendW, canonical = id == ApiPathCanonicalizeW;
    u64 first = a[append ? 0 : 1], second = canonical ? 0 : a[append ? 1 : 2];
    if (!a[0] || (!first && !second) || (append && !second))
        return error(87);
    if ((first && !shl_read(first, wide, &dir)) || (second && !shl_read(second, wide, &file)))
        return 0;
    if (!shl_join(&dir, &file, append, &result))
        return error(206);
    if (!shl_write(a[0], wide, result.s, result.n))
        return 0;
    return id == ApiPathCombineW ? a[0] : 1;
}
static int shl_match_list(const ShellPath *text, ShellPath *patterns) {
    unsigned i = 0;
    do {
        while (i < patterns->n && patterns->s[i] == ' ')
            ++i;
        unsigned start = i;
        while (i < patterns->n && patterns->s[i] != ';')
            ++i;
        patterns->s[i] = 0;
        if (disk_match(patterns->s + start, text->s))
            return 1;
    } while (++i <= patterns->n);
    return 0;
}
static unsigned shl_common(const ShellPath *p, const ShellPath *q) {
    unsigned same = 0, i = 0;
    if (shl_unc(p->s, p->n) != shl_unc(q->s, q->n))
        return 0;
    for (;;) {
        if ((i == p->n || p->s[i] == '\\') && (i == q->n || q->s[i] == '\\'))
            same = i;
        if (i == p->n || i == q->n || disk_fold(p->s[i]) != disk_fold(q->s[i]))
            break;
        ++i;
    }
    if (same == 2 && i >= 3 && shl_drive(p->s, p->n) >= 0)
        return 3;
    return same;
}
static u32 shl_compare(unsigned id, const u64 *a, int wide, const ShellPath *p) {
    ShellPath q;
    if (!shl_read(a[1], wide, &q))
        return 0;
    if (id == ApiPathMatchSpecW)
        return shl_match_list(p, &q);
    unsigned length = shl_common(p, &q);
    if (id == ApiPathIsSameRootW) {
        if (shl_unc(p->s, p->n) && shl_root(p->s, p->n))
            return 0;
        unsigned n = shl_skip_root(p->s, p->n);
        return n && length + 1 >= n;
    }
    if (id == ApiPathIsPrefixW)
        return length == p->n;
    if (a[2] && !shl_write(a[2], wide, p->s, length))
        return 0;
    return wide ? length : shl_bytes(p->s, length, 0);
}
static u64 shell_path_action(unsigned id, const u64 *a, int wide) {
    if (id == ApiPathAppendW || id == ApiPathCombineW || id == ApiPathCanonicalizeW)
        return shl_combine(id, a, wide);
    u64 base = a[0];
    ShellPath p;
    if (!shl_read(base, wide, &p))
        return id == ApiPathGetDriveNumberW ? 0xffffffffu : 0;
    const u16 *s = p.s;
    unsigned n = p.n, at;
    switch (id) {
    case ApiPathFileExistsW:
    case ApiPathIsDirectoryW:
    case ApiPathIsDirectoryEmptyW:
        return shl_check_file(id, &p);
    case ApiPathIsRootW:
        return shl_root(s, n);
    case ApiPathIsFileSpecW:
        return shl_spec(s, n);
    case ApiPathIsRelativeW:
        return shl_relative(s, n);
    case ApiPathIsUNCW:
        return shl_unc(s, n);
    case ApiPathGetDriveNumberW:
        return (u32)shl_drive(s, n);
    case ApiPathFindFileNameW:
        at = shl_leaf(s, n);
        break;
    case ApiPathFindExtensionW:
        at = shl_extension(s, n);
        break;
    case ApiPathFindNextComponentW:
        if (!n)
            return 0;
        at = shl_next(s, n);
        break;
    case ApiPathSkipRootW:
        at = shl_skip_root(s, n);
        if (!at)
            return 0;
        break;
    case ApiPathRemoveExtensionW:
    case ApiPathAddExtensionW:
    case ApiPathRenameExtensionW:
        return shl_change_extension(id, base, id == ApiPathRemoveExtensionW ? 0 : a[1], wide, &p);
    case ApiPathStripPathW:
        at = shl_leaf(s, n);
        if (at)
            shl_write(base, wide, s + at, n - at);
        return 0;
    case ApiPathRemoveFileSpecW:
        at = shl_parent(s, n);
        shl_cut(base, wide, &p, at);
        return at < n;
    case ApiPathStripToRootW:
        at = shl_to_root(s, n);
        shl_cut(base, wide, &p, at);
        // A bare drive survives stripping, even though PathIsRoot("C:") is false.
        return shl_root(s, at) || (at == 2 && shl_drive(s, at) >= 0);
    case ApiPathAddBackslashW:
        at = n;
        if (n && s[n - 1] != '\\') {
            p.s[at++] = '\\';
            if (!shl_write(base, wide, s, at))
                return 0;
        }
        break;
    case ApiPathRemoveBackslashW:
        at = n ? n - 1 : 0;
        if (n && s[at] == '\\' && !shl_root(s, n))
            return shl_cut(base, wide, &p, at);
        break;
    case ApiPathCommonPrefixW:
    case ApiPathIsPrefixW:
    case ApiPathIsSameRootW:
    case ApiPathMatchSpecW:
        return shl_compare(id, a, wide, &p);
    case ApiPathQuoteSpacesW:
    case ApiPathUnquoteSpacesW:
        return shl_quotes(id, base, wide, &p);
    case ApiPathGetArgsW:
        at = shl_arguments(s, n);
        break;
    case ApiPathRemoveArgsW:
        at = shl_arguments(s, n);
        if (at && s[at - 1] == ' ')
            shl_cut(base, wide, &p, at - 1);
        return 0;
    case ApiPathRemoveBlanksW:
        at = 0;
        while (at < n && s[at] == ' ')
            ++at;
        while (n > at && s[n - 1] == ' ')
            --n;
        if (at || n != p.n)
            shl_write(base, wide, s + at, n - at);
        return 0;
    default:
        fail("unsupported shell path API", id);
    }
    return base + shl_bytes(s, at, wide);
}
static u64 shell_path_call(unsigned id, const u64 *a) {
    switch (id) {
#define SHELL_PATH(name, count, ansi_number, wide_number)                                          \
    case Api##name##A:                                                                             \
        return shell_path_action(Api##name##W, a, 0);                                              \
    case Api##name##W:                                                                             \
        return shell_path_action(id, a, 1);
#include "shlpath.def"
#undef SHELL_PATH
    default:
        fail("invalid shell path API", id);
    }
}
