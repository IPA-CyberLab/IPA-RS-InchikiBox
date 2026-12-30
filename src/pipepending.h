// Submission and completion are separate broker transactions. A worker
// selects a slot in its own channel, never a peer or a host address. The
// broker retains write bytes, endpoint identity and a reference to the event.
static u32 pipe_status(u32 e) {
    switch (e) {
    case 0:
        return 0;
    case 167:
        return 0xc000009au; // No range slot available when a queued lock became eligible.
    case 109:
        return 0xc000014bu;
    case 232:
        return 0xc00000b1u;
    case 233:
        return 0xc00000b0u;
    case NetReset:
        return 0xc000020du;
    case NetShutdownError:
        return 0xc000013bu;
    case NetTooBig:
    case 234:
        return 0x80000005u;
    case 535:
        return 0xc00000b2u;
    case 536:
        return 0xc00000b3u;
    case WatchClosed:
        return 0x10b; // STATUS_NOTIFY_CLEANUP
    case DeletePending:
        return 0xc0000056u;
    case WatchRescan:
        return 0x10c; // STATUS_NOTIFY_ENUM_DIR
    case 995:
        return 0xc0000120u;
    default:
        return 0xc000000du;
    }
}
static void publish_pipe(PendingPipe *r, u32 err, int pending) {
    Message *op = &r->wait.operation;
    FileCursor *end = r->endpoint;
    if (err && err != 234 && err != NetTooBig)
        op->n = 0;
    r->status = pipe_status(err);
    r->queued_status = 0;
    // A successful inline lock with no completion target leaves the
    // previous file signal intact. A queued waiter still needs a wakeup.
    if (op->op != QueueRangeLock || pending || err || r->event || r->destination)
        end->completed = (!r->event || op->op == QueueRangeLock) && !(end->modes & FileSkipSignal);
    if (r->event) {
        signal_wait_target(r->event);
        r->event->refs--;
        r->event = 0;
    }
    IoPort *port = r->destination;
    if (port) {
        port->reserved--;
        if (pending || err || !(end->modes & FileSkipPacket)) {
            u32 binding = 0, native_slot = 0;
            if (!pending && err == 234)
                r->queued_status = DiskPortWarning;
            if (pending && !op->completion_event) {
                end->completed = 0;
                r->queued_status = DiskWaitStatus;
                binding = end->port_id;
                native_slot = r->native_slot;
                if (native_slot)
                    pipe_store->held[port->owner] |= 1u << (native_slot - 1);
            }
            push_packet(port, (PortEntry){end->port_key, op->io_context, r->status, op->n, binding,
                                          native_slot});
        }
        r->destination = 0;
    }
}
// Slot numbers are reused. Deliver in completion order even if a newer
// operation occupies the lowest free slot. For active slots order means
// admission order. Once ready, the operation keeps its completion order.
static unsigned ordered_request(unsigned owner, unsigned mask, int newest) {
    unsigned best = __builtin_ctz(mask);
    while ((mask &= mask - 1)) {
        unsigned i = __builtin_ctz(mask);
        u64 a = pipe_store->pending[owner][i].order, b = pipe_store->pending[owner][best].order;
        if (newest ? a > b : a < b)
            best = i;
    }
    return best;
}
static unsigned pipe_notice(unsigned owner) {
    if (!pipe_store || !pipe_store->ready[owner])
        return 0;
    return 1u << ordered_request(owner, pipe_store->ready[owner], 0);
}
static void end_request(unsigned owner, unsigned index, u32 err) {
    PendingPipe *r = &pipe_store->pending[owner][index];
    publish_pipe(r, err, 1);
    r->order = ++pipe_store->sequence;
    pipe_store->active[owner] &= ~(1u << index);
    pipe_store->ready[owner] |= 1u << index;
}
static int cancel_selected(unsigned owner, unsigned mask, const FileCursor *end, unsigned thread,
                           int closing) {
    mask &= pipe_store->active[owner];
    int cancelled = 0;
    while (mask) {
        // The two-request CancelIo probe delivered the last issued packet first.
        unsigned i = ordered_request(owner, mask, 1);
        PendingPipe *r = &pipe_store->pending[owner][i];
        mask &= ~(1u << i);
        if ((!end || end == r->endpoint) && (thread == ThreadLimit || thread == r->thread)) {
            end_request(owner, i,
                        closing && r->wait.operation.op == QueueDirectory ? WatchClosed : 995);
            cancelled = 1;
        }
    }
    return cancelled;
}
static void cancel_endpoint(FileCursor *end) {
    for (unsigned p = 0; p < Clients; p++)
        cancel_selected(p, ~0u, end, ThreadLimit, 1);
}
// Each pending file lock belongs to one process and one open. A
// duplicate in another process cannot take over the request on close.
static void cancel_range_waiters(const Handle *closing) {
    for (unsigned p = 0; p < Clients; ++p) {
        unsigned active = pipe_store->active[p];
        while (active) {
            unsigned i = __builtin_ctz(active);
            active &= active - 1;
            PendingPipe *r = &pipe_store->pending[p][i];
            if (r->wait.operation.op == QueueRangeLock && r->endpoint == closing->cursor &&
                !range_alias(p, closing))
                end_request(p, i, 995);
        }
    }
}
static void pending_retire(unsigned owner, unsigned slot) {
    if (pipe_store)
        cancel_selected(owner, ~0u, 0, slot, 0);
}
static u32 cancel_requests(unsigned owner, Message *m) {
    if (m->n || m->a >> RequestLimit || m->b >= ThreadLimit || m->c > 1)
        return 87;
    Handle *h = lookup(owner, m->value);
    FileCursor *end = h && (h->pipe || h->file) ? h->cursor : net_cursor(owner, m->value);
    if (!end && (!h || (!h->pipe && !h->file)))
        return 6;
    int cancelled =
        pipe_store && end && cancel_selected(owner, m->a, end, m->c ? ThreadLimit : m->b, 0);
    if (m->c && !cancelled)
        return 1168;
    m->value = 1;
    return 0;
}
static void pipe_result(Message *m, PendingPipe *r) {
    const Message *op = &r->wait.operation;
    m->a = op->n;
    m->b = r->status;
    m->c = r->queued_status;
    m->value = 1;
    if (op->op == QueueNetRead)
        m->view = op->a;
    m->n = op->op == ReadDisk || op->op == QueueDirectory || op->op == QueueNetRead ? op->n : 0;
    if (m->n)
        memcpy(m->data, op->data, m->n);
}
// The byte stream must preserve the order in which this endpoint wrote it.
// A short tail write cannot consume space needed for a longer earlier one.
// Reads in the opposite direction are independent and may release space.
static int prior_write(unsigned owner, const FileCursor *end, u64 before) {
    unsigned mask = pipe_store->active[owner];
    while (mask) {
        PendingPipe *p = &pipe_store->pending[owner][__builtin_ctz(mask)];
        if (p->endpoint == end && p->wait.operation.op == WriteDisk && p->order < before)
            return 1;
        mask &= mask - 1;
    }
    return 0;
}
// A queued socket operation consumes a normal per-worker request slot.
// Only the packed loopback port is passed to the broker, not a guest
// sockaddr. The event tag shares its wire word with the address field
// used for synchronous operations, so transfer through an independent frame.
enum { NetPortShift = 8, NetPortMask = 0xffffu << NetPortShift };
static u32 net_step(unsigned owner, Message *op) {
    NetEndpoint *e = net_lookup(owner, op->value);
    if (!e)
        return 995;
    int send = op->op == QueueNetWrite;
    u32 target = (op->c & NetPortMask) >> NetPortShift;
    if (e->stopped & (send ? 2 : 1))
        return NetShutdownError;
    if (e->stream && !e->connected)
        return NetNotConnected;
    if (!e->stream && !e->port && !send)
        return NetInvalid;
    if (send && target && e->stream)
        return NetUnsupported;
    if (send ? op->n && !net_writable(e) : !net_readable(e))
        return PipeDeferred;
    Message transfer = {.op = send ? NetSend : NetReceive,
                        .value = e->id,
                        .n = op->n,
                        .b = target,
                        .view = target ? NetLocalAddress : 0,
                        .c = op->c & NetOversize};
    if (send)
        memcpy(transfer.data, op->data, op->n);
    // The readiness check and this transfer are one broker operation.
    // No synchronous socket wait may be installed for a queued request.
    u32 status = net_execute(owner, &transfer);
    if (status && status != NetTooBig)
        return status;
    op->n = send ? (status ? 0 : transfer.value) : transfer.n;
    if (!send) {
        op->a = transfer.b;
        memcpy(op->data, transfer.data, transfer.n);
    }
    return status;
}
// A range request carries two 64-bit integers on submission. There
// is no data transfer on completion, even when the request had to wait.
static u32 range_step(unsigned owner, Handle *h, Message *op) {
    u32 status = range_change(owner, h, op);
    if (status == 33 && !(op->a & RangeTry))
        return PipeDeferred;
    op->n = 0;
    return status;
}
static u32 pending_request(unsigned owner, Message *m) {
    if (m->op == CancelRequests)
        return cancel_requests(owner, m);
    if (!pipe_store)
        return 6;
    if (m->op == PollRequests) {
        if (m->n)
            return 87;
        m->value = 1;
        return 0;
    }
    unsigned i = m->a;
    if (i >= RequestLimit)
        return 87;
    PendingPipe *r = &pipe_store->pending[owner][i];
    unsigned bit = 1u << i;
    if (m->op == CollectRequest) {
        if (m->n || pipe_notice(owner) != bit)
            return 87;
        pipe_store->ready[owner] &= ~bit;
        pipe_result(m, r);
        return 0;
    }
    if ((pipe_store->ready[owner] | pipe_store->active[owner] | pipe_store->held[owner]) & bit)
        return 87;
    int network = net_queued(m->op);
    u32 address = m->op == QueueNetWrite ? m->c & (NetPortMask | NetOversize) : 0;
    if (network && ((m->c & ~(address | DiskWithContext)) ||
                    (!(m->c & DiskWithContext) && !m->completion_event)))
        return NetInvalid;
    int native = !!(m->c & PipeNative);
    int directory = m->op == QueueDirectory;
    int range = m->op == QueueRangeLock;
    u32 watch = directory ? m->c >> WatchShift : 0;
    int blocking = directory && (m->c & WatchBlocking);
    u32 mode = (m->c & ~(PipeNative | address)) & ~(watch << WatchShift);
    if (range) {
        if (m->n != 16 || (!native && (mode & DiskWithRoutine)))
            return 87;
        mode &= ~(RangeTry | RangeExclusive);
    }
    if (blocking) {
        if (mode != WatchBlocking || m->completion_event)
            return 87;
        mode = 0;
    }
    if (m->n > FileBytes || (m->op == QueuePipeConnect && (m->n || native)) ||
        m->b >= ThreadLimit || (terminated[owner] & (1u << m->b)) ||
        (mode && mode != DiskWithRoutine && mode != DiskWithContext) ||
        (mode == DiskWithRoutine &&
         ((!native && m->completion_event) || m->op == QueuePipeConnect)))
        return 87;
    Handle *h = lookup(owner, m->value);
    FileCursor *end;
    if (network) {
        end = net_cursor(owner, m->value);
        if (!end)
            return NetNotSocket;
        if (!end->overlapped)
            return NetUnsupported;
    } else {
        if (!h || ((directory || range) ? !h->file : !h->pipe))
            return 6;
        if (directory && native)
            return 50;
        if (h->pipe == &pipe_store->tombstone)
            return 233;
        if (!h->cursor || (!range && !!h->cursor->overlapped == !!blocking))
            return 50;
        end = h->cursor;
    }
    if (end->port && (end->port->owner != owner || mode == DiskWithRoutine))
        return 87;
    IoPort *port = mode == DiskWithContext ? end->port : 0;
    if (port && port->count + port->reserved >= PortPackets)
        return 8;
    SyncObject *event = 0;
    if (m->completion_event) {
        Handle *e = lookup(owner, m->completion_event);
        if (!e || !e->sync || e->sync->kind != OpenEvent)
            return 6;
        if (!(e->rights & CanChange))
            return 5;
        event = e->sync;
    }
    Message *op = &r->wait.operation;
    *op = (Message){.op = network || range          ? m->op
                          : directory               ? QueueDirectory
                          : m->op == QueuePipeRead  ? ReadDisk
                          : m->op == QueuePipeWrite ? WriteDisk
                                                    : ListenPipe,
                    .value = m->value,
                    .n = m->n,
                    .completion_event = m->completion_event,
                    .io_context = port ? m->io_context : 0};
    op->c = address;
    if (op->op == WriteDisk || op->op == QueueNetWrite)
        memcpy(op->data, m->data, m->n);
    u32 status;
    if (range) {
        memcpy(op->data, m->data, 16);
        op->a = m->c & (RangeTry | RangeExclusive);
        status = range_step(owner, h, op);
        if (status == PipeDeferred)
            m->c = end->overlapped ? 0 : WatchBlocking;
        else if (status == 33) {
            // A try-lock conflict completes inline. Signal both wait targets
            // without allocating a pending request or retaining the event.
            end->completed = !(end->modes & FileSkipSignal);
            if (event)
                signal_wait_target(event);
            if (port && !(end->modes & FileSkipPacket))
                push_packet(port, (PortEntry){.key = end->port_key,
                                              .context = op->io_context,
                                              .status = 0xc0000055u});
        }
    } else if (network)
        status = net_step(owner, op);
    else if (directory) {
        status = watch_begin(h, m->n, watch, 0);
        if (status)
            return status;
        // Even a buffered change goes through ordered completion. The
        // worker publishes the status block before waking event waiters.
        status = PipeDeferred;
    } else {
        r->wait.serial = h->pipe->serial;
        u32 ms = 0;
        status = op->op == WriteDisk && prior_write(owner, end, ~0ul)
                     ? PipeDeferred
                     : pipe_step(owner, op, &ms, 0);
    }
    int truncated = op->op == QueueNetRead && status == NetTooBig;
    if (status && status != PipeDeferred && !truncated)
        return status;
    r->endpoint = end;
    r->event = event;
    r->thread = m->b;
    r->native_slot = native || network ? i + 1 : 0;
    r->destination = port;
    r->order = ++pipe_store->sequence;
    if (port)
        port->reserved++;
    if (event) {
        event->signaled = 0;
        event->refs++;
    }
    if (status == PipeDeferred) {
        pipe_store->active[owner] |= bit;
        end->completed = 0;
        return 997;
    }
    publish_pipe(r, truncated ? NetTooBig : op->value ? 0 : op->error, 0);
    pipe_result(m, r);
    return 0;
}
// Resolve the endpoint via a surviving alias. A recycled handle cannot
// redirect a request to a new connection, even at the same numeric index.
static u32 retry_request(unsigned owner, PendingPipe *r) {
    Message *op = &r->wait.operation;
    if (net_queued(op->op))
        return net_step(owner, op);
    if (op->op == QueueDirectory)
        return watch_collect(r->endpoint, op);
    if (op->op == WriteDisk && prior_write(owner, r->endpoint, r->order))
        return PipeDeferred;
    for (unsigned i = 0; i < opens[owner]; i++) {
        Handle *h = &handles[owner][i];
        if (op->op == QueueRangeLock && h->file && h->cursor == r->endpoint)
            return range_step(owner, h, op);
        if (h->pipe && h->cursor == r->endpoint) {
            op->value = handle_number(owner, i);
            u32 ms;
            u32 status = pipe_step(owner, op, &ms, &r->wait);
            return status ? status : op->value ? 0 : op->error;
        }
    }
    return 995;
}
static void advance_requests(void) {
    if (!pipe_store)
        return;
    unsigned any = 0;
    for (unsigned p = 0; p < Clients; ++p)
        any |= pipe_store->active[p];
    if (!any)
        return;
    // A completed write can satisfy an earlier read. Stop after one pass
    // without progress. At most Clients*RequestLimit requests can finish.
    unsigned progressed;
    do {
        progressed = 0;
        u64 after = 0;
        for (;;) {
            unsigned owner = Clients, index = 0;
            u64 earliest = ~0ul;
            for (unsigned p = 0; p < Clients; p++) {
                unsigned active = pipe_store->active[p];
                for (unsigned i = 0; active; i++, active >>= 1) {
                    if (!(active & 1))
                        continue;
                    u64 order = pipe_store->pending[p][i].order;
                    if (order > after && order < earliest) {
                        earliest = order;
                        owner = p;
                        index = i;
                    }
                }
            }
            if (owner == Clients)
                break;
            after = earliest;
            u32 status = retry_request(owner, &pipe_store->pending[owner][index]);
            if (status != PipeDeferred) {
                end_request(owner, index, status);
                progressed = 1;
            }
        }
    } while (progressed);
}
