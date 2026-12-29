// WSABUF uses a DWORD length at offset zero and a 64-bit guest pointer
// at offset eight. Preserve the descriptors before any receive writes.
// The broker sees one stream operation or one datagram, never one per span.
enum { NetSpanLimit = 16 };
typedef struct {
    u64 address;
    u32 bytes;
} NetSpan;
static u32 net_spans(Message *m, NetSpan *spans, u64 array, u32 count, int sending) {
    if (!count)
        return NetInvalid;
    if (count > NetSpanLimit)
        return NetNoBuffers;
    if (!array)
        return NetFault;
    const u8 *rows = access_at(array, count * 16, R);
    for (unsigned i = 0; i < count; ++i) {
        u32 length = decode(rows + 16 * i, 4);
        u64 address = decode(rows + 16 * i + 8, 8);
        if (length && !address)
            return NetFault;
        u32 room = FileBytes - m->n;
        if (length > room) {
            if (sending)
                m->c |= NetOversize;
            length = room;
        }
        spans[i] = (NetSpan){address, length};
        m->n += length;
    }
    unsigned offset = 0;
    for (unsigned i = 0; i < count; ++i) {
        if (!spans[i].bytes)
            continue;
        const u8 *p = access_at(spans[i].address, spans[i].bytes, sending ? R : W);
        if (sending)
            memcpy(m->data + offset, p, spans[i].bytes);
        offset += spans[i].bytes;
    }
    return 0;
}
static void net_scatter(const Message *m, const NetSpan *spans, u32 count) {
    unsigned offset = 0;
    for (unsigned i = 0; i < count && offset < m->n; ++i) {
        unsigned n = spans[i].bytes;
        if (n > m->n - offset)
            n = m->n - offset;
        if (n)
            memcpy(access_at(spans[i].address, n, W), m->data + offset, n);
        offset += n;
    }
    if (offset != m->n)
        fail("WSABUF receive length", m->n);
}
static u64 socket_result(const u64 *a);
static void publish_net(unsigned index, const Message *m);
static u64 submit_net(Message *m, const NetSpan *spans, const u64 *a, u64 ov, int from);
static u64 wsa_vector(unsigned id, const u64 *a) {
    int sending = id == ApiWSASend || id == ApiWSASendTo;
    int has_address = id == ApiWSASendTo || id == ApiWSARecvFrom;
    unsigned ov = has_address ? 7 : 5;
    if (a[ov + 1])
        return wsa_failure(NetUnsupported);
    if ((!a[ov] && !a[3]) || (!sending && !a[4]))
        return wsa_failure(NetFault);
    if (a[3])
        access_at(a[3], 4, W);
    if (!sending)
        access_at(a[4], 4, R | W);
    Message m = {.op = sending ? NetSend : NetReceive,
                 .value = a[0],
                 .a = sending ? a[4] : load(a[4], 4),
                 .c = running};
    if (has_address && a[5]) {
        if (sending) {
            u32 code = net_address(&m, a[5], a[6]);
            if (code || (!m.b && !m.view))
                return wsa_failure(code ? code : NetInvalid);
        } else if (!net_can_write(a[0], a[5], a[6]))
            return wsa_failure(NetFault);
    }
    NetSpan spans[NetSpanLimit];
    u32 count = a[2];
    u32 code = net_spans(&m, spans, a[1], count, sending);
    if (code)
        return wsa_failure(code);
    if (a[ov])
        return submit_net(&m, spans, a, a[ov], has_address && !sending);
    u64 result = wsa_blocking(&m);
    if (m.c == ~0u)
        return result;
    if (!sending && (result != ~0ul || last_error == NetTooBig)) {
        net_scatter(&m, spans, count);
        if (has_address && a[5])
            net_sockaddr(&m, a[0], a[5], a[6]);
    }
    if (result == ~0ul)
        return result;
    save(a[3], 4, result);
    if (!sending)
        save(a[4], 4, 0);
    return 0;
}
