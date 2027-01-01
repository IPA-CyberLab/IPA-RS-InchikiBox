#include "location.h"
#include "find.h"
static u64 pipe_rpc(Message *msg);
static int overlapped_pipes;
static u64 create_file(int wide, u64 path, u32 access, u32 share, u64 security, u32 mode, u32 flags,
                       u64 template) {
    // The in-memory volume contains no NT reparse points and has no
    // read-ahead cache or impersonating file server. Do not propagate
    // these hints to pipes, virtual devices or UNC shares.
    enum { OpenReparse = 0x00200000, AccessHints = 0x18000000,
           SecurityPresent = 0x00100000, SecurityIdentify = 0x00010000 };
    unsigned local =
        flags & (AccessHints | OpenReparse | SecurityPresent | SecurityIdentify | 0x04000027);
    if (template)
        fail("unsupported CreateFile template", mode);
    if ((flags & ~local) & ~0x42000080u)
        fail("unsupported CreateFile flags or attributes", flags & ~local & ~0x42000080u);
    if (access & ~0xc0170183u)
        fail("unsupported CreateFile access", access & ~0xc0170183u);
    if (share & ~7u)
        fail("unsupported CreateFile sharing", share & ~7u);
    if (((flags & OpenReparse) && mode == 2) ||
        ((flags & SecurityIdentify) && !(flags & SecurityPresent)))
        return error(87), ~0ul;
    if (mode < 1 || mode > 5)
        return error(87), ~0ul;
    Message msg = {
        .op = OpenDisk, .a = disk_access(access) | ReadMetadata | 0x100000, .b = share, .c = mode};
    if (flags & 0x04000000u) {
        msg.a |= FileDelete;
        msg.c |= OpenDeleteOnClose;
    }
    if (flags & 1)
        msg.c |= CreateReadOnly;
    if (flags & 2)
        msg.c |= CreateHidden;
    if (flags & 4)
        msg.c |= CreateSystem;
    if (flags & 0x02000000u)
        msg.c |= AcceptDirectory;
    if (flags & 0x40000000u)
        msg.c |= OverlappedOpen;
    if (!default_security(security, &msg.inherit))
        return ~0ul;
    if (!file_argument(&msg, path, wide))
        return ~0ul;
    if (local && msg.n >= 4 && decode(msg.data, 4) == 0x005c005cu)
        return error(50), ~0ul;
    // Pipes use their own two-direction access mask. The device IRP also needs the full mask.
    if ((msg.n >= 8 && decode(msg.data, 8) == 0x005c002e005c005cul) || pnp_path(msg.data, msg.n)) {
        if (access & ~0xc0000003u)
            return error(50), ~0ul;
        if (pipe_path(&msg)) {
            msg.a &= 3;
            if (msg.c & OverlappedOpen)
                overlapped_pipes = 1;
        } else if (msg.c & OverlappedOpen)
            return error(50), ~0ul;
    }
    return rpc(&msg);
}
// CREATEFILE2_EXTENDED_PARAMETERS has distinct attribute, I/O and SQOS
// fields. Validate them independently before adapting to the common open.
static u64 create_file2(const u64 *a) {
    u64 security = 0;
    u32 options = 0;
    if (a[4]) {
        if (load(a[4], 4) != 32)
            return error(87), ~0ul;
        const u8 *p = access_at(a[4], 32, R);
        u32 attributes = decode(p + 4, 4), flags = decode(p + 8, 4), qos = decode(p + 12, 4);
        if ((attributes & ~0xa7u) || (flags & ~0x5e200000u) || (qos & ~0x00110000u) ||
            decode(p + 24, 8))
            return error(50), ~0ul;
        options = attributes | flags | qos;
        security = decode(p + 16, 8);
    }
    return create_file(1, a[0], a[1], a[2], security, a[3], options, 0);
}
static int disk_transfer(Message *m, u64 buffer, int reading, int native) {
    int large = m->n > FileBytes;
    if (large)
        m->op = reading ? ReadLarge : WriteLarge;
    u8 *data = large ? transfer_bytes : m->data;
    io_buffer(buffer, m->n, reading ? W : R);
    if (!reading)
        copy_buffer(buffer, data, m->n, R);
    int ok = large || native ? rpc(m) : pipe_rpc(m);
    if (reading)
        copy_buffer(buffer, data, m->n, W);
    return ok;
}
static int file_io(u64 handle, int reading, u64 buffer, u32 n, u64 count) {
    if (n > VolumeBytes && !reading)
        return error(112);
    if (n > FileBytes) {
        // Keep pipe messages bounded. A disk request is never parked in a
        // pipe wait queue while it owns the process's large transfer buffer.
        Message kind = {.op = TypeDisk, .value = handle};
        if (!rpc(&kind))
            return 0;
        if (kind.a != 1) {
            if (!reading)
                return error(112);
            n = FileBytes;
        } else if (n > VolumeBytes)
            n = VolumeBytes;
    }
    Message msg = {.op = reading ? ReadDisk : WriteDisk, .n = n, .value = handle};
    int ok = disk_transfer(&msg, buffer, reading, 0);
    save(count, 4, msg.n);
    return ok;
}
#include "dirquery.h"
#include "ntname.h"
#include "drive.h"
#include "rename.h"
#include "fileinfo.h"
// File offsets and lengths are assembled from DWORDs on both Win64
// ABIs. Nothing in this request refers to the worker's address space.
static int request_byte_range(u64 handle, u32 action, u64 pos, u64 length) {
    Message m = {.op = ChangeByteRange, .n = 16, .value = handle, .a = action};
    encode(m.data, 8, pos);
    encode(m.data + 8, 8, length);
    return rpc(&m);
}
static int change_bytes(unsigned id, const u64 *a);
static u64 replace_file(const u64 *a, int wide) {
    if (!a[0] || !a[1] || a[4] || a[5])
        return error(87);
    if ((u32)a[3] & ~6u)
        return error(50);
    Message m = {.op = ReplaceDisk, .c = a[3]};
    _Static_assert(3 * sizeof(Name) <= sizeof m.data, "three local file names");
    for (unsigned i = 0; i < (a[2] ? 3u : 2u); ++i) {
        ResolvedPath path;
        if (!resolve_path(a[i], wide, 0, &path))
            return 0;
        if (!path.relative.ch[0] || path.trailing)
            return error(3);
        unsigned n = units(&path.relative) * 2;
        memcpy(m.data + m.n, path.relative.ch, n);
        if (!i)
            m.a = n;
        if (i == 1)
            m.b = n;
        m.n += n;
    }
    return rpc(&m);
}
static u64 disk_api(unsigned id, const u64 *a) {
    if (id == ApiReplaceFileA || id == ApiReplaceFileW)
        return replace_file(a, id == ApiReplaceFileW);
    if (id == ApiLockFile || id == ApiUnlockFile || id == ApiLockFileEx || id == ApiUnlockFileEx)
        return change_bytes(id, a);
    if (id == ApiGetFileInformationByHandle || id == ApiGetFileInformationByHandleEx ||
        id == ApiSetFileInformationByHandle || id == ApiSetFileAttributesW ||
        id == ApiSetFileAttributesA)
        return handle_info(id, a);
    int wide = 0;
    switch (id) {
    case ApiGetFileAttributesA:
        id = ApiGetFileAttributesW;
        break;
    case ApiDeleteFileA:
        id = ApiDeleteFileW;
        break;
    case ApiMoveFileA:
        id = ApiMoveFileW;
        break;
    case ApiMoveFileWithProgressA:
        id = ApiMoveFileWithProgressW;
        break;
    case ApiMoveFileExA:
        id = ApiMoveFileExW;
        break;
    case ApiCopyFileA:
        id = ApiCopyFileW;
        break;
    default:
        wide = 1;
        break;
    }
    Message m = {0};
    if (id == ApiGetFileAttributesW || id == ApiDeleteFileW || id == ApiMoveFileW ||
        id == ApiMoveFileExW || id == ApiMoveFileWithProgressW || id == ApiCopyFileW) {
        m.op = id == ApiGetFileAttributesW ? AttributesDisk
               : id == ApiDeleteFileW      ? DeleteDisk
               : id == ApiCopyFileW        ? CopyDisk
                                           : MoveDisk;
        if (!file_argument(&m, a[0], wide))
            return m.op == AttributesDisk ? 0xffffffffu : 0;
        if (m.op == CopyDisk || m.op == MoveDisk) {
            // A move within our single private volume is a rename. No
            // bytes are copied and the broker saves before responding.
            if (m.op == MoveDisk) {
                u32 flags = id == ApiMoveFileW ? 0 : id == ApiMoveFileExW ? a[2] : a[4];
                if (flags & ~(1u | 2u | 8u))
                    return error(50);
                m.b = flags & 1;
            } else
                m.b = !!(u32)a[2];
            Message second = {.op = m.op};
            if (!file_argument(&second, a[1], wide))
                return 0;
            m.a = m.n;
            memcpy(m.data + m.n, second.data, second.n);
            m.n += second.n;
        }
        return rpc(&m);
    }
    m.value = a[0];
    u64 result = 0;
    if (id == ApiGetFileType) {
        if (a[0] < FirstFile) {
            int index = slot(a[0]);
            if (index < 0)
                return error(InvalidHandle);
            if (index == 0 && !streams[0].readable)
                return error(InvalidHandle);
            return standard_type[index];
        }
        m.op = TypeDisk;
    } else if (id == ApiGetFileSizeEx) {
        m.op = SizeDisk;
        if (!a[1])
            return error(87);
        result = a[1];
    } else if (id == ApiSetFilePointer) {
        m.op = SeekDisk;
        m.a = a[1];
        m.c = a[3];
        m.seek_format = a[2] ? SeekHighLow : SeekLowOnly;
        u8 *high = a[2] ? access_at(a[2], 4, R | W) : 0;
        m.b = high ? decode(high, 4) : (m.a >> 31 ? ~0u : 0u);
        if (!rpc(&m))
            return 0xffffffffu;
        if (high)
            encode(high, 4, m.b);
        if (m.a == 0xffffffffu)
            last_error = 0;
        return m.a;
    } else if (id == ApiSetFilePointerEx) {
        m.op = SeekDisk;
        m.a = a[1];
        m.b = a[1] >> 32;
        m.c = a[3];
        result = a[2];
    } else if (id == ApiSetEndOfFile)
        m.op = EndDisk;
    else
        fail("disk API", id);
    if (result)
        access_at(result, 8, W);
    if (!rpc(&m))
        return 0;
    if (result)
        save(result, 8, ((u64)m.b << 32) | m.a);
    return id == ApiGetFileType ? m.a : 1;
}
