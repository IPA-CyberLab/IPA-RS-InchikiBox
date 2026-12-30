// Retain guest virtual addresses only. For an asynchronous call never
// retain the issuer's optional byte-count argument. A blocking directory
// read instead retains that address until its own thread can return.
typedef struct {
    u64 block, buffer, routine, context;
    u32 length, thread, op;
    int native, blocking;
} AsyncRequest;
static AsyncRequest async_requests[RequestLimit];
typedef struct {
    u64 start, length;
    unsigned flags;
} LockRange;
static void publish_async(const AsyncRequest *r, Message *m) {
    if (m->a > r->length ||
        m->n != (r->op == QueuePipeRead || r->op == QueueDirectory ? m->a : 0) ||
        (m->c && m->c != DiskWaitStatus && m->c != DiskPortWarning))
        fail("bad async reply", m->a);
    if (m->n)
        copy_buffer(r->buffer, m->data, m->n, W);
    if (!r->block && r->op == QueueDirectory) {
        GuestThread *t = &threads[r->thread];
        if (t->state != Blocked || t->waiting_on != WATCH_WAIT)
            fail("lost directory waiter", r->thread);
        save(r->context, 4, m->a);
        int ok = !(m->b >> 31);
        if (!ok)
            save(TEB_AT(r->thread) + 0x68, 4, dos_status(m->b));
        resume_wait(t, ok);
        return;
    }
    // As with file I/O the packet can own the final status until dequeue.
    if (m->c != DiskWaitStatus) {
        save(r->block + 8, 8, m->a);
        save(r->block, r->native ? 4 : 8, m->b);
    }
    if (r->blocking && threads[r->thread].state != Terminated) {
        GuestThread *t = &threads[r->thread];
        if (t->state != Blocked || t->waiting_on != WATCH_WAIT || r->op != QueueRangeLock)
            fail("lost synchronous file lock waiter", r->thread);
        if (!r->native && m->b)
            save(TEB_AT(r->thread) + 0x68, 4, dos_status(m->b));
        resume_wait(t, r->native ? m->b : !m->b);
    }
    if (r->routine && threads[r->thread].state != Terminated) {
        ApcQueue *q = &apcs[r->thread];
        if (r->native)
            append_apc(q, (UserApc){r->routine, r->context, r->block, 0});
        else {
            // A warning such as STATUS_BUFFER_OVERFLOW remains visible in
            // the status block but the completion routine gets ERROR_SUCCESS.
            u32 err = m->b >> 30 == 3 ? dos_status(m->b) : 0;
            append_apc(q, (UserApc){r->routine, err, m->a, r->block});
        }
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
            fail("unexpected I/O completion", index);
        io_notices &= ~bit;
        Message m = {.op = CollectRequest, .a = index};
        if (!rpc(&m))
            fail("async collect", index);
        pending_io &= ~bit;
        const AsyncRequest *r = &async_requests[index];
        if (r->routine)
            apcs[r->thread].reserved--;
        if (net_queued(r->op))
            publish_net(index, &m);
        else
            publish_async(r, &m);
    }
    last_error = saved;
}
// Report admission separately from completion. A partial message read is
// accepted, has a byte count and can still report a warning to its caller.
static u32 issue_async(AsyncRequest r, u64 handle, u64 event, int context, u32 watch, u32 *bytes,
                       u32 *status, const LockRange *range) {
    if (!object_number(handle) || (event && !object_number(event)))
        return 6;
    if (r.length > FileBytes)
        return 50;
    unsigned slot = RequestLimit;
    for (unsigned i = 0; i < RequestLimit; i++) {
        if ((pending_io | port_held) & (1u << i)) {
            if (r.block && async_requests[i].block == r.block)
                return 87;
        } else if (slot == RequestLimit)
            slot = i;
    }
    if (slot == RequestLimit)
        return 8;
    io_buffer(r.buffer, r.length, r.op == QueuePipeWrite ? R : W);
    Message m = {.op = r.op,
                 .value = handle,
                 .n = r.length,
                 .a = slot,
                 .b = running,
                 .c = r.routine ? DiskWithRoutine
                      : context ? DiskWithContext
                                : 0,
                 .completion_event = event,
                 .io_context = r.context};
    if (r.native)
        m.c |= PipeNative;
    if (r.op == QueueDirectory && !r.block)
        m.c |= WatchBlocking;
    m.c |= watch << WatchShift;
    if (range) {
        m.c |= range->flags;
        m.n = 16;
        encode(m.data, 8, range->start);
        encode(m.data + 8, 8, range->length);
    }
    if (r.op == QueuePipeWrite)
        copy_buffer(r.buffer, m.data, r.length, R);
    if (r.block && !r.native && !r.routine && !range)
        save(r.block, 8, OverlapPending);
    if (!rpc(&m)) {
        if (m.error == 997) {
            if (range) {
                r.blocking = m.c == WatchBlocking;
                *status = m.c;
                if (!r.native)
                    save(r.block, 8, OverlapPending);
            }
            pending_io |= 1u << slot;
            async_requests[slot] = r;
            if (r.routine) {
                apcs[running].reserved++;
                if (!r.native)
                    save(r.block, 8, OverlapPending);
            }
        }
        return m.error;
    }
    publish_async(&r, &m);
    *bytes = m.a;
    *status = m.b;
    // With an IOCP the Win32 caller sees ERROR_IO_PENDING even if a
    // short message read has already published the warning and packet.
    // Nothing is retained in pending_io. NT returns the warning directly.
    return !r.native && m.c == DiskPortWarning ? 997 : 0;
}
static int submit_async(u32 op, u64 handle, u64 buf, u32 length, u64 count, u64 ov, u64 fn) {
    u64 tag = fn ? 0 : load(ov + 24, 8);
    u32 saved = last_error, bytes = 0, status = 0;
    AsyncRequest r = {ov, buf, fn, ov, length, running, op, 0, 0};
    u32 err = issue_async(r, handle, tag & ~1ul, !(tag & 1), 0, &bytes, &status, 0);
    if (err) {
        if (!fn || err != 997)
            return error(err);
        last_error = saved;
        return 1;
    }
    if (!fn && status)
        return error(dos_status(status));
    if (count)
        save(count, 4, bytes);
    return 1;
}
static int read_changes(const u64 *a, u32 format) {
    u32 length = a[2], filter = a[4];
    u64 ov = a[6], fn = a[7];
    if (!format || format > 3)
        return error(87);
    if (a[1] & 3)
        return error(998);
    if (ov) {
        access_at(ov, 32, R);
        access_at(ov, 16, W);
        save(ov, 8, OverlapPending);
    } else {
        if (!a[5] || fn)
            return error(87);
        if (nesting || in_callback)
            fail("blocking directory read inside notification", running);
        access_at(a[5], 4, W);
    }
    if (!filter)
        return error(87);
    if (filter & ~WatchMask)
        return error(50);
    if (fn) {
        if (!apc_space(&apcs[running], fn))
            return 0;
        access_at(fn, arm ? 4 : 1, X);
    }
    u64 tag = fn || !ov ? 0 : load(ov + 24, 8);
    u32 saved = last_error, bytes = 0, status = 0;
    AsyncRequest r = {ov, a[1], fn, ov ? ov : a[5], length, running, QueueDirectory, 0, 0};
    u32 options = filter | ((u32)a[3] ? WatchSubtree : 0);
    if (format == 2)
        options |= WatchExtended;
    if (format == 3)
        options |= WatchFull;
    u32 err = issue_async(r, a[0], tag & ~1ul, ov && !(tag & 1), options, &bytes, &status, 0);
    if (err && err != 997)
        return error(err);
    last_error = saved;
    if (!ov)
        return block_until(WATCH_WAIT, 0, 0xffffffffu);
    return 1;
}
static u32 native_pipe(int reading, const u64 *a) {
    // An NT completion context is independent of the IO_STATUS_BLOCK.
    // With no context and no APC no completion packet is requested.
    AsyncRequest r = {
        a[4], a[5], a[2], a[3], a[6], running, reading ? QueuePipeRead : QueuePipeWrite, 1, 0};
    u32 bytes = 0, status = 0;
    u32 err = issue_async(r, a[0], a[1], !!a[3], 0, &bytes, &status, 0);
    switch (err) {
    case 0:
        return status;
    case 997:
        return OverlapPending;
    case 109:
    case 232:
    case 233:
    case 234:
    case 535:
    case 536:
    case 995:
        return pipe_status(err);
    default:
        return native_error(err);
    }
}
static int cancel_async(u64 handle, int extended, u64 ov) {
    unsigned mask = 0;
    for (unsigned i = 0; i < RequestLimit; i++)
        if ((pending_io & (1u << i)) && (!ov || async_requests[i].block == ov))
            mask |= 1u << i;
    Message m = {.op = CancelRequests, .value = handle, .a = mask, .b = running, .c = extended};
    return rpc(&m);
}
