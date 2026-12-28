// Virtual interfaces exist only in this session's broker, after fork.
// No guest address or handle is ever passed to Linux socket APIs.
enum {
    NetSlots = 32,
    NetPackets = 8,
    NetLocalAddress = 0x7f000001u,
    NetBase = 0x31000000u,
    NetLimit = 0x32000000u,
    NetInvalid = 10022,
    NetFault = 10014,
    NetDenied = 10013,
    NetWouldBlock = 10035,
    NetNotSocket = 10038,
    NetMissingPeer = 10039,
    NetTooBig = 10040,
    NetProtocol = 10043,
    NetUnsupported = 10045,
    NetFamily = 10047,
    NetAddressInUse = 10048,
    NetNoBuffers = 10055,
    NetNotConnected = 10057,
    NetUninitialized = 10093,
    NetReadSize = 0x4004667fu,
    NetNonblock = 0x8004667eu
};
#define NET_WAIT_BASE 0xfffffffff5000000ul
typedef struct {
    u16 source, length;
} NetPacket;
typedef struct {
    u32 id, owner, nonblocking;
    u16 port, remote;
    u32 local;
    unsigned count, used;
    NetPacket packet[NetPackets];
    u8 bytes[FileBytes];
} NetEndpoint;
typedef struct {
    NetEndpoint endpoints[NetSlots];
    u32 next, ephemeral;
    u64 waiting[Clients][ThreadLimit];
} NetStore;
static NetStore *loopback;
static NetEndpoint *net_lookup(unsigned owner, u64 id) {
    if (!id)
        return 0;
    for (unsigned i = 0; i < NetSlots; i++) {
        NetEndpoint *e = loopback->endpoints + i;
        if (e->id == id && e->owner == owner)
            return e;
    }
    return 0;
}
static NetEndpoint *net_bound(u32 port) {
    for (unsigned i = 0; i < NetSlots; i++) {
        NetEndpoint *e = loopback->endpoints + i;
        if (e->id && e->port == port)
            return e;
    }
    return 0;
}
static void net_release(unsigned owner) {
    for (unsigned i = 0; i < NetSlots; i++) {
        NetEndpoint *e = loopback->endpoints + i;
        if (e->id && e->owner == owner)
            memset(e, 0, sizeof *e);
    }
}
static void net_autobind(NetEndpoint *e) {
    // More candidate ports than slots, so at most NetSlots probes.
    do {
        u32 port = 49152 + (loopback->ephemeral++ & 16383);
        if (!net_bound(port)) {
            e->port = port;
            break;
        }
    } while (1);
}
static int net_ready(unsigned owner, unsigned thread) {
    u64 *id = &loopback->waiting[owner][thread];
    if (!*id)
        fail("missing socket wait", thread);
    NetEndpoint *e = net_lookup(owner, *id);
    if (e && !e->count && !e->nonblocking)
        return 0;
    *id = 0;
    return 1; // retry the original gate, including after close or WSACleanup
}
static u32 net_open(unsigned owner, Message *m) {
    if (m->a != 2)
        return NetFamily;
    if (m->b != 2)
        return NetUnsupported;
    if (m->c && m->c != 17)
        return NetProtocol;
    if (loopback->next >= (NetLimit - NetBase) / 4)
        return NetNoBuffers;
    for (unsigned i = 0; i < NetSlots; i++) {
        NetEndpoint *e = loopback->endpoints + i;
        if (!e->id) {
            e->owner = owner;
            m->value = e->id = NetBase + 4 * loopback->next++;
            return 0;
        }
    }
    return NetNoBuffers;
}
static u32 net_send(NetEndpoint *e, Message *m, u32 n) {
    if (m->a)
        return NetUnsupported;
    u32 target = m->b;
    if (m->view || target) {
        if (m->view != NetLocalAddress)
            return NetDenied;
        if (!target || target > 65535)
            return NetInvalid;
    } else {
        target = e->remote;
        if (!target)
            return NetMissingPeer;
    }
    if (!e->port)
        net_autobind(e);
    NetEndpoint *dst = net_bound(target);
    // Local UDP is best effort. An unbound port, a disallowed source or
    // a full receive queue drops the datagram, including zero-byte ones.
    if (dst && (!dst->remote || dst->remote == e->port) && dst->count < NetPackets &&
        n <= FileBytes - dst->used) {
        memcpy(dst->bytes + dst->used, m->data, n);
        dst->used += n;
        dst->packet[dst->count++] = (NetPacket){e->port, n};
    }
    m->value = n;
    return 0;
}
static u32 net_receive(NetEndpoint *e, Message *m, u32 n) {
    if (m->c >= ThreadLimit || !e->port)
        return NetInvalid;
    if (m->a & ~2u)
        return NetUnsupported;
    if (!e->count) {
        if (e->nonblocking)
            return NetWouldBlock;
        loopback->waiting[e->owner][m->c] = e->id;
        m->c = ~0u;
        return 0;
    }
    NetPacket p = e->packet[0];
    m->b = p.source;
    m->view = NetLocalAddress;
    m->value = m->n = p.length > n ? n : p.length;
    memcpy(m->data, e->bytes, m->n);
    if (!(m->a & 2)) {
        e->used -= p.length;
        memmove(e->bytes, e->bytes + p.length, e->used);
        e->count--;
        memmove(e->packet, e->packet + 1, e->count * sizeof p);
    }
    return p.length > n ? NetTooBig : 0;
}
static u32 net_execute(unsigned owner, Message *m) {
    u32 n = m->n;
    m->n = 0;
    if (n > FileBytes || (n && m->op != NetSend && m->op != NetReceive))
        return NetInvalid;
    if (m->op == NetSocket)
        return net_open(owner, m);
    if (m->op == NetCleanup) {
        net_release(owner);
        m->value = 0;
        return 0;
    }
    NetEndpoint *e = net_lookup(owner, m->value);
    if (!e)
        return NetNotSocket;
    m->value = 0;
    switch (m->op) {
    case NetBind:
        if (e->port || m->b > 65535)
            return NetInvalid;
        if (m->view && m->view != NetLocalAddress)
            return NetDenied;
        if (m->b && net_bound(m->b))
            return NetAddressInUse;
        e->local = m->view;
        if (m->b)
            e->port = m->b;
        else
            net_autobind(e);
        return 0;
    case NetConnect:
        if (m->view != NetLocalAddress)
            return NetDenied;
        if (!m->b || m->b > 65535)
            return NetInvalid;
        if (!e->port)
            net_autobind(e);
        if (e->remote != m->b)
            e->used = e->count = 0;
        e->remote = m->b;
        return 0;
    case NetLocal:
        if (!e->port)
            return NetInvalid;
        m->view = e->remote ? NetLocalAddress : e->local;
        m->b = e->port;
        return 0;
    case NetPeer:
        if (!e->remote)
            return NetNotConnected;
        m->view = NetLocalAddress;
        m->b = e->remote;
        return 0;
    case NetIoctl:
        if (m->a == NetNonblock)
            e->nonblocking = !!m->b;
        else if (m->a == NetReadSize)
            m->b = e->used;
        else
            return NetUnsupported;
        return 0;
    case NetSend:
        return net_send(e, m, n);
    case NetReceive:
        return net_receive(e, m, n);
    case NetClose:
        memset(e, 0, sizeof *e);
        return 0;
    default:
        return NetUnsupported;
    }
}
static void net_request(unsigned owner, Message *m) {
    u32 code = net_execute(owner, m);
    if (code) {
        m->error = code;
        m->value = ~0ul;
        m->c = 0;
    }
}
