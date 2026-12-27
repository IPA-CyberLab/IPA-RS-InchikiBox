// Non-system guest processes use only their process environment. A path
// returned here never selects the Linux worker's scratch directory.
#include "guestnames.h"
static u32 temp_directory(int wide, u32 capacity, u64 destination) {
    if (!valid_environment(var_page, var_size))
        return error(13);
    static const u16 keys[][12] = {u"TMP", u"TEMP", u"USERPROFILE"};
    static const unsigned count[] = {3, 4, 11};
    static const u16 windows[] = GUEST_WINDOWS u"\\";
    u8 text[2 * PathUnits];
    int append = 0;
    unsigned bytes = sizeof windows - 2;
    memcpy(text, windows, bytes);
    for (unsigned i = 0; i < 3; ++i) {
        Variable hit;
        if (!env_find((const u8 *)keys[i], count[i] * 2, &hit))
            continue;
        // An explicitly empty value stops the search. The wide query
        // returns 1 without overwriting even the first code unit.
        if (hit.next - hit.separator == 4) {
            // Never touch a second byte unless the caller supplied it.
            if (!wide && capacity >= 2 && destination)
                save(destination, 2, '\\');
            return 1;
        }
        ResolvedPath path;
        if (!resolve_counted(var_page + hit.separator + 2, hit.next - hit.separator - 4, 0, &path))
            return 0;
        if (path.form != DosPath)
            return error(50);
        // Do not probe for existence or create directories when querying.
        bytes = full_path(&path.relative, 1, text) * 2;
        append = !path.trailing;
        break;
    }
    // The wide version expands the environment path into the caller's
    // buffer, then appends a separator if one is missing. The ANSI
    // version stages the wide path separately and copies only on success.
    if (wide && capacity && capacity <= bytes / 2) {
        if (!destination)
            return error(87);
        if (append && capacity == bytes / 2)
            text_result(text, bytes - 2, 1, destination, capacity, 0);
        else
            memset(access_at(destination, 2 * capacity, W), 0, 2 * capacity);
        return bytes / 2 + 1;
    }
    if (wide && destination && capacity > bytes / 2 + 1) {
        // A larger UTF-16 buffer is padded, unlike the ANSI wrapper.
        // Validate the full range before touching any byte. The path
        // length limit does not limit the caller's output buffer.
        u64 size = 2ul * capacity;
        u8 *p = access_at(destination, size, W);
        memset(p + bytes, 0, size - bytes);
    }
    return text_result(text, bytes, wide, destination, capacity, 0);
}
static unsigned temp_suffix(u16 *out, unsigned value) {
    static const u16 hex[] = u"0123456789ABCDEF";
    unsigned n = 0;
    for (int shift = 12; shift >= 0; shift -= 4)
        if (n || (value >> shift) || !shift)
            out[n++] = hex[(value >> shift) & 15];
    memcpy(out + n, u".tmp", 10);
    return n + 4;
}
static u32 temp_file_name(int wide, const u64 *a) {
    u64 directory = a[0], prefix = a[1], result = a[3];
    // The low word selects both the name and the creation mode.
    u16 requested = (u16)a[2];
    if (!directory || !prefix || !result)
        return error(87);
    // Capture both strings before writing any potentially aliased result.
    u16 name[260], start[260];
    unsigned path_bytes, prefix_bytes;
    if (!guest_text(&directory, wide, (u8 *)name, sizeof name, &path_bytes)) {
        if (last_error == 206)
            return error(111);
        return 0;
    }
    if (!path_bytes)
        return error(123);
    if (path_bytes > 2 * (260 - 14) || (!wide && directory - a[0] - 1 > 260 - 14))
        return error(111);
    if (!guest_text(&prefix, wide, (u8 *)start, sizeof start, &prefix_bytes))
        return 0;
    u32 saved = last_error;
    // A preselected number still requires a valid directory. Resolve it
    // under the same volume boundary as the eventual CREATE_NEW.
    ResolvedPath parent;
    if (!resolve_counted((u8 *)name, path_bytes, 0, &parent))
        return 0;
    Message attr = {.op = AttributesDisk};
    put_path(&attr, &parent.relative);
    u32 flags = rpc(&attr);
    if (flags == 0xffffffffu || !(flags & 16)) {
        if (flags == 0xffffffffu && last_error != 2 && last_error != 3)
            return 0;
        if (wide) {
            if (path_bytes > 2 && name[path_bytes / 2 - 1] == '\\')
                path_bytes -= 2;
            u8 *p = access_at(result, path_bytes + 4, W);
            memcpy(p, name, path_bytes);
            encode(p + path_bytes, 4, 0);
        }
        return error(267);
    }
    unsigned n = path_bytes / 2;
    if (name[n - 1] != '\\' && name[n - 1] != '/')
        name[n++] = '\\';
    unsigned prefix_units = prefix_bytes > 6 ? 3 : prefix_bytes / 2;
    for (unsigned i = 0; i < prefix_units; ++i) {
        if (start[i] == '/' || start[i] == '\\' || start[i] == ':')
            return error(123);
        name[n++] = start[i];
    }
    unsigned id = requested ? requested : (u16)wall_ticks(0);
    if (!requested && !id)
        id = 1;
    // At most one long name and one DOS alias per live file. If peers
    // keep replacing all candidates, report a collision instead of spinning.
    for (unsigned i = 0; i <= 2 * FileCount; ++i) {
        unsigned length = n + temp_suffix(name + n, id);
        unsigned units_out = wide ? length : ansi_bytes((u8 *)name, length * 2, 0);
        if (units_out >= 260)
            return error(111);
        access_at(result, (units_out + 1) * (wide ? 2 : 1), W);
        if (!requested) {
            ResolvedPath path;
            if (!resolve_counted((u8 *)name, length * 2, 0, &path))
                return 0;
            // CREATE_NEW is a single operation at the shared broker. Never
            // do a separate existence check followed by a truncating open.
            Message open = {.op = OpenDisk, .a = disk_access(0xc0000000), .c = 1};
            put_path(&open, &path.relative);
            u64 file = rpc(&open);
            if (file == ~0ul) {
                if (last_error != 80)
                    return 0;
                id = id == 65535 ? 1 : id + 1;
                continue;
            }
            Message close = {.op = CloseObject, .value = file};
            if (!rpc(&close))
                return 0;
        }
        if (!text_result((u8 *)name, length * 2, wide, result, 260, 0))
            return 0;
        last_error = requested ? saved : 0;
        return id;
    }
    return error(80);
}
static u64 temporary_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiGetTempPath2A:
        last_error = 0;
        return temp_directory(0, (u32)a[0], a[1]);
    case ApiGetTempPathA:
        return temp_directory(0, (u32)a[0], a[1]);
    case ApiGetTempPath2W:
        last_error = 0;
        return temp_directory(1, (u32)a[0], a[1]);
    case ApiGetTempPathW:
        return temp_directory(1, (u32)a[0], a[1]);
    case ApiGetTempFileNameA:
    case ApiGetTempFileNameW:
        return temp_file_name(id == ApiGetTempFileNameW, a);
    default:
        fail("temporary path API", id);
    }
}
