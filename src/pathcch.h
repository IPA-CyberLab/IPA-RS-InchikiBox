// PATHCCH uses 64-bit size_t counts including the terminator. Operate on
// validated guest spans so a long input need not be copied to the stack.
enum { CchInvalid = 0x80070057u, CchShort = 0x8007007au, CchTooLong = 0x800700ceu };
typedef struct {
    const u8 *data;
    unsigned n;
} CchText;
static int cch_read(u64 address, u64 limit, CchText *out) {
    if (!address || !limit || limit > CchMax)
        return 0;
    for (unsigned n = 0; n < limit; ++n) {
        if (load(address + n * 2, 2))
            continue;
        out->data = access_at(address, (n + 1) * 2, R);
        out->n = n;
        return 1;
    }
    return 0;
}
static unsigned cch_at(CchText p, unsigned i) {
    return i < p.n ? decode(p.data + 2 * i, 2) : 0;
}
static int cch_prefix(CchText p, const u16 *s) {
    for (unsigned i = 0; s[i]; ++i)
        if (disk_fold(cch_at(p, i)) != disk_fold(s[i]))
            return 0;
    return 1;
}
static int cch_drive_at(CchText p, unsigned at) {
    unsigned c = disk_fold(cch_at(p, at));
    return c >= 'a' && c <= 'z' && cch_at(p, at + 1) == ':';
}
static int cch_volume_root(CchText p) {
    if (p.n < GuidUnits || !cch_prefix(p, u"\\\\?\\Volume{"))
        return 0;
    for (unsigned i = 11; i < GuidUnits; ++i) {
        unsigned c = disk_fold(cch_at(p, i)), pattern = guid_template[i];
        if (pattern == '-' || pattern == '}' || pattern == '\\') {
            if (c != pattern)
                return 0;
        } else if (!(c >= 'a' && c <= 'f') && !(c >= '0' && c <= '9'))
            return 0;
    }
    return 1;
}
typedef struct {
    // root excludes a share's final separator while skip includes it.
    unsigned root, skip, server;
    int is_root;
} CchRoot;
static CchRoot cch_root(CchText p) {
    CchRoot r = {0};
    int extended = cch_prefix(p, u"\\\\?\\");
    unsigned drive = extended ? 4 : 0;
    if (cch_drive_at(p, drive)) {
        r.root = r.skip = drive + 2 + (cch_at(p, drive + 2) == '\\');
        r.is_root = r.root == p.n && r.root == drive + 3;
    } else if (extended && cch_volume_root(p)) {
        r.root = r.skip = GuidUnits;
        r.is_root = p.n == GuidUnits;
    } else if (extended ? cch_prefix(p, u"\\\\?\\UNC\\") : cch_prefix(p, u"\\\\")) {
        unsigned i = r.server = extended ? 8 : 2;
        while (i < p.n && cch_at(p, i) != '\\')
            ++i;
        if (i + 1 < p.n) {
            ++i;
            while (i < p.n && cch_at(p, i) != '\\')
                ++i;
        }
        r.root = i;
        r.skip = i + (i < p.n);
        r.is_root = p.n == r.root;
    } else if (!extended && cch_at(p, 0) == '\\') {
        r.root = r.skip = 1;
        r.is_root = p.n == 1;
    }
    return r;
}
static u32 cch_strip_prefix(u64 address, CchText p) {
    unsigned from, to;
    if (cch_prefix(p, u"\\\\?\\UNC\\")) {
        from = 8;
        to = 2;
    } else if (cch_prefix(p, u"\\\\?\\") && cch_drive_at(p, 4)) {
        from = 4;
        to = 0;
    } else
        return 1;
    unsigned bytes = 2 * (p.n + 1 - from);
    memmove(access_at(address + 2 * to, bytes, W), p.data + 2 * from, bytes);
    return 0;
}
static u32 cch_backslash(unsigned id, const u64 *a, CchText p) {
    int add = id == ApiPathCchAddBackslash || id == ApiPathCchAddBackslashEx;
    int ex = id == ApiPathCchAddBackslashEx || id == ApiPathCchRemoveBackslashEx;
    unsigned n = p.n;
    u32 status = 1;
    int slash = n && cch_at(p, n - 1) == '\\';
    if (add && n && !slash) {
        if (n + 1 >= a[1])
            status = CchShort;
        else {
            save(a[0] + n * 2, 4, '\\');
            ++n;
            status = 0;
        }
    } else if (!add && slash && !cch_root(p).is_root) {
        save(a[0] + 2 * --n, 2, 0);
        status = 0;
    }
    if (ex) {
        if (a[2])
            save(a[2], 8, status == CchShort ? 0 : a[0] + 2 * n);
        if (a[3])
            save(a[3], 8, status == CchShort ? 0 : a[1] - n);
    }
    return status;
}
static u32 cch_extension(unsigned id, const u64 *a, CchText p) {
    unsigned start = p.n;
    for (unsigned i = 0; i < p.n; ++i) {
        unsigned c = cch_at(p, i);
        if (c == '.')
            start = i;
        else if (c == '\\' || c == ' ')
            start = p.n;
    }
    if (id == ApiPathCchFindExtension) {
        if (!a[2])
            return CchInvalid;
        save(a[2], 8, a[0] + 2 * start);
        return 0;
    }
    // Finding an extension is a read-only scan. Editing an ordinary
    // path has a separate length check (cchfile, cchrange).
    int extended = cch_prefix(p, u"\\\\?\\");
    if (p.n >= ShellPathLimit && !extended)
        return CchInvalid;
    if (id == ApiPathCchRemoveExtension) {
        if (start == p.n)
            return 1;
        save(a[0] + 2 * start, 2, 0);
        return 0;
    }
    CchText ext;
    if (!cch_read(a[2], CchMax, &ext))
        return CchInvalid;
    unsigned skip = cch_at(ext, 0) == '.';
    for (unsigned i = skip; i < ext.n; ++i) {
        unsigned c = cch_at(ext, i);
        if (c == '.' || c == '\\' || c == '/' || c == ' ')
            return CchInvalid;
    }
    if (id == ApiPathCchAddExtension && start < p.n)
        return 1;
    if (ext.n == skip) {
        if (start < p.n)
            save(a[0] + 2 * start, 2, 0);
        return 0;
    }
    unsigned count = ext.n - skip;
    if (!extended && start + 1 + count >= ShellPathLimit)
        return CchTooLong;
    if (start + 1 + count >= a[1])
        return CchShort;
    u8 *out = access_at(a[0] + 2 * start, 2 * (count + 2), W);
    memmove(out + 2, ext.data + 2 * skip, 2 * (count + 1));
    encode(out, 2, '.');
    return 0;
}
#include "cchcompose.h"
static u32 cch_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiPathCchCanonicalize:
    case ApiPathCchCanonicalizeEx:
    case ApiPathCchCombine:
    case ApiPathCchCombineEx:
    case ApiPathCchAppend:
    case ApiPathCchAppendEx:
    case ApiPathAllocCanonicalize:
    case ApiPathAllocCombine:
        return cch_compose(id, a);
    }
    int pointer = id == ApiPathCchSkipRoot || id == ApiPathIsUNCEx;
    int boolean = id == ApiPathCchIsRoot || id == ApiPathIsUNCEx;
    CchText p;
    if (!cch_read(a[0], pointer || boolean ? CchMax : a[1], &p))
        return boolean ? 0 : CchInvalid;
    switch (id) {
    case ApiPathCchAddBackslash:
    case ApiPathCchAddBackslashEx:
    case ApiPathCchRemoveBackslash:
    case ApiPathCchRemoveBackslashEx:
        return cch_backslash(id, a, p);
    case ApiPathCchRemoveExtension:
    case ApiPathCchAddExtension:
    case ApiPathCchRenameExtension:
    case ApiPathCchFindExtension:
        return cch_extension(id, a, p);
    case ApiPathCchStripPrefix:
        return cch_strip_prefix(a[0], p);
    }
    CchRoot r = cch_root(p);
    unsigned cut;
    switch (id) {
    case ApiPathCchIsRoot:
        return r.is_root;
    case ApiPathIsUNCEx:
        if (a[1])
            save(a[1], 8, r.server ? a[0] + 2 * r.server : 0);
        return !!r.server;
    case ApiPathCchSkipRoot:
        if (!a[1])
            return CchInvalid;
        save(a[1], 8, r.skip ? a[0] + 2 * r.skip : 0);
        return r.skip ? 0 : CchInvalid;
    case ApiPathCchStripToRoot:
        if (!r.root)
            return CchInvalid;
        cut = r.root;
        break;
    case ApiPathCchRemoveFileSpec:
        cut = p.n;
        while (cut > r.root && cch_at(p, cut - 1) != '\\')
            --cut;
        if (cut > r.root)
            --cut;
        break;
    default:
        fail("unsupported PathCch operation", id);
    }
    if (cut == p.n)
        return 1;
    save(a[0] + 2 * cut, 2, 0);
    return 0;
}
