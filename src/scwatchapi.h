// Local to one PE worker. Neither an address nor a process/thread choice
// goes on the wire. Reserve one APC slot before the broker accepts a watch.
typedef struct {
    u64 handle, buffer, callback;
    unsigned thread, mask, wide;
} ScLocalWatch;
static ScLocalWatch sc_pending[ScWatchLimit];
static unsigned sc_local_slot(u64 handle) {
    for (unsigned mask = sc_waiting; mask; mask &= mask - 1) {
        unsigned i = __builtin_ctz(mask);
        if (sc_pending[i].handle == handle)
            return i;
    }
    return ScWatchLimit;
}
static void sc_release_slot(unsigned i) {
    ApcQueue *q = &apcs[sc_pending[i].thread];
    if (!q->reserved)
        fail("missing service callback reservation", i);
    q->reserved--;
    sc_waiting &= ~(1u << i);
    sc_pending[i] = (ScLocalWatch){0};
}
static void sc_drop_local(u64 handle) {
    unsigned i = sc_local_slot(handle);
    if (i < ScWatchLimit)
        sc_release_slot(i);
}
static void sc_exit_thread(unsigned thread) {
    u32 saved = last_error;
    for (unsigned mask = sc_waiting; mask; mask &= mask - 1) {
        unsigned i = __builtin_ctz(mask);
        if (sc_pending[i].thread != thread)
            continue;
        Message m = {.op = ScUnwatch, .value = sc_pending[i].handle};
        if (!rpc(&m))
            fail("service notification cancellation", m.error);
        sc_release_slot(i);
    }
    last_error = saved;
}
// A created key has a leading slash. The caller owns the resulting
// double-terminated LocalAlloc buffer, in the encoding used to subscribe.
static u64 sc_notification_names(const Message *m, int wide) {
    if (!m->n || (m->n & 1) || m->n > ScNoticeBytes)
        fail("service key length", m->n);
    unsigned slash = m->a == ScCreated, unit = wide ? 2 : 1;
    unsigned length = wide ? m->n : ansi_bytes(m->data, m->n, 0);
    unsigned bytes = length + unit * (slash + 2);
    Block *b = allocate(bytes, LocalFixed);
    if (!b)
        return 0;
    u8 *p = access_at(b->handle, bytes, W);
    if (slash) {
        encode(p, unit, '/');
        p += unit;
    }
    if (wide)
        memcpy(p, m->data, m->n);
    else
        ansi_bytes(m->data, m->n, p);
    memset(p + length, 0, 2 * unit);
    return b->handle;
}
static void sc_collect_local(void) {
    u32 saved = last_error;
    for (;;) {
        Message m = {.op = ScReceive};
        u64 handle = rpc(&m);
        if (!handle)
            fail("service notification read", m.error);
        if (!m.a) {
            if (m.n || m.b || m.c || handle != 1)
                fail("empty service notification", m.n);
            break;
        }
        unsigned i = sc_local_slot(handle);
        if (i >= ScWatchLimit)
            fail("unknown service subscription", handle);
        ScLocalWatch w = sc_pending[i];
        u64 names = 0;
        int catalog = m.a == ScCreated || m.a == ScDeleted;
        if (catalog) {
            if (m.b || !(w.mask & m.a))
                fail("unexpected service name notification", m.a);
            names = sc_notification_names(&m, w.wide);
            if (!names)
                m.b = 8;
        } else if (m.b) {
            if (m.a != ScDeletePending || m.b != 1072 || m.n)
                fail("invalid service notification error", m.b);
        } else {
            u32 state = decode(m.data + 4, 4);
            if (m.n != 36 || state < 1 || state > 7 || m.a != (1u << (state - 1)) ||
                !(m.a & w.mask))
                fail("invalid service notification state", m.a);
        }
        // SERVICE_NOTIFY_2A/W have identical LLP64 layouts. Preserve
        // the header, caller context and alignment padding.
        save(w.buffer + 24, 4, m.b);
        if (!m.b && !catalog)
            memcpy(access_at(w.buffer + 28, 36, W), m.data, 36);
        save(w.buffer + 64, 4, m.a);
        save(w.buffer + 72, 8, names);
        sc_release_slot(i);
        append_apc(&apcs[w.thread], (UserApc){.target = w.callback, .parameter = w.buffer});
        wake_apc(w.thread);
        if (!m.c)
            break;
    }
    last_error = saved;
}
static u32 sc_request_notice(u64 handle, u32 mask, u64 buffer, int wide) {
    if (!buffer || !mask || load(buffer, 4) != 2)
        return 87;
    u64 callback = load(buffer + 8, 8);
    if (!callback || (arm && (callback & 3)))
        return 87;
    access_at(buffer, 80, W);
    unsigned i = 0;
    for (; i < ScWatchLimit; ++i)
        if (!(sc_waiting & (1u << i)))
            break;
    if (i == ScWatchLimit)
        return 8;
    for (unsigned busy = sc_waiting; busy; busy &= busy - 1)
        if (sc_pending[__builtin_ctz(busy)].buffer == buffer)
            return 87;
    ApcQueue *q = &apcs[running];
    if (!apc_space(q, callback))
        return last_error;
    Message m = {.op = ScWatch, .value = handle, .a = mask};
    if (!rpc(&m))
        return m.error;
    sc_pending[i] = (ScLocalWatch){handle, buffer, callback, running, mask, wide};
    sc_waiting |= 1u << i;
    q->reserved++;
    if (m.a)
        sc_collect_local();
    return 0;
}
