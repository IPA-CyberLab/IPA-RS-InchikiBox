#include "location.h"
#include "find.h"
static u64 pipe_rpc(Message *msg);
static u64 create_file(int wide, u64 path, u32 access, u32 share, u64 security, u32 mode, u32 flags,
                       u64 template) {
    if (template || (flags & ~128u) || (access & 0x3ffeffffu) || (share & ~7u))
        fail("unsupported CreateFileW options", mode);
    Message msg = {.op = OpenDisk,
                   .a = (access >> 31) | ((access >> 29) & 2) | ((access >> 14) & 4),
                   .b = share,
                   .c = mode};
    if (!default_security(security, &msg.inherit))
        return ~0ul;
    if (!file_argument(&msg, path, wide))
        return ~0ul;
    return rpc(&msg);
}
static int file_io(u64 handle, int reading, u64 buffer, u32 n, u64 count) {
    if (n > FileBytes && !reading)
        return error(112);
    if (n > FileBytes)
        n = FileBytes;
    Message msg = {.op = reading ? ReadDisk : WriteDisk, .n = n, .value = handle};
    io_buffer(buffer, n, reading ? W : R);
    if (!reading)
        copy_buffer(buffer, msg.data, n, R);
    int ok = pipe_rpc(&msg);
    if (reading)
        copy_buffer(buffer, msg.data, msg.n, W);
    save(count, 4, msg.n);
    return ok;
}
static u64 disk_api(unsigned id, const u64 *a) {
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
        id == ApiMoveFileExW || id == ApiCopyFileW) {
        m.op = id == ApiGetFileAttributesW ? AttributesDisk
               : id == ApiDeleteFileW      ? DeleteDisk
               : id == ApiCopyFileW        ? CopyDisk
                                           : MoveDisk;
        if (!file_argument(&m, a[0], wide))
            return m.op == AttributesDisk ? 0xffffffffu : 0;
        if (m.op == CopyDisk || m.op == MoveDisk) {
            if (id == ApiMoveFileExW && ((u32)a[2] & ~1u))
                fail("unsupported MoveFileExW flags", a[2]);
            Message second = {.op = m.op};
            if (!file_argument(&second, a[1], wide))
                return 0;
            m.a = m.n;
            m.b = id == ApiMoveFileW ? 0 : !!(u32)a[2];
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
