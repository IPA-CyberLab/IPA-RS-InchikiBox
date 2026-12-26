// User-mode ntdll entry points for synchronous files in the session volume.
// Marshal guest LLP64 offsets, never host pointers. Keep LastError separate
// from NTSTATUS, even when the shared broker uses a Win32 error internally.
#include "ntname.h"
static u32 native_error(u32 err) {
    switch (err) {
    case 2:
        return 0xc0000034u;
    case 3:
        return NtBadPath;
    case 4:
        return 0xc000011fu;
    case 5:
        return 0xc0000022u;
    case 6:
        return NtBadHandle;
    case 32:
        return 0xc0000043u;
    case 50:
        return NtUnsupported;
    case 80:
    case 183:
        return 0xc0000035u;
    case 87:
        return NtBadParameter;
    case 112:
        return NtFull;
    case 123:
        return NtBadName;
    case 1224:
        return 0xc0000243u;
    default:
        fail("NT file error", err);
    }
}
static u32 native_result(u64 iosb, u32 status, u64 bytes) {
    save(iosb, 4, status);
    save(iosb + 8, 8, bytes);
    return status;
}
static u32 native_open(int create, const u64 *a) {
    u32 access = a[1], share = a[create ? 6 : 4], disposition = create ? (u32)a[7] : 1,
        options = a[create ? 8 : 5];
    if (!a[0] || !a[3])
        return NtFault;
    if ((share & ~7u) || disposition > 5)
        return NtBadParameter;
    if (!disposition || !(options & 32) || (options & ~0x60u) ||
        (create && (a[4] || ((u32)a[5] & ~0x80u) || a[9] || (u32)a[10])))
        return NtUnsupported;
    if (!(access & 0xc0100000u))
        return NtBadParameter;
    if ((access & ~0xc013019fu) || ((access & 4) && !(access & 0x40000002u)))
        return NtUnsupported;
    // Native FILE_OPEN, CREATE, OPEN_IF, OVERWRITE, OVERWRITE_IF.
    static const u8 modes[] = {0, 3, 1, 4, 5, 2};
    Message m = {.op = OpenDisk,
                 .a = !!(access & 0x80000001u) | (!!(access & 0x40000002u) << 1) |
                      (!!(access & 0x10000u) << 2),
                 .b = share,
                 .c = modes[disposition]};
    u32 status = native_name(&m, a[2]);
    if (status)
        return status;
    access_at(a[0], 8, W);
    access_at(a[3], 16, W);
    u64 handle = rpc(&m);
    if (handle == ~0ul)
        return native_error(m.error);
    unsigned changed = disposition == 4 || (disposition == 5 && m.error == 183);
    unsigned created = disposition == 2 || ((disposition == 3 || disposition == 5) && !m.error);
    save(a[0], 8, handle);
    return native_result(a[3], 0, changed ? 3 : created ? 2 : 1);
}
static u32 native_transfer(int read, const u64 *a) {
    if (a[1] || a[2] || a[3] || a[8])
        return NtUnsupported;
    u32 length = a[6];
    if (!a[4] || (!a[5] && length))
        return NtFault;
    access_at(a[4], 16, W);
    u64 offset = a[7] ? load(a[7], 8) : ~1ul;
    if ((offset >> 63) && offset != ~1ul && (read || offset != ~0ul))
        return NtBadParameter;
    if (!read && length > FileBytes)
        return NtFull;
    u32 n = length > FileBytes ? FileBytes : length;
    Message m = {.op = read ? ReadAtDisk : WriteAtDisk,
                 .value = a[0],
                 .n = n,
                 .a = offset,
                 .b = offset >> 32,
                 .c = offset == ~1ul   ? 0
                      : offset == ~0ul ? 2
                                       : 1};
    if (n)
        io_buffer(a[5], n, read ? W : R);
    if (!read && n)
        copy_buffer(a[5], m.data, n, R);
    if (!rpc(&m))
        return native_error(m.error);
    if (read && m.n)
        copy_buffer(a[5], m.data, m.n, W);
    if (read && length && !m.n)
        return native_result(a[4], NtEof, 0);
    return native_result(a[4], 0, m.n);
}
static u32 native_info(int set, const u64 *a) {
    u32 kind = a[4], size = kind == 5 ? 24 : 8;
    if (kind != 14 && kind != (set ? 20u : 5u))
        return NtUnsupported;
    if ((u32)a[3] < size)
        return NtShort;
    if (!a[1] || !a[2])
        return NtFault;
    access_at(a[1], 16, W);
    access_at(a[2], size, set ? R : W);
    Message m = {.op = kind == 5    ? DescribeDisk
                       : kind == 20 ? ResizeDisk
                       : set        ? SeekDisk
                                    : CursorDisk,
                 .value = a[0]};
    if (set) {
        u64 value = load(a[2], 8);
        if (value >> 63)
            return NtBadParameter;
        m.a = value;
        m.b = value >> 32;
    }
    if (!rpc(&m))
        return native_error(m.error);
    u64 value = ((u64)m.b << 32) | m.a;
    if (kind == 5) {
        save(a[2], 8, value ? FileBytes : 0);
        save(a[2] + 8, 8, value);
        save(a[2] + 16, 4, 1);
        save(a[2] + 20, 4, m.c);
    } else if (!set)
        save(a[2], 8, value);
    return native_result(a[1], 0, set ? 0 : size);
}
static u32 native_file(unsigned id, const u64 *a) {
    switch (id) {
    case ApiNtClose:
        return invoke(ApiCloseHandle, a[0], 0, 0, 0, 0) ? 0 : native_error(last_error);
    case ApiNtOpenFile:
    case ApiNtCreateFile:
        return native_open(id == ApiNtCreateFile, a);
    case ApiNtQueryInformationFile:
    case ApiNtSetInformationFile:
        return native_info(id == ApiNtSetInformationFile, a);
    case ApiNtReadFile:
    case ApiNtWriteFile:
        return native_transfer(id == ApiNtReadFile, a);
    case ApiNtFlushBuffersFile: {
        if (!a[1])
            return NtFault;
        access_at(a[1], 16, W);
        Message m = {.op = CommitDisk, .value = a[0]};
        if (!rpc(&m))
            return native_error(m.error);
        return native_result(a[1], 0, 0);
    }
    default:
        fail("native file API", id);
    }
}
