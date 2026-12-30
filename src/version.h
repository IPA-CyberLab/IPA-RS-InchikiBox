#include "versioninfo.h"
#include "versionfile.h"
// A synchronous query owns this buffer through the copy into guest memory.
// Keep it out of the broker, guest address space and the per-thread stack.
static u8 version_buffer[65536];
static u32 version_read(u64 handle, unsigned *length) {
    Message m = {.op = SizeDisk, .value = handle};
    if (!rpc(&m))
        return last_error;
    if (m.b)
        return 50;
    FileLink view = {.handle = handle, .length = m.a};
    LinkInput input = {.source = &view, .read = file_link_read};
    u32 status =
        version_file_data(&input, view.length, version_buffer, sizeof version_buffer, length);
    return view.status ? view.status : status;
}
static u32 version_disk(u64 name, int wide, unsigned *length) {
    ResolvedPath path;
    if (!resolve_path(name, wide, 0, &path))
        return last_error;
    if (!path.relative.ch[0] || path.trailing)
        return 5;
    Message m = {.op = OpenDisk, .a = disk_access(0x80000000), .b = 1, .c = 3};
    put_path(&m, &path.relative);
    u64 handle = rpc(&m);
    if (handle == ~0ul)
        return last_error;
    u32 result = version_read(handle, length);
    m = (Message){.op = CloseObject, .value = handle};
    if (!rpc(&m))
        return last_error;
    return result;
}
// Prefer loader identities for approved images. All other reads go through
// the caller's virtual volume, with the usual sharing and access checks.
static const u8 *version_resource(u64 name, int wide, unsigned *length) {
    if (!name) {
        last_error = 87;
        return 0;
    }
    int index = by_module_name(name, wide, 0, 0);
    if (index < 0)
        index = by_module_name(name, wide, 1, 0);
    const u8 *bytes;
    unsigned size = 0;
    if (index < 0) {
        u32 status = version_disk(name, wide, &size);
        if (status) {
            last_error = status;
            return 0;
        }
        bytes = version_buffer;
    } else {
        Module *m = module_image(index);
        if (!m->size[2]) {
            last_error = NoResourceData;
            return 0;
        }
        ResourceKey type = {.number = 16}, key = {.number = 1};
        const u8 *entry = resource_info(m, &type, &key, 0);
        if (!entry)
            return 0;
        size = decode(entry + 4, 4);
        bytes = image_table(m, decode(entry, 4), size);
    }
    VersionNode root;
    if (!version_root(bytes, size, &root)) {
        last_error = 13;
        return 0;
    }
    *length = root.end;
    return bytes;
}
// The observed Unicode buffer keeps a second area after the four-byte
// marker. Offset a converted string by the same amount in that area so
// the results of distinct ANSI queries remain valid simultaneously.
enum { VersionMarker = 0x58324546 };
static u64 version_copy(const u64 *a, int size_only, int wide) {
    if (size_only && a[1])
        save(a[1], 4, 0);
    unsigned size;
    const u8 *source = version_resource(a[0], wide, &size);
    if (!source)
        return 0;
    if (size_only)
        return 2 * size + 4;
    if (!a[3])
        return error(87);
    u32 capacity = a[2];
    if (capacity < 92)
        return error(122);
    unsigned copied = ((capacity - 4) >> 1) & ~3u;
    if (capacity >= 2 * size + 4)
        copied = size;
    // The comparison systems emit a truncated block first. Once there
    // is room for the 92-byte header and marker, the entire fixed file
    // information is written, even when that replaces the marker.
    unsigned written = copied + 4;
    if (capacity >= 96 && written < 92)
        written = 92;
    u8 *dest = access_at(a[3], written, W);
    memcpy(dest, source, copied);
    encode(dest, 2, copied);
    encode(dest + copied, 4, VersionMarker);
    if (capacity < 96)
        return error(13);
    if (copied < 92)
        memcpy(dest + 40, source + 40, 52);
    last_error = 0;
    return 1;
}
static u64 version_query(const u64 *a, int wide) {
    if (!a[0] || !a[1] || !a[2] || !a[3])
        return error(87);
    u16 path[ImageUnits];
    unsigned length = 0;
    if (load(a[1], wide ? 2 : 1) && !module_name(a[1], wide, path, &length))
        return error(87);
    unsigned size = load(a[0], 2);
    if (size < 8)
        return error(13);
    const u8 *bytes = access_at(a[0], size, R);
    VersionNode v;
    if (!version_root(bytes, size, &v))
        return error(13);
    if (!version_lookup(bytes, &v, path, length) || v.value > v.end) {
        save(a[3], 4, 0);
        return error(NoResourceType);
    }
    u64 value = a[0] + (v.count ? v.value : v.key + 2 * v.units);
    unsigned count = v.count;
    if (!wide && v.text && count) {
        if (load(a[0] + size, 4) != VersionMarker)
            return error(13);
        // v.value+2*count was validated against the root length. The
        // conversion fits at most two CP932 bytes per UTF-16 unit.
        value += size + 4;
        u8 *dest = access_at(value, count * 2, W);
        unsigned used = 0;
        for (unsigned i = 0; i < count; i++) {
            unsigned n = encode_sjis(decode(bytes + v.value + i * 2, 2), dest + used);
            if (!n)
                return error(1113);
            used += n;
        }
        count = used;
    }
    save(a[2], 8, value);
    save(a[3], 4, count);
    last_error = 0;
    return 1;
}
static u64 version_api(unsigned id, const u64 *a) {
    if (id == ApiVerQueryValueW || id == ApiVerQueryValueA)
        return version_query(a, id == ApiVerQueryValueW);
    int size_only = id == ApiGetFileVersionInfoSizeW || id == ApiGetFileVersionInfoSizeA ||
                    id == ApiGetFileVersionInfoSizeExW || id == ApiGetFileVersionInfoSizeExA;
    int wide = id == ApiGetFileVersionInfoW || id == ApiGetFileVersionInfoSizeW ||
               id == ApiGetFileVersionInfoExW || id == ApiGetFileVersionInfoSizeExW;
    if (id == ApiGetFileVersionInfoSizeExW || id == ApiGetFileVersionInfoSizeExA ||
        id == ApiGetFileVersionInfoExW || id == ApiGetFileVersionInfoExA) {
        if ((u32)a[0] & ~3u)
            return error(50);
        a++;
    }
    return version_copy(a, size_only, wide);
}
