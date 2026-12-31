#include "localunc.h"
#include "pnpname.h"
#include "textarg.h"
#include "mountname.h"
// Only this synthetic drive subtree is addressable. Names sent to the broker
// contain neither the drive nor any "." or ".." components.
static const u16 volume_root[] = GUEST_PROFILE;
enum { RootLength = sizeof volume_root / 2 - 1, PathUnits = RootLength + NameUnits + 2 };
static Name process_directory;
// Writes UTF-16LE, returns code units excluding the NUL. The caller adds the NUL.
static unsigned full_path(const Name *relative, int trailing, u8 *dest) {
    memcpy(dest, volume_root, RootLength * 2);
    unsigned n = RootLength;
    if (relative->ch[0]) {
        encode(dest + 2 * n++, 2, '\\');
        unsigned len = units(relative);
        memcpy(dest + 2 * n, relative->ch, len * 2);
        n += len;
    }
    if (trailing)
        encode(dest + 2 * n++, 2, '\\');
    return n;
}
typedef struct {
    Name relative;
    unsigned required;
    unsigned form;
    int trailing;
} ResolvedPath;
static int resolve_from(const u8 *bytes, unsigned size, int pattern, const Name *base,
                        ResolvedPath *path) {
    if ((size & 1) || size > 520)
        return error(206);
    if (!size)
        return error(123);
    u16 s[260];
    unsigned n = size / 2;
    for (unsigned i = 0; i < n; i++) {
        unsigned c = decode(bytes + 2 * i, 2);
        s[i] = c == '/' ? '\\' : c;
    }
    unsigned start = 0;
    path->form = DosPath;
    if (mount_prefix(s, n, guid_template, 4)) {
        // Only round-trip extended absolute names on our own mount.
        // The extended namespace does not collapse slashes, "." or "..".
        for (unsigned i = 0; i < n; i++)
            if (decode(bytes + 2 * i, 2) == '/')
                return error(123);
        if (mount_prefix(s + 4, n - 4, volume_root, 3)) {
            path->form = ExtendedDos;
            start = 6;
        } else if (mount_prefix(s, n, session_guid(), GuidUnits)) {
            path->form = ExtendedGuid;
            start = GuidUnits - 1;
        } else
            return error(3);
    } else if (n >= 2 && s[1] == ':') {
        if (disk_fold(s[0]) != disk_fold(volume_root[0]))
            return error(15);
        start = 2;
    }
    Name result = {0};
    unsigned need;
    if (start < n && s[start] == '\\') {
        if (n - start < RootLength - 2)
            return error(5);
        for (unsigned i = 2; i < RootLength; i++)
            if (disk_fold(s[start + i - 2]) != disk_fold(volume_root[i]))
                return error(5);
        need = path->form ? n + 1 : n - start + 3;
        start += RootLength - 2;
        if (start < n && s[start] != '\\')
            return error(5);
    } else {
        result = *base;
        unsigned cwd = RootLength + (result.ch[0] ? 1 + units(&result) : 0);
        need = cwd + n - start + 2;
        if (start == n || (start + 1 == n && s[start] == '.'))
            need = cwd + 1;
    }
    while (start < n) {
        if (s[start] == '\\') {
            if (path->form && start + 1 < n && s[start + 1] == '\\')
                return error(123);
            start++;
            continue;
        }
        unsigned end = start;
        while (end < n && s[end] != '\\')
            end++;
        unsigned length = end - start;
        if (!path->form && length == 2 && s[start] == '.' && s[start + 1] == '.') {
            if (!result.ch[0])
                return error(5);
            result = parent_name(&result);
        } else if (path->form || length != 1 || s[start] != '.') {
            if (!disk_component(s + start, length, pattern && end == n))
                return error(123);
            unsigned at = units(&result);
            if (at + !!at + length >= NameUnits)
                return error(206);
            if (at)
                result.ch[at++] = '\\';
            memcpy(result.ch + at, s + start, length * 2);
            result.ch[at + length] = 0;
        }
        start = end;
    }
    path->relative = result;
    path->required = need;
    path->trailing = s[n - 1] == '\\';
    return 1;
}
static int resolve_counted(const u8 *bytes, unsigned size, int pattern, ResolvedPath *path) {
    return resolve_from(bytes, size, pattern, &process_directory, path);
}
static int resolve_path(u64 address, int wide, int pattern, ResolvedPath *path) {
    u8 bytes[2 * 260];
    unsigned size;
    if (!guest_text(&address, wide, bytes, sizeof bytes, &size))
        return 0;
    return resolve_counted(bytes, size, pattern, path);
}
static void put_path(Message *m, const Name *name) {
    m->n = units(name) * 2;
    memcpy(m->data, name->ch, m->n);
}
// Expand the two supported generic masks before the broker checks file
// sharing. Synchronous Win32 opens also request attributes and SYNCHRONIZE.
static u32 disk_access(u32 access) {
    u32 result = access & 0x3fffffffu;
    if (access & 0x80000000u)
        result |= 0x120089;
    if (access & 0x40000000u)
        result |= 0x120116;
    return result;
}
static int file_argument(Message *m, u64 address, int wide) {
    if (m->op == OpenDisk && address) {
        // Preserve the device namespace for the existing pipe and driver
        // handlers. Other UNC names cannot enter this branch.
        u64 tmp = address;
        unsigned n;
        if (!guest_text(&tmp, wide, m->data, sizeof m->data, &n))
            return 0;
        if (local_unc(m->data, n)) {
            if (n > 520)
                return error(206);
            m->n = n;
            return 1;
        }
        if ((n >= 8 && decode(m->data, 8) == 0x005c002e005c005cul) || pnp_path(m->data, n)) {
            if (n >= 2 * NameUnits)
                return error(206);
            m->n = n;
            return 1;
        }
    }
    ResolvedPath path;
    if (!resolve_path(address, wide, 0, &path))
        return 0;
    if (m->op == OpenDisk && (!path.relative.ch[0] || path.trailing)) {
        if (!(m->c & AcceptDirectory))
            return error(5);
        m->c |= RequireDirectory;
    }
    put_path(m, &path.relative);
    return 1;
}
// This private volume has no addressable 8.3 aliases. Preserve the input
// spelling only after canonicalization and a broker check of the target.
// The saved string also permits exact in-place conversion.
static u32 verified_path_spelling(const u64 *a, int wide) {
    u8 original[520];
    unsigned bytes;
    u64 address = a[0];
    ResolvedPath path;
    if (!guest_text(&address, wide, original, sizeof original, &bytes) ||
        !resolve_counted(original, bytes, 0, &path))
        return 0;
    Message m = {.op = AttributesDisk};
    put_path(&m, &path.relative);
    u32 attributes = rpc(&m);
    if (attributes == 0xffffffffu)
        return 0;
    if (path.trailing && !(attributes & 16))
        return error(3);
    return text_result(original, bytes, wide, a[1], a[2], 0);
}
static u32 path_output(ResolvedPath path, int wide, u32 capacity, u64 dest, u64 part_output) {
    u8 absolute[2 * (PathUnits + GuidUnits)];
    unsigned prefix = path.form == ExtendedGuid ? GuidUnits - 1 : path.form == ExtendedDos ? 4 : 0;
    unsigned skip = path.form == ExtendedGuid ? 2 : 0;
    unsigned n =
        full_path(&path.relative, path.trailing, absolute + 2 * (prefix - skip)) + prefix - skip;
    if (prefix)
        memcpy(absolute, path.form == ExtendedGuid ? session_guid() : guid_template, 2 * prefix);
    if (wide && capacity < path.required)
        return path.required;
    u32 len = wide ? n : ansi_bytes(absolute, 2 * n, 0);
    if (capacity <= len)
        return len + 1;
    if (!dest)
        return error(87);
    u64 part = 0;
    if (part_output) {
        access_at(part_output, 8, W);
        if (!path.trailing) {
            unsigned i = n;
            while (i && decode(absolute + 2 * (i - 1), 2) != '\\')
                i--;
            part = dest + (wide ? 2 * i : ansi_bytes(absolute, 2 * i, 0));
        }
    }
    u32 result = text_result(absolute, 2 * n, wide, dest, capacity, 0);
    if (part_output)
        save(part_output, 8, part);
    return result;
}
static u64 location_api(unsigned id, const u64 *a) {
    if (id == ApiGetShortPathNameW || id == ApiGetShortPathNameA || id == ApiGetLongPathNameW ||
        id == ApiGetLongPathNameA)
        return verified_path_spelling(a, id == ApiGetShortPathNameW || id == ApiGetLongPathNameW);
    int wide = id == ApiGetCurrentDirectoryW || id == ApiSetCurrentDirectoryW ||
               id == ApiGetFullPathNameW || id == ApiCreateDirectoryW || id == ApiRemoveDirectoryW;
    u8 absolute[2 * (PathUnits + GuidUnits)];
    if (id == ApiGetCurrentDirectoryW || id == ApiGetCurrentDirectoryA)
        return text_result(absolute, full_path(&process_directory, 0, absolute) * 2, wide, a[1],
                           a[0], 0);
    ResolvedPath path;
    if (!resolve_path(a[0], wide, 0, &path))
        return 0;
    if (id == ApiGetFullPathNameW || id == ApiGetFullPathNameA)
        return path_output(path, wide, (u32)a[1], a[2], a[3]);
    Message m = {0};
    if (id == ApiSetCurrentDirectoryW || id == ApiSetCurrentDirectoryA)
        m.op = ChangeFolder;
    else if (id == ApiCreateDirectoryW || id == ApiCreateDirectoryA) {
        m.op = CreateFolder;
        if (!default_security(a[1], &m.inherit))
            return 0;
    } else if (id == ApiRemoveDirectoryW || id == ApiRemoveDirectoryA)
        m.op = RemoveFolder;
    else
        fail("directory API", id);
    put_path(&m, &path.relative);
    if (!rpc(&m))
        return 0;
    if (m.op == ChangeFolder)
        process_directory = path.relative;
    return 1;
}
