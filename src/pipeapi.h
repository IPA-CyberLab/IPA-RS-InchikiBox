// Only these synchronous operations may put their guest thread to sleep.
// The scheduler returns it to the same gate to collect the broker's reply.
static u64 pipe_rpc(Message *m) {
    m->c = running;
    u64 ok = rpc(m);
    if (!ok && m->a == PipeDeferred) {
        if (nesting || in_callback)
            fail("blocking pipe in callback", m->op);
        block_until(PIPE_WAIT_BASE + running, 0, m->b);
    }
    return ok;
}
static u64 pipe_api(unsigned id, const u64 *a) {
    Message m = {.value = a[0]};
    if (id == ApiCancelIo || id == ApiCancelIoEx)
        return cancel_async(a[0], id == ApiCancelIoEx, id == ApiCancelIoEx ? a[1] : 0);
    if (id == ApiCreatePipe) {
        if (!a[0] || !a[1] || a[0] == a[1])
            return error(87);
        if (!default_security(a[2], &m.inherit))
            return 0;
        access_at(a[0], 8, W);
        access_at(a[1], 8, W);
        m.op = AnonymousPipe;
        m.value = 0;
        m.a = a[3];
        if (!rpc(&m))
            return 0;
        save(a[0], 8, m.a);
        save(a[1], 8, m.b);
        return 1;
    }
    if (id == ApiCreateNamedPipeW) {
        if (!default_security(a[7], &m.inherit))
            return ~0ul;
        if ((u32)a[1] & 0x40000000u)
            overlapped_pipes = 1;
        m.op = NewPipe;
        name_argument(&m, a[0]);
        encode(m.data + m.n, 4, a[6]);
        m.n += 4;
        m.a = a[1];
        m.b = a[2];
        m.c = a[3];
        m.value = (a[5] << 32) | (u32)a[4];
        return rpc(&m);
    }
    if (id == ApiWaitNamedPipeW) {
        m.op = AwaitPipe;
        name_argument(&m, a[0]);
        m.value = 0;
        m.a = a[1];
        return pipe_rpc(&m);
    }
    if (id == ApiConnectNamedPipe) {
        if (a[1]) {
            access_at(a[1], 32, R);
            access_at(a[1], 16, W);
            return submit_async(QueuePipeConnect, a[0], 0, 0, 0, a[1], 0);
        }
        m.op = ListenPipe;
        return pipe_rpc(&m);
    }
    if (id == ApiDisconnectNamedPipe) {
        m.op = DisconnectPipe;
        return rpc(&m);
    }
    if (id == ApiGetNamedPipeClientProcessId || id == ApiGetNamedPipeServerProcessId) {
        if (!a[1])
            return error(87);
        access_at(a[1], 4, W);
        m.op = PipePeer;
        m.a = id == ApiGetNamedPipeServerProcessId;
        if (!rpc(&m))
            return 0;
        save(a[1], 4, m.a);
        return 1;
    }
    if (id == ApiGetNamedPipeInfo || id == ApiGetNamedPipeHandleStateW) {
        int state = id == ApiGetNamedPipeHandleStateW;
        if (state && (a[3] || a[4] || a[5]))
            return error(50);
        m.op = state ? PipeState : PipeInfo;
        for (unsigned i = 1; i <= (state ? 2u : 4u); i++)
            if (a[i])
                access_at(a[i], 4, W);
        if (!rpc(&m))
            return 0;
        if (a[1])
            save(a[1], 4, m.a);
        if (a[2])
            save(a[2], 4, m.b);
        if (a[3])
            save(a[3], 4, m.c);
        if (a[4])
            save(a[4], 4, m.value);
        return 1;
    }
    if (id == ApiSetNamedPipeHandleState) {
        if (!a[1] || a[2] || a[3])
            return error(50);
        m.op = PipeMode;
        m.a = load(a[1], 4);
        return rpc(&m);
    }
    if (id != ApiPeekNamedPipe)
        fail("unsupported pipe API", id);
    m.op = PipePeek;
    m.n = a[1] ? (u32)a[2] : 0;
    if (m.n > FileBytes)
        m.n = FileBytes;
    io_buffer(a[1], m.n, W);
    for (unsigned i = 3; i <= 5; i++)
        if (a[i])
            access_at(a[i], 4, W);
    if (!rpc(&m))
        return 0;
    copy_buffer(a[1], m.data, m.n, W);
    if (a[3])
        save(a[3], 4, m.n);
    if (a[4])
        save(a[4], 4, m.a);
    if (a[5])
        save(a[5], 4, m.b);
    return 1;
}
