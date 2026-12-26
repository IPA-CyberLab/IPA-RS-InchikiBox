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
    if (security || template || flags != 128 || (mode != 2 && mode != 3) || !access ||
        (access & 0x3fffffff) || (share & ~3u))
        fail("unsupported CreateFileW options", mode);
    Message msg = {
        .op = OpenDisk, .a = (access >> 31) | ((access >> 29) & 2), .b = share, .c = mode};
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
