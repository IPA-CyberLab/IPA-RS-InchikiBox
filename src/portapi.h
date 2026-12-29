// Gate arguments stay live while the worker's scheduler parks a waiting
// thread. Only the issuing thread writes the returned entry to guest memory.
static u64 native_deadline(u64 ticks);
static u64 port_api(unsigned id, const u64 *a) {
    Message m = {.value = a[0]};
    if (id == ApiCreateIoCompletionPort) {
        if (a[0] != ~0ul && !object_number(a[0]) && !net_number(a[0]))
            return error(6);
        m.op = CreatePort;
        m.value = a[1];
        m.port_file = a[0] == ~0ul ? 0 : a[0];
        m.a = a[2];
        m.b = a[2] >> 32;
        m.c = a[3];
        return rpc(&m);
    }
    if (id == ApiPostQueuedCompletionStatus) {
        m.op = PostPort;
        m.n = 16;
        m.a = a[1];
        encode(m.data, 8, a[2]);
        encode(m.data + 8, 8, a[3]);
        return rpc(&m);
    }
    if (id == ApiSetFileCompletionNotificationModes) {
        m.op = SetPortModes;
        m.a = (u8)a[1];
        return rpc(&m);
    }
    int nt = id == ApiNtRemoveIoCompletion;
    int batch = id == ApiGetQueuedCompletionStatusEx;
    int alertable = batch && (u32)a[5];
    unsigned capacity = batch ? (u32)a[2] : 1;
    if (!a[1] || !a[2] || !a[3] || !capacity)
        return nt ? NtFault : error(87);
    if (capacity > PortPackets)
        capacity = PortPackets;
    u64 deadline = 0;
    if (nt) {
        access_at(a[1], 8, W);
        access_at(a[2], 8, W);
        access_at(a[3], 16, W);
        // A retry only picks up a retained result. The original timeout
        // belonged to the caller and may no longer be mapped.
        if (!threads[running].native_port_pending)
            deadline = a[4] ? native_deadline(load(a[4], 8)) : ~0ul;
    } else if (batch) {
        access_at(a[1], capacity * PortEntrySize, W);
        access_at(a[3], 4, W);
    } else {
        access_at(a[1], 4, W);
        access_at(a[2], 8, W);
        access_at(a[3], 8, W);
    }
    m.op = ReadPort;
    m.n = capacity * PortEntrySize;
    m.a = running;
    for (unsigned i = 0; i < thread_count; i++)
        if (threads[i].state == Runnable && !threads[i].suspensions)
            m.b |= 1u << i;
    int retain = nt ? !!deadline : !!(u32)a[4];
    m.c = has_apc(alertable) ? InterruptSet : retain ? RetainSet : 0;
    threads[running].native_port_pending = 0;
    if (!rpc(&m)) {
        if (m.c == PortDeferred) {
            if (nesting || in_callback)
                fail("blocking port wait inside notification", id);
            threads[running].alertable = alertable;
            if (nt) {
                threads[running].native_port_pending = 1;
                return block_deadline(PORT_WAIT_BASE + running, 0, deadline, 1);
            }
            return block_until(PORT_WAIT_BASE + running, 0, a[4]);
        }
        if (nt) {
            if (m.error == WaitTimedOut)
                return WaitTimedOut;
            if (m.error == PortAbandoned)
                return 0x80; // STATUS_ABANDONED_WAIT_0
            return native_error(m.error);
        }
        if (!batch || m.error == WaitIoCompletion || m.error == WaitTimedOut)
            save(a[3], batch ? 4 : 8, 0);
        if (m.error == WaitIoCompletion)
            alert_apc();
        return 0;
    }
    if (!m.n || m.n % PortEntrySize || m.n > capacity * PortEntrySize)
        fail("invalid completion count", m.n);
    // The RPC itself can have returned the first notice of a pipe read.
    // Publish bytes before the status, including in this immediate path.
    if (io_notices)
        collect_pending(0);
    for (unsigned off = 0; off < m.n; off += PortEntrySize) {
        const u8 *entry = m.data + off;
        unsigned source = decode(entry + 28, 4);
        if (!source)
            continue; // user-posted contexts are always opaque
        u64 token = decode(entry + 8, 8);
        u64 block = token;
        int native = 0;
        if (source > 1) {
            unsigned slot = source - 2;
            if (slot >= RequestLimit)
                fail("invalid NT completion slot", slot);
            const AsyncRequest *r = &async_requests[slot];
            if ((!r->native && !net_queued(r->op)) || r->routine || r->context != token ||
                (pending_io & (1u << slot)))
                fail("unexpected NT pipe packet", slot);
            native = r->native;
            block = r->block;
        }
        access_at(block, 16, W);
        save(block + 8, 8, decode(entry + 24, 4));
        save(block, native ? 4 : 8, decode(entry + 16, 4));
    }
    if (nt) {
        // A failed I/O operation is still a successfully removed packet.
        save(a[1], 8, decode(m.data, 8));
        save(a[2], 8, decode(m.data + 8, 8));
        save(a[3], 4, decode(m.data + 16, 4));
        save(a[3] + 8, 8, decode(m.data + 24, 4));
        return 0;
    }
    if (batch) {
        for (unsigned off = 0; off < m.n; off += PortEntrySize)
            memcpy(access_at(a[1] + off, 28, W), m.data + off, 28);
        save(a[3], 4, m.n / PortEntrySize);
    } else {
        save(a[1], 4, decode(m.data + 24, 4));
        save(a[2], 8, decode(m.data, 8));
        save(a[3], 8, decode(m.data + 8, 8));
        u32 status = decode(m.data + 16, 4);
        if (status >> 31)
            return error(dos_status(status));
    }
    return 1;
}
