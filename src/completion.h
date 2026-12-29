// Process-private IOCPs. The broker handles only integer tokens, including
// the value to copy back as lpOverlapped. It can never dereference that value.
enum {
    PortSlots = 16,
    PortPackets = 64,
    PortEntrySize = 32,
    PortDeferred = 0x50434f49u,
    PortAbandoned = 735,
    FileSkipPacket = 1,
    FileSkipSignal = 2,
    DiskPositionMask = 3,
    DiskWithContext = 4,
    DiskWithRoutine = 8,
    DiskWaitStatus = 16,
    PipeNative = 32,
    DiskPortWarning = 64
};
#define PORT_WAIT_BASE 0xfffffffff2000000ul
_Static_assert(PortEntrySize *PortPackets <= FileBytes, "port reply fits one message");
typedef struct {
    u64 key, context;
    u32 status, bytes;
    u32 binding, native_slot; // 1+slot only for deferred NT pipe status
} PortEntry;
typedef struct IoPort {
    unsigned owner, refs, limit, head, count, reserved;
    PortEntry queue[PortPackets];
    u8 origin[PortPackets]; // 1+owner-local wait packet slot, zero for I/O
} IoPort;
typedef struct {
    u64 handle, order;
    IoPort *port;
    unsigned capacity, count, error;
    PortEntry entries[PortPackets];
} PortWait;
static IoPort ports[Clients][PortSlots];
static IoPort *port_users[Clients][ThreadLimit];
static PortWait port_waits[Clients][ThreadLimit];
static u64 port_order;
static u32 binding_serial;
static void drop_packet(unsigned owner, const PortEntry *entry) {
    if (entry->native_slot)
        pipe_store->held[owner] &= ~(1u << (entry->native_slot - 1));
}

static void release_port(IoPort *p) {
    if (--p->refs)
        return;
    for (unsigned i = 0; i < ThreadLimit; i++)
        if (port_users[p->owner][i] == p)
            port_users[p->owner][i] = 0;
    for (unsigned i = 0; i < p->count; i++)
        drop_packet(p->owner, &p->queue[(p->head + i) % PortPackets]);
    p->count = p->head = 0;
}
static void port_retire(unsigned owner, unsigned slot) {
    port_users[owner][slot] = 0;
    PortWait *w = &port_waits[owner][slot];
    if (w->handle)
        for (unsigned i = 0; i < w->count; i++)
            drop_packet(owner, &w->entries[i]);
    w->handle = 0;
}
static u32 create_port(unsigned owner, Message *m, u64 existing) {
    FileCursor *cursor = 0;
    if (m->port_file) {
        if (net_number(m->port_file))
            cursor = net_cursor(owner, m->port_file);
        else {
            Handle *file = lookup(owner, m->port_file);
            if (file && (file->file || file->pipe))
                cursor = file->cursor;
        }
        if (!cursor)
            return 6;
        if (binding_serial == ~0u)
            return 8;
        if (!cursor->overlapped || cursor->port)
            return 87;
        // A cursor can have aliases in another worker through inheritance.
        // A port and the completion values it carries are process private.
        for (unsigned p = 0; p < Clients; p++)
            for (unsigned j = 0; j < opens[p]; j++)
                if (handles[p][j].cursor == cursor &&
                    (p != owner || (handles[p][j].flags & Inheritable)))
                    return 50;
    } else if (existing)
        return 87;
    IoPort *p = 0;
    if (existing) {
        Handle *h = lookup(owner, existing);
        if (!h || !h->port)
            return 6;
        p = h->port;
        m->value = existing;
    } else {
        unsigned index = free_slot(owner, OpenCount);
        if (index == OpenCount)
            return 4;
        for (unsigned j = 0; j < PortSlots; j++)
            if (!ports[owner][j].refs) {
                p = &ports[owner][j];
                break;
            }
        if (!p)
            return 8;
        p->owner = owner;
        p->refs = 1;
        // One virtual CPU per worker, independent of the node topology.
        p->limit = m->c ? m->c : 1;
        handles[owner][index] = (Handle){.port = p};
        m->value = issue_handle(owner, index);
    }
    if (cursor) {
        cursor->port = p;
        cursor->port_id = ++binding_serial;
        cursor->port_key = ((u64)m->b << 32) | m->a;
        p->refs++;
    }
    return 0;
}
static void push_packet(IoPort *p, PortEntry e) {
    unsigned tail = (p->head + p->count) % PortPackets;
    p->origin[tail] = 0;
    p->queue[tail] = e;
    p->count++;
}
static void picked_wait_packet(IoPort *p, unsigned slot);
static unsigned take_packets(IoPort *p, PortEntry *out, unsigned capacity) {
    unsigned n = p->count < capacity ? p->count : capacity;
    for (unsigned i = 0; i < n; i++) {
        out[i] = p->queue[p->head];
        if (p->origin[p->head])
            picked_wait_packet(p, p->origin[p->head] - 1);
        p->head = (p->head + 1) % PortPackets;
    }
    p->count -= n;
    return n;
}
static void port_reply(unsigned owner, Message *m, const PortEntry *entries, unsigned count) {
    for (unsigned i = 0; i < count; i++) {
        u8 *line = m->data + i * PortEntrySize;
        encode(line, 8, entries[i].key);
        encode(line + 8, 8, entries[i].context);
        encode(line + 16, 8, entries[i].status);
        encode(line + 24, 4, entries[i].bytes);
        // Internal wire flag. Never publish it as OVERLAPPED_ENTRY padding.
        encode(line + 28, 4, entries[i].binding ? 1 + entries[i].native_slot : 0);
        drop_packet(owner, &entries[i]);
        if (entries[i].binding) {
            if (loopback)
                for (unsigned j = 0; j < NetSlots; ++j) {
                    NetEndpoint *e = loopback->endpoints + j;
                    if (e->id && e->owner == owner && e->io.port_id == entries[i].binding) {
                        e->io.completed = !(e->io.modes & FileSkipSignal);
                        break;
                    }
                }
            // The original file may have closed while this packet waited.
            // Never signal a new file reusing the same slot or handle.
            for (unsigned j = 0; j < opens[owner]; j++) {
                FileCursor *c = handles[owner][j].cursor;
                if (c && c->port_id == entries[i].binding) {
                    c->completed = !(c->modes & FileSkipSignal);
                    break;
                }
            }
        }
    }
    m->n = count * PortEntrySize;
    m->value = 1;
}
static int port_available(IoPort *p, unsigned active, unsigned slot) {
    unsigned busy = 0;
    for (unsigned i = 0; i < ThreadLimit; i++)
        if (i != slot && (active & (1u << i)) && port_users[p->owner][i] == p)
            busy++;
    return p->count && busy < p->limit;
}
// Assign packets in FIFO order to the most recent eligible waiter. The
// reservation lasts through a scheduler switch until the API gate retries.
static void assign_packets(unsigned owner, unsigned active) {
    PortWait *all = port_waits[owner];
    for (unsigned i = 0; i < ThreadLimit; i++) {
        PortWait *w = &all[i];
        if (!w->handle)
            continue;
        if (w->count)
            active |= 1u << i;
        else if (!w->error && !lookup(owner, w->handle))
            w->error = PortAbandoned;
    }
    for (;;) {
        unsigned next = ThreadLimit;
        for (unsigned i = 0; i < ThreadLimit; i++) {
            PortWait *w = &all[i];
            if (w->handle && !w->error && !w->count && port_available(w->port, active, i) &&
                (next == ThreadLimit || w->order > all[next].order))
                next = i;
        }
        if (next == ThreadLimit)
            return;
        PortWait *w = &all[next];
        w->count = take_packets(w->port, w->entries, w->capacity);
        active |= 1u << next;
    }
}
static int port_resume(unsigned owner, unsigned slot, int expired) {
    PortWait *w = &port_waits[owner][slot];
    if (!w->handle)
        return -1;
    if (!w->count && !w->error && expired)
        w->error = WaitTimedOut;
    return !!(w->count || w->error);
}
static u32 read_port(unsigned owner, Message *m, u64 handle, unsigned bytes) {
    unsigned slot = m->a, flags = m->c;
    m->c = 0;
    if (slot >= ThreadLimit || !bytes || bytes % PortEntrySize ||
        bytes > PortPackets * PortEntrySize || flags & ~(RetainSet | InterruptSet) ||
        (m->b >> ThreadLimit))
        return 87;
    unsigned capacity = bytes / PortEntrySize;
    PortWait *w = &port_waits[owner][slot];
    if (w->handle) {
        if (w->handle != handle || w->capacity != capacity || (!w->error && !w->count))
            return 87;
        w->handle = 0;
        if (w->error)
            return w->error;
        port_reply(owner, m, w->entries, w->count);
        return 0;
    }
    Handle *h = lookup(owner, handle);
    if (!h || !h->port)
        return 6;
    IoPort *p = h->port;
    port_users[owner][slot] = p;
    if (port_available(p, m->b, slot)) {
        unsigned count = take_packets(p, w->entries, capacity);
        port_reply(owner, m, w->entries, count);
        return 0;
    }
    if (flags & InterruptSet)
        return WaitIoCompletion;
    if (!(flags & RetainSet))
        return WaitTimedOut;
    w->handle = handle;
    w->order = ++port_order;
    w->port = p;
    w->capacity = capacity;
    w->error = w->count = 0;
    m->c = PortDeferred;
    return 0;
}
static u32 port_request(unsigned owner, Message *m) {
    u64 handle = m->value;
    unsigned n = m->n;
    m->n = m->value = 0;
    if (m->op == CreatePort)
        return n ? 87 : create_port(owner, m, handle);
    if (m->op == ReadPort)
        return read_port(owner, m, handle, n);
    if (m->op == InterruptPort) {
        if (m->a >= ThreadLimit || n || handle)
            return 87;
        PortWait *w = &port_waits[owner][m->a];
        if (!w->handle || w->count || w->error)
            return 87;
        w->error = WaitIoCompletion;
        m->value = 1;
        return 0;
    }
    Handle *h = lookup(owner, handle);
    if (m->op == PostPort) {
        if (n != 16)
            return 87;
        if (!h || !h->port)
            return 6;
        if (h->port->count + h->port->reserved == PortPackets)
            return 8;
        push_packet(h->port,
                    (PortEntry){decode(m->data, 8), decode(m->data + 8, 8), 0, m->a, 0, 0});
    } else if (m->op == SetPortModes) {
        if (n || m->a & ~(FileSkipPacket | FileSkipSignal))
            return 87;
        FileCursor *cursor = h ? h->cursor : net_cursor(owner, handle);
        if (!cursor)
            return 6;
        if (!cursor->overlapped)
            return 87;
        cursor->modes |= m->a;
    } else
        return 87;
    m->value = 1;
    return 0;
}
