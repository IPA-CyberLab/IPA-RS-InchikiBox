// Numbered legacy locks are process-local. Public FILE pointers address
// a guest array, but neither its bytes nor lock numbers select host objects.
enum { CrtLocks = 64, CrtStreams = 3, CrtStreamSize = 48 };
static LocalGuard crt_locks[CrtLocks], crt_stream_locks[CrtStreams];
static u64 crt_streams, crt_handles[CrtStreams];
static u64 crt_iob(void) {
    if (!crt_streams) {
        Block *b = allocate(CrtStreams * CrtStreamSize, CrtStorage);
        if (!b)
            fail("no storage for standard streams", CrtStreams);
        crt_streams = address_of(b);
        for (u32 i = 0; i < CrtStreams; i++) {
            u64 p = crt_streams + i * CrtStreamSize;
            save(p + 24, 4, i ? 2 : 1);
            save(p + 28, 4, i);
            crt_handles[i] = standard[i];
            crt_stream_locks[i] = (LocalGuard){.address = p, .critical = 1, .internal = 1};
        }
    }
    return crt_streams;
}
static unsigned crt_descriptor(u64 p) {
    u64 delta = p - crt_streams;
    if (!crt_streams || delta >= CrtStreams * CrtStreamSize || delta % CrtStreamSize)
        fail("unknown CRT stream", p);
    return delta / CrtStreamSize;
}
static u64 crt_lock(unsigned id, u64 arg) {
    LocalGuard *g;
    if (id == Api_lock || id == Api_unlock) {
        u32 number = arg;
        if (!number || number >= CrtLocks)
            fail("unsupported CRT lock number", number);
        g = crt_locks + number;
        if (!g->internal)
            *g = (LocalGuard){.address = number, .critical = 1, .internal = 1};
        if (id == Api_lock && g->writer == running + 1)
            fail("repeated numbered CRT lock", number);
    } else {
        g = crt_stream_locks + crt_descriptor(arg);
    }
    if (id == Api_unlock || id == Api_unlock_file)
        drop_guard(g, 0);
    else if (!try_guard(g, running, 0))
        return delay_guard(g, 0, 0, 0xffffffffu);
    return 0;
}
static u64 crt_fileno(u64 p) {
    if (p)
        return crt_descriptor(p);
    crt_error(22);
    return 0xffffffffu;
}
static u64 crt_oshandle(u32 fd) {
    if (fd >= CrtStreams) {
        crt_error(9);
        return ~0ul;
    }
    crt_iob();
    return crt_handles[fd];
}
