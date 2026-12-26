// Marshal bounded values only. The broker associates the request with
// the process by its dedicated pipe, never by a guest-supplied PID.
static u64 rpc(Message *m) {
    unsigned op = m->op, n = m->n;
    if (op == QueryValue)
        n = m->c && m->a < ValueBytes ? m->a : m->c ? ValueBytes : 0;
    m->error = last_error;
    if (!packet(Write, requests[1], m, 0) || !packet(Read, replies[0], m, 1) || m->op != op ||
        m->n > n)
        fail("IPC transport", op);
    last_error = m->error;
    return m->value;
}
static void name_argument(Message *m, u64 path) {
    if (!path && m->op == OpenEvent)
        return;
    for (unsigned i = 0; i < NameUnits; i++) {
        unsigned c = load(path + i * 2, 2);
        if (!c) {
            if (!i)
                fail("empty object name", path);
            m->n = 2 * i;
            return;
        }
        encode(m->data + 2 * i, 2, c);
    }
    fail("long object name", path);
}
static u64 create_file(u64 path, u32 access, u32 share, u64 security, u32 mode, u32 flags,
                       u64 template) {
    if (security || template || (flags & ~128u) || (access & 0x3ffeffffu) || (share & ~7u))
        fail("unsupported CreateFileW options", mode);
    Message msg = {.op = OpenDisk,
                   .a = (access >> 31) | ((access >> 29) & 2) | ((access >> 14) & 4),
                   .b = share,
                   .c = mode};
    name_argument(&msg, path);
    return rpc(&msg);
}
static u64 event_api(unsigned api, u64 h, u64 b, u32 c, u64 d) {
    Message msg = {.value = h};
    if (api == ApiCreateEventW) {
        if (h)
            fail("unsupported event security attributes", h);
        msg.op = OpenEvent;
        msg.a = b;
        msg.b = c;
        name_argument(&msg, d);
    } else {
        msg.op = api == ApiSetEvent ? Signal : api == ApiResetEvent ? Reset : Wait;
        msg.a = b;
    }
    return rpc(&msg);
}
static int file_io(u64 handle, int reading, u64 buffer, u32 n, u64 count) {
    if (n > FileBytes && !reading)
        return error(112);
    if (n > FileBytes)
        n = FileBytes;
    Message msg = {.op = reading ? ReadDisk : WriteDisk, .n = n, .value = handle};
    u8 *p = n ? access_at(buffer, n, reading ? W : R) : 0;
    if (!reading)
        for (unsigned i = 0; i < n; i++)
            msg.data[i] = p[i];
    int ok = rpc(&msg);
    if (reading)
        for (unsigned i = 0; i < msg.n; i++)
            p[i] = msg.data[i];
    save(count, 4, msg.n);
    return ok;
}
static u64 disk_api(unsigned id, const u64 *a) {
    Message m = {0};
    if (id == ApiGetFileAttributesW || id == ApiDeleteFileW || id == ApiMoveFileW ||
        id == ApiMoveFileExW || id == ApiCopyFileW) {
        m.op = id == ApiGetFileAttributesW ? AttributesDisk
               : id == ApiDeleteFileW      ? DeleteDisk
               : id == ApiCopyFileW        ? CopyDisk
                                           : MoveDisk;
        name_argument(&m, a[0]);
        if (m.op == CopyDisk || m.op == MoveDisk) {
            if (id == ApiMoveFileExW && ((u32)a[2] & ~1u))
                fail("unsupported MoveFileExW flags", a[2]);
            Message second = {.op = m.op};
            name_argument(&second, a[1]);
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
