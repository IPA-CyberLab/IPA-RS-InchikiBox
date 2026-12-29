// AsyncRequest owns a slot common to files, pipes and sockets. Keep the
// vector and optional address destinations local to this worker. Neither
// the WSABUF array nor the optional immediate byte count is retained.
typedef struct {
    NetSpan spans[NetSpanLimit];
    u64 socket, from, length;
    unsigned count;
} NetDestinations;
static NetDestinations net_destinations[RequestLimit];

static void publish_net(unsigned index, const Message *m) {
    const AsyncRequest *r = &async_requests[index];
    int read = r->op == QueueNetRead;
    if (m->a > r->length || m->n != (read ? m->a : 0) || (m->c && m->c != DiskWaitStatus))
        fail("invalid socket completion", index);
    if (read && (!m->b || m->b == 0x80000005u)) {
        NetDestinations *d = net_destinations + index;
        net_scatter(m, d->spans, d->count);
        if (d->from) {
            if (!m->view || m->view > 65535)
                fail("invalid socket peer port", m->view);
            Message source = {.b = m->view, .view = NetLocalAddress};
            net_sockaddr(&source, d->socket, d->from, d->length);
        }
    }
    if (m->c != DiskWaitStatus) {
        save(r->block + 8, 8, m->a);
        save(r->block, 8, m->b);
    }
}
static u64 submit_net(Message *m, const NetSpan *spans, const u64 *a, u64 ov, int from) {
    int send = m->op == NetSend;
    if (m->a)
        return wsa_failure(NetUnsupported);
    if (send && (m->view || m->b)) {
        if (m->view != NetLocalAddress)
            return wsa_failure(NetDenied);
        if (!m->b || m->b > 65535)
            return wsa_failure(NetInvalid);
    }
    access_at(ov, 32, R);
    access_at(ov, 16, W);
    u64 tag = load(ov + 24, 8), event = tag & ~1ul;
    if (event && !object_number(event))
        return wsa_failure(6);
    if (io_notices)
        collect_pending(0);
    unsigned slot = RequestLimit;
    for (unsigned i = 0; i < RequestLimit; i++) {
        if ((pending_io | port_held) & (1u << i)) {
            if (async_requests[i].block == ov)
                return wsa_failure(NetInvalid);
        } else if (slot == RequestLimit)
            slot = i;
    }
    if (slot == RequestLimit)
        return wsa_failure(NetWouldBlock);
    m->op = send ? QueueNetWrite : QueueNetRead;
    m->c = (m->c & NetOversize) | (m->b << NetPortShift) | (tag & 1 ? 0 : DiskWithContext);
    m->a = slot;
    m->b = running;
    m->completion_event = event;
    m->io_context = ov;
    async_requests[slot] =
        (AsyncRequest){.block = ov, .context = ov, .length = m->n, .thread = running, .op = m->op};
    if (!send) {
        NetDestinations *d = net_destinations + slot;
        d->socket = a[0];
        d->from = from ? a[5] : 0;
        d->length = d->from ? a[6] : 0;
        d->count = a[2];
        memcpy(d->spans, spans, d->count * sizeof *spans);
    }
    if (!rpc(m)) {
        if (m->error == 997) {
            save(ov, 8, OverlapPending);
            pending_io |= 1u << slot;
        }
        return wsa_failure(m->error);
    }
    publish_net(slot, m);
    if (m->b)
        return wsa_failure(net_result_error(m->b));
    if (a[3])
        save(a[3], 4, m->a);
    if (!send)
        save(a[4], 4, 0);
    return 0;
}
static u64 socket_result(const u64 *a) {
    if (!a[1] || !a[2] || !a[4])
        return error(NetFault);
    access_at(a[4], 4, W);
    Message check = {.op = NetGetOption, .value = a[0], .a = NetSocketLevel, .b = NetSocketType};
    if (rpc(&check))
        return 0;
    return overlap_result(ApiWSAGetOverlappedResult, a);
}
