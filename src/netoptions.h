// Most option results are DWORDs. The Windows UDP provider returns
// one byte for IPV6_V6ONLY even when given a full four-byte destination.
// Only the session broker can change queue bounds and endpoint policy.
enum {
    NetNoOption = 10042,
    NetSocketLevel = 0xffff,
    NetAcceptConn = 2,
    NetReuseAddress = 4,
    NetExclusive = ~4u,
    NetRcvBuffer = 0x1002,
    NetSocketType = 0x1008,
    NetIpv6Level = 41,
    NetV6Only = 27
};
static u32 net_option(NetEndpoint *e, Message *m) {
    int set = m->op == NetSetOption;
    m->view = 4;
    if (m->a == NetIpv6Level && m->b == NetV6Only && net_family(e->id) == NetInet6) {
        // Only IPv6 endpoints exist in this namespace. A request to
        // accept mapped traffic would require a dual-stack port owner.
        if (set && e->port)
            return NetInvalid;
        if (set && !m->c)
            return NetUnsupported;
        m->view = e->stream ? 4 : 1;
        m->c = net_family(e->id) == NetInet6;
        return 0;
    }
    if (m->a != NetSocketLevel)
        return NetNoOption;
    switch (m->b) {
    case NetAcceptConn:
        if (set || !e->stream)
            return NetNoOption;
        m->c = !!e->backlog;
        return 0;
    case NetSocketType:
        if (set)
            return NetNoOption;
        m->c = e->stream ? 1 : 2;
        return 0;
    case NetRcvBuffer:
        if (set) {
            if (!m->c || (int)m->c < 0)
                return NetInvalid;
            if (m->c > FileBytes || m->c < e->used)
                return NetNoBuffers;
            e->capacity = m->c;
        }
        m->c = e->capacity;
        return 0;
    case NetExclusive:
        if (set && e->port)
            return NetInvalid;
        if (set)
            e->exclusive = !!m->c;
        m->c = e->exclusive;
        return 0;
    case NetReuseAddress:
        if (set && e->port)
            return NetInvalid;
        if (set && m->c)
            return NetUnsupported;
        // Shared binds are not permitted for any session endpoint.
        m->c = 0;
        return 0;
    default:
        return NetNoOption;
    }
}
