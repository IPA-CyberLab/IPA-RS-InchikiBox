// A local in-memory stream represents the connected pair. There is no
// host listener, kernel port or external packet route.
static int net_readable(const NetEndpoint *e) {
    if (e->backlog || !e->stream)
        return e->count || (e->stopped & 1);
    return e->used || e->reset || (e->stopped & 1) || !e->peer || (e->peer->stopped & 2);
}
static int net_writable(const NetEndpoint *e) {
    return !e->stream || e->reset || (e->stopped & 2) || !e->peer || (e->peer->stopped & 1) ||
           e->peer->used < e->peer->capacity;
}
static u32 net_defer(NetEndpoint *e, Message *m) {
    if (e->nonblocking)
        return NetWouldBlock;
    if (m->c >= ThreadLimit)
        return NetInvalid;
    loopback->waiting[e->owner][m->c] = (NetWait){e->id, m->op};
    m->c = ~0u;
    return 0;
}
static int net_ready(unsigned owner, unsigned thread) {
    NetWait *w = &loopback->waiting[owner][thread];
    if (!w->id)
        return -1;
    NetEndpoint *e = net_lookup(owner, w->id);
    if (e && !e->nonblocking && !(w->op == NetSend ? net_writable(e) : net_readable(e)))
        return 0;
    *w = (NetWait){0};
    return 1;
}
static NetEndpoint *net_alloc(unsigned owner, int stream, unsigned family) {
    unsigned v6 = family == NetInet6;
    u32 base = v6 ? NetV6Base : NetBase;
    u32 limit = v6 ? NetLimit : NetV6Base;
    if (loopback->next[v6] < (limit - base) / 4)
        for (unsigned i = 0; i < NetSlots; i++) {
            NetEndpoint *e = loopback->endpoints + i;
            if (!e->id) {
                e->capacity = FileBytes;
                e->owner = owner;
                e->stream = stream;
                e->id = base + 4 * loopback->next[v6]++;
                return e;
            }
        }
    return 0;
}
static u32 net_open(unsigned owner, Message *m) {
    if (m->view > 1)
        return NetInvalid;
    if (m->a != NetInet && m->a != NetInet6)
        return NetFamily;
    if (m->b != 1 && m->b != 2)
        return NetUnsupported;
    if (m->c && m->c != (m->b == 1 ? 6 : 17))
        return NetProtocol;
    NetEndpoint *e = net_alloc(owner, m->b == 1, m->a);
    if (!e)
        return NetNoBuffers;
    e->io.overlapped = m->view;
    m->value = e->id;
    return 0;
}
static u32 net_listen(NetEndpoint *e, Message *m) {
    if (!e->stream)
        return NetUnsupported;
    if (!e->port || e->connected)
        return NetInvalid;
    if (!e->backlog)
        e->backlog = m->a > NetPackets ? NetPackets : m->a ? m->a : 1;
    return 0;
}
static u32 stream_connect(NetEndpoint *e, u32 port) {
    if (e->connected)
        return NetConnected;
    if (e->backlog)
        return NetInvalid;
    NetEndpoint *parent = net_bound(port, e);
    if (!parent || !parent->backlog || parent->count == parent->backlog)
        return NetRefused;
    NetEndpoint *peer = net_alloc(parent->owner, 1, net_family(parent->id));
    if (!peer)
        return NetNoBuffers;
    if (!e->port)
        net_autobind(e);
    peer->hidden = peer->child = 1;
    peer->nonblocking = parent->nonblocking;
    peer->capacity = parent->capacity;
    peer->exclusive = parent->exclusive;
    peer->io.overlapped = parent->io.overlapped;
    peer->port = parent->port;
    peer->remote = e->port;
    peer->peer = e;
    e->remote = port;
    e->peer = peer;
    e->connected = peer->connected = 1;
    parent->queue[parent->count++] = peer;
    return 0;
}
static u32 net_accept(NetEndpoint *e, Message *m) {
    if (!e->stream)
        return NetUnsupported;
    if (!e->backlog)
        return NetInvalid;
    if (!e->count)
        return net_defer(e, m);
    NetEndpoint *peer = e->queue[0];
    e->count--;
    memmove(e->queue, e->queue + 1, e->count * sizeof e->queue[0]);
    peer->hidden = 0;
    if (e->signal)
        net_subscribe(peer, e->signal, e->enabled);
    m->value = peer->id;
    m->b = peer->remote;
    m->view = NetLocalAddress;
    return 0;
}
static u32 net_shutdown(NetEndpoint *e, Message *m) {
    if (!e->remote)
        return NetNotConnected;
    if (m->a > 2)
        return NetInvalid;
    e->stopped |= m->a + 1;
    if (e->stream && (e->stopped & 1) && e->used && e->peer)
        e->peer->reset = 1;
    return 0;
}
static u32 stream_send(NetEndpoint *e, Message *m, u32 n) {
    if (m->a || m->view || m->b)
        return NetUnsupported;
    if (!e->connected)
        return NetNotConnected;
    NetEndpoint *peer = e->peer;
    if (!peer || e->reset || (peer->stopped & 1))
        return NetReset;
    if (n && peer->used == peer->capacity)
        return net_defer(e, m);
    if (n > peer->capacity - peer->used)
        n = peer->capacity - peer->used;
    memcpy(peer->bytes + peer->used, m->data, n);
    peer->used += n;
    if (n)
        net_count(n, 1);
    m->value = n;
    return 0;
}
static u32 stream_receive(NetEndpoint *e, Message *m, u32 n) {
    if (m->a & ~2u)
        return NetUnsupported;
    if (!e->connected)
        return NetNotConnected;
    if (e->reset)
        return NetReset;
    if (n && !net_readable(e))
        return net_defer(e, m);
    if (n > e->used)
        n = e->used;
    m->b = e->remote;
    m->view = NetLocalAddress;
    memcpy(m->data, e->bytes, n);
    if (!(m->a & 2)) {
        e->used -= n;
        memmove(e->bytes, e->bytes + n, e->used);
    }
    m->value = m->n = n;
    return 0;
}
