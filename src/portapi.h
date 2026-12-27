// Gate arguments stay live while the worker's scheduler parks a waiting
// thread. Only the issuing thread writes the returned entry to guest memory.
static u64 port_api(unsigned id, const u64 *a) {
    Message m = {.value = a[0]};
    if (id == ApiCreateIoCompletionPort) {
        if (a[0] != ~0ul && !object_number(a[0]))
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
    int batch = id == ApiGetQueuedCompletionStatusEx;
    int alertable = batch && (u32)a[5];
    unsigned capacity = batch ? (u32)a[2] : 1;
    if (!a[1] || !a[2] || !a[3] || !capacity)
        return error(87);
    if (capacity > PortPackets)
        capacity = PortPackets;
    if (batch) {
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
        if (threads[i].state == Runnable)
            m.b |= 1u << i;
    m.c = has_apc(alertable) ? InterruptSet : (u32)a[4] ? RetainSet : 0;
    if (!rpc(&m)) {
        if (m.c == PortDeferred) {
            if (nesting || in_callback)
                fail("blocking port wait inside notification", id);
            threads[running].alertable = alertable;
            return block_until(PORT_WAIT_BASE + running, 0, a[4]);
        }
        if (!batch || m.error == WaitIoCompletion || m.error == WaitTimedOut)
            save(a[3], batch ? 4 : 8, 0);
        if (m.error == WaitIoCompletion)
            alert_apc();
        return 0;
    }
    if (!m.n || m.n % PortEntrySize || m.n > capacity * PortEntrySize)
        fail("invalid completion count", m.n);
    for (unsigned off = 0; off < m.n; off += PortEntrySize) {
        const u8 *entry = m.data + off;
        if (decode(entry + 28, 4)) {
            // Only a deferred file transfer marks a status block for
            // publication. A user-posted context is completely opaque.
            u64 ov = decode(entry + 8, 8);
            access_at(ov, 16, W);
            save(ov + 8, 8, decode(entry + 24, 4));
            save(ov, 8, decode(entry + 16, 4));
        }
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
