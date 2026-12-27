// An outstanding request holds only guest virtual addresses. An issuer's
// byte-count argument is valid for the duration of the call, never later.
typedef struct {
    u64 overlapped, buffer, routine;
    u32 length, thread, op;
} AsyncRequest;
static AsyncRequest async_requests[RequestLimit];
static u32 pending_io;
static void publish_async(const AsyncRequest *r, Message *m) {
    if (m->a > r->length || m->n != (r->op == QueuePipeRead ? m->a : 0) ||
        (m->c && m->c != DiskWaitStatus))
        fail("bad async reply", m->a);
    if (m->n)
        copy_buffer(r->buffer, m->data, m->n, W);
    // As with file I/O the packet can own the final status until dequeue.
    if (!m->c) {
        save(r->overlapped + 8, 8, m->a);
        save(r->overlapped, 8, m->b);
    }
    if (r->routine && threads[r->thread].state != Terminated) {
        ApcQueue *q = &apcs[r->thread];
        append_apc(q, (UserApc){r->routine, dos_status(m->b), m->a, r->overlapped});
        wake_apc(r->thread);
    }
}
static void collect_pending(int poll) {
    u32 saved = last_error;
    if (poll && pending_io && !io_notices) {
        Message p = {.op = PollRequests};
        if (!rpc(&p))
            fail("async poll", p.error);
    }
    while (io_notices) {
        unsigned index = __builtin_ctz(io_notices);
        unsigned bit = 1u << index;
        if (!(pending_io & bit))
            fail("unexpected pipe completion", index);
        io_notices &= ~bit;
        Message m = {.op = CollectRequest, .a = index};
        if (!rpc(&m))
            fail("async collect", index);
        pending_io &= ~bit;
        const AsyncRequest *r = &async_requests[index];
        if (r->routine)
            apcs[r->thread].reserved--;
        publish_async(r, &m);
    }
    last_error = saved;
}
static int submit_async(u32 op, u64 handle, u64 buf, u32 length, u64 count, u64 ov, u64 fn) {
    u64 tag = fn ? 0 : load(ov + 24, 8);
    u64 event = tag & ~1ul;
    if (!object_number(handle) || (event && !object_number(event)))
        return error(6);
    if (length > FileBytes)
        return error(50);
    unsigned slot = RequestLimit;
    for (unsigned i = 0; i < RequestLimit; i++) {
        if (pending_io & (1u << i)) {
            if (async_requests[i].overlapped == ov)
                return error(87);
        } else if (slot == RequestLimit)
            slot = i;
    }
    if (slot == RequestLimit)
        return error(8);
    io_buffer(buf, length, op == QueuePipeRead ? W : R);
    Message m = {.op = op,
                 .value = handle,
                 .n = length,
                 .a = slot,
                 .b = running,
                 .c = fn          ? DiskWithRoutine
                      : (tag & 1) ? 0
                                  : DiskWithContext,
                 .completion_event = event,
                 .io_context = ov};
    if (op == QueuePipeWrite)
        copy_buffer(buf, m.data, length, R);
    u32 saved = last_error;
    if (!fn)
        save(ov, 8, OverlapPending);
    AsyncRequest r = {ov, buf, fn, length, running, op};
    if (!rpc(&m)) {
        if (m.error != 997)
            return 0;
        pending_io |= 1u << slot;
        async_requests[slot] = r;
        if (!fn)
            return 0;
        save(ov, 8, OverlapPending);
        apcs[running].reserved++;
        last_error = saved;
        return 1;
    }
    publish_async(&r, &m);
    if (count)
        save(count, 4, m.a);
    if (!fn && m.b)
        return error(dos_status(m.b));
    return 1;
}
static int cancel_async(u64 handle, int extended, u64 ov) {
    unsigned mask = 0;
    for (unsigned i = 0; i < RequestLimit; i++)
        if ((pending_io & (1u << i)) && (!ov || async_requests[i].overlapped == ov))
            mask |= 1u << i;
    Message m = {.op = CancelRequests, .value = handle, .a = mask, .b = running, .c = extended};
    return rpc(&m);
}
