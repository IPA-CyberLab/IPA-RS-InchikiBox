// User-mode ntdll entry points for files and local pipe transfers.
// Marshal guest LLP64 offsets, never host pointers. Keep LastError separate
// from NTSTATUS, even when the shared broker uses a Win32 error internally.
#include "ntname.h"
static u32 native_result(u64 iosb, u32 status, u64 bytes) {
    save(iosb, 4, status);
    save(iosb + 8, 8, bytes);
    return status;
}
#include "ntdevice.h"
// FS_INFORMATION_CLASS. A variable-sized record has a minimum ABI size
// checked before handle lookup and a counted (unterminated) reply.
static u32 native_volume(const u64 *a) {
    static const u8 sizes[] = {[1] = 24, [3] = 24, [4] = 8, [5] = 16, [7] = 32, [11] = 28};
    u32 kind = a[4], capacity = a[3];
    if (kind >= sizeof sizes || !sizes[kind])
        return NtUnsupported;
    if (capacity < sizes[kind])
        return NtShort;
    if (!a[1] || !a[2])
        return NtFault;
    access_at(a[1], 16, W);
    Message m = {.a = 1, .value = a[0]};
    if (!volume_query(&m))
        return native_error(m.error);
    unsigned size = sizes[kind];
    u8 record[32] = {0};
    _Static_assert(12 + FsNameBytes <= sizeof record, "volume name capacity");
    switch (kind) {
    case 1: // FileFsVolumeInformation with no label or object IDs.
        memcpy(record, m.data + 8, 8);
        memcpy(record + 8, m.data, 4);
        size = 18;
        break;
    case 3:
    case 7: {
        unsigned available = (m.b - m.a) / ClusterBytes;
        encode(record, 8, m.b / ClusterBytes);
        encode(record + 8, 8, available);
        if (kind == 7)
            encode(record + 16, 8, available);
        encode(record + size - 8, 4, SectorsPerCluster);
        encode(record + size - 4, 4, SectorBytes);
        break;
    }
    case 4: // FILE_DEVICE_DISK
        encode(record, 4, 7);
        break;
    case 5:
        encode(record, 4, FsFlags);
        encode(record + 4, 4, MaxComponent);
        encode(record + 8, 4, FsNameBytes);
        memcpy(record + 12, fs_name, FsNameBytes);
        size = 12 + FsNameBytes;
        break;
    case 11:
        for (unsigned i = 0; i < 4; i++)
            encode(record + 4 * i, 4, SectorBytes);
        break;
    }
    unsigned n = capacity < size ? capacity : size;
    memcpy(access_at(a[2], n, W), record, n);
    return native_result(a[1], n < size ? RtlOverflow : 0, n);
}
static u32 native_attributes(unsigned id, const u64 *a) {
    int remove = id == ApiNtDeleteFile;
    Message m = {.op = remove ? UnlinkDisk : PathDetails, .c = AcceptDirectory};
    u32 status = native_name(&m, a[0]);
    if (status)
        return status;
    unsigned kind = id == ApiNtQueryAttributesFile ? 4 : 34;
    unsigned size = file_query_size(kind), written = 0;
    if (!remove) {
        if (!a[1])
            return NtFault;
        access_at(a[1], size, W);
    }
    if (!rpc(&m)) {
        // Both workspace volumes cleared the four times and attributes
        // on a missing name/path. The padding, following bytes and the
        // different FILE_NETWORK_OPEN_INFORMATION output stay intact.
        if (id == ApiNtQueryAttributesFile && (m.error == 2 || m.error == 3))
            memset(access_at(a[1], 36, W), 0, 36);
        return native_error(m.error);
    }
    if (!remove && encode_disk_info(&m, kind, a[1], size, &written))
        fail("attribute record size", written);
    return 0;
}
static u32 native_open(int create, const u64 *a) {
    u32 access = a[1], share = a[create ? 6 : 4], disposition = create ? (u32)a[7] : 1,
        options = a[create ? 8 : 5];
    if (!a[0] || !a[3])
        return NtFault;
    if ((share & ~7u) || disposition > 5)
        return NtBadParameter;
    if (((options & 65) == 65) || ((options & 1) && disposition > 3))
        return NtBadParameter;
    if ((options & 0x1000) && !(access & 0x10000))
        return NtBadParameter;
    if (!disposition || (options & ~0x1061u) ||
        (create && (a[4] || ((u32)a[5] & ~0x80u) || a[9] || (u32)a[10])))
        return NtUnsupported;
    if ((options & 32) && !(access & 0xc0100000u))
        return NtBadParameter;
    if ((access & ~0xc017019fu) || ((access & 4) && !(access & 0x40000002u)))
        return NtUnsupported;
    // Native FILE_OPEN, CREATE, OPEN_IF, OVERWRITE, OVERWRITE_IF.
    static const u8 modes[] = {0, 3, 1, 4, 5, 2};
    Message m = {.op = OpenDisk, .a = disk_access(access), .b = share, .c = modes[disposition]};
    m.c |= NativeOpen;
    if (options & 0x1000)
        m.c |= OpenDeleteOnClose;
    if (!(options & 32))
        m.c |= OverlappedOpen;
    if (!(options & 64))
        m.c |= AcceptDirectory;
    if (options & 1)
        m.c |= RequireDirectory;
    u32 status = file_object_name(&m, a[2], device_mode);
    if (status)
        return status;
    if (m.op == NativeDeviceOpen) {
        if (disposition != 1 || (options & 0x1001) || !(options & 32))
            return NtUnsupported;
        m.c = options;
    }
    access_at(a[0], 8, W);
    access_at(a[3], 16, W);
    u64 handle = rpc(&m);
    if (handle == ~0ul)
        return m.op == NativeDeviceOpen && m.a ? m.a : native_error(m.error);
    unsigned changed = disposition == 4 || (disposition == 5 && m.error == 183);
    unsigned created = disposition == 2 || ((disposition == 3 || disposition == 5) && !m.error);
    save(a[0], 8, handle);
    return native_result(a[3], 0, changed ? 3 : created ? 2 : 1);
}
static u32 native_byte_range(int unlock, const u64 *a) {
    unsigned i = unlock ? 1 : 4;
    if (!a[i] || !a[i + 1] || !a[i + 2])
        return NtFault;
    if ((u32)a[i + 3])
        return NtUnsupported;
    access_at(a[i], 16, W);
    u64 start = load(a[i + 1], 8), length = load(a[i + 2], 8);
    if (unlock) {
        if (request_byte_range(a[0], RangeRelease, start, length))
            return native_result(a[i], 0, 0);
        u32 status = native_error(last_error);
        return last_error == 158 ? native_result(a[i], status, 0) : status;
    }
    if (a[2]) {
        if (!apc_space(&apcs[running], a[2]))
            return native_error(last_error);
        access_at(a[2], arm ? 4 : 1, X);
    }
    u32 action = ((u8)a[8] ? RangeTry : 0) | ((u8)a[9] ? RangeExclusive : 0);
    AsyncRequest r = {.block = a[i],
                      .routine = a[2],
                      .context = a[3],
                      .thread = running,
                      .op = QueueRangeLock,
                      .native = 1};
    return acquire_bytes(a[0], a[1], !!a[3], r, (LockRange){start, length, action});
}
static u32 native_transfer(int read, const u64 *a) {
    if (a[8])
        return NtUnsupported;
    if (a[1] && !object_number(a[1]))
        return NtBadHandle;
    u32 length = a[6];
    if (!a[4] || (!a[5] && length))
        return NtFault;
    access_at(a[4], 16, W);
    u64 offset = a[7] ? load(a[7], 8) : ~1ul;
    if ((offset >> 63) && offset != ~1ul && (read || offset != ~0ul))
        return NtBadParameter;
    if (!read && length > VolumeBytes)
        return NtFull;
    if (a[2]) {
        if (!apc_space(&apcs[running], a[2]))
            return native_error(last_error);
        access_at(a[2], arm ? 4 : 1, X);
    }
    if (overlapped_pipes) {
        Message kind = {.op = TypeDisk, .value = a[0]};
        if (!rpc(&kind))
            return native_error(kind.error);
        if (kind.a == 3)
            return native_pipe(read, a);
    }
    u32 n = length > VolumeBytes ? VolumeBytes : length;
    Message m = {.op = read ? ReadAtDisk : WriteAtDisk,
                 .value = a[0],
                 .n = n,
                 .completion_event = a[1],
                 .a = offset,
                 .b = offset >> 32,
                 .c = offset == ~1ul   ? 0
                      : offset == ~0ul ? 2
                                       : 1};
    if (a[2])
        m.c |= DiskWithRoutine;
    else if (a[3]) {
        m.c |= DiskWithContext;
        m.io_context = a[3];
    }
    if (!disk_transfer(&m, a[5], read, 1)) {
        u32 status = native_error(m.error);
        if (m.error == 33 && (read || m.c == DiskSyncConflict))
            return native_result(a[4], status, 0);
        return status;
    }
    u32 status = read && length && !m.n ? NtEof : 0;
    // Cached synchronous replies replace the entire status/pointer union.
    // In other cases only its NTSTATUS member is written.
    save(a[4], m.c == DiskCached ? 8 : 4, status);
    save(a[4] + 8, 8, m.n);
    // PIO_APC_ROUTINE takes context, IO_STATUS_BLOCK pointer and a
    // reserved argument. Win32's completion routine has a different ABI.
    if (a[2])
        append_apc(&apcs[running], (UserApc){a[2], a[3], a[4], 0});
    return status;
}
static u32 native_info(int set, const u64 *a) {
    if (set && ((u32)a[4] == 10 || (u32)a[4] == 65)) {
        if ((u32)a[3] < 24)
            return NtShort;
        if (!a[1] || !a[2])
            return NtFault;
        access_at(a[1], 16, W);
        u32 err = rename_file(a[0], a[2], a[3], a[4]);
        if (err == 267)
            return native_result(a[1], NtBadParameter, 0);
        if (err && err != 183)
            return native_error(err);
        return native_result(a[1], err ? native_error(err) : 0, 0);
    }
    u32 kind = a[4], cap = a[3],
        size = kind == 14     ? 8
               : !set && kind ? file_query_size(kind)
               : set          ? (kind == 19 || kind == 20) ? 8
                                : kind == 4                ? 40
                                : kind == 13               ? 1
                                : kind == 64               ? 4
                                                           : 0
                              : 0;
    if (!size)
        return NtUnsupported;
    if (cap < size)
        return NtShort;
    if (!a[1] || !a[2])
        return NtFault;
    access_at(a[1], 16, W);
    if (kind == 14) {
        Message m = {.op = set ? SeekDisk : CursorDisk, .value = a[0]};
        access_at(a[2], 8, set ? R : W);
        if (set) {
            u64 value = load(a[2], 8);
            if (value >> 63)
                return NtBadParameter;
            m.a = value;
            m.b = value >> 32;
        }
        if (!rpc(&m))
            return native_error(m.error);
        if (!set)
            save(a[2], 8, ((u64)m.b << 32) | m.a);
        return native_result(a[1], 0, set ? 0 : 8);
    }
    unsigned written = 0;
    u32 err = set ? set_disk_info(a[0], kind, a[2], cap)
                  : query_disk_info(a[0], kind, a[2], cap, &written);
    if (err && err != 234)
        return native_error(err);
    return native_result(a[1], err ? RtlOverflow : 0, written);
}
static u32 native_file(unsigned id, const u64 *a) {
    switch (id) {
    case ApiNtClose:
        if (key_number(a[0]))
            return key_status(registry_api(ApiRegCloseKey, a));
        return invoke(ApiCloseHandle, a[0], 0, 0, 0, 0) ? 0 : native_error(last_error);
    case ApiNtQueryAttributesFile:
    case ApiNtQueryFullAttributesFile:
    case ApiNtDeleteFile:
        return native_attributes(id, a);
    case ApiNtOpenFile:
    case ApiNtCreateFile:
        return native_open(id == ApiNtCreateFile, a);
    case ApiNtQueryDirectoryFile:
    case ApiNtQueryDirectoryFileEx: {
        if (a[1] || a[2] || a[3])
            return NtUnsupported;
        if (!a[4])
            return NtFault;
        access_at(a[4], 16, W);
        u32 flags = id == ApiNtQueryDirectoryFileEx ? (u32)a[8] : (!!(u8)a[10] | (!!(u8)a[8] << 1));
        unsigned written = 0;
        u32 status = query_directory(a[0], a[7], flags, a[9], a[5], a[6], &written);
        // Access and structure-size errors precede the directory request.
        // A failed lookup and a regular-file handle complete the IOSB.
        if ((status >> 30) == 3 && status != ScanEmpty && status != NtBadParameter)
            return status;
        return native_result(a[4], status, written);
    }
    case ApiNtQueryVolumeInformationFile:
        return native_volume(a);
    case ApiNtQueryInformationFile:
    case ApiNtSetInformationFile:
        return native_info(id == ApiNtSetInformationFile, a);
    case ApiNtDeviceIoControlFile:
        return native_device(IrpControl, a);
    case ApiNtLockFile:
    case ApiNtUnlockFile:
        return native_byte_range(id == ApiNtUnlockFile, a);
    case ApiNtReadFile:
    case ApiNtWriteFile:
        if (device_range(a[0]))
            return native_device(id == ApiNtReadFile ? IrpRead : IrpWrite, a);
        return native_transfer(id == ApiNtReadFile, a);
    case ApiNtFlushBuffersFile: {
        if (device_range(a[0]))
            return native_device(IrpFlush, a);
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
