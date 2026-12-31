// Only the broker owns the live socket table. Both MIB_UDPSTATS versions
// and the UDP listener tables use a single read per call, never a Linux
// socket or account. A table can change between the sizing and data calls.
static unsigned udp_snapshot(Message *m, unsigned af, u32 *keys, int order) {
    m->op = ReadUdpState;
    if (rpc(m) || m->n != UdpStateBytes)
        fail("UDP snapshot", m->n);
    unsigned n = 0;
    for (unsigned i = 0; i < NetSlots; ++i) {
        const u8 *row = m->data + UdpTableOffset + 4 * i;
        if (row[2] != af)
            continue;
        // Wildcard sorts before loopback. The IPv6 loopback scope is 0.
        // The secondary key is a host-order port, before the wire swap.
        if (keys) {
            u32 k = ((u32)row[3] << 16) | decode(row, 2);
            unsigned pos = n;
            while (order && pos && keys[pos - 1] > k) {
                keys[pos] = keys[pos - 1];
                --pos;
            }
            keys[pos] = k;
        }
        ++n;
    }
    return n;
}
static u32 udp_statistics(unsigned id, const u64 *a) {
    // Windows 26100.34034 narrows the DWORD to ADDRESS_FAMILY
    // for both APIs before dispatching to the per-family counters.
    unsigned af = id == ApiGetUdpStatistics ? NetInet : (u16)a[1];
    if (!a[0])
        return IpInvalid;
    if (!ip_family(af))
        return 50; // Unsupported ADDRESS_FAMILY, no output written.
    Message m = {0};
    unsigned count = udp_snapshot(&m, af, 0, 0);
    const u8 *p = m.data + (af == NetInet6 ? UdpCounterBytes : 0);
    unsigned width = id == ApiGetUdpStatisticsEx2 ? 8 : 4;
    // MIB_UDPSTATS2 widens only the two datagram counters.
    u8 *out = access_at(a[0], 2 * width + 12, W);
    encode(out, width, decode(p, 8));
    encode(out + width, 4, decode(p + 16, 4));
    encode(out + width + 4, 4, decode(p + 20, 4));
    encode(out + width + 8, width, decode(p + 8, 8));
    encode(out + 2 * width + 8, 4, count);
    return 0;
}
static u32 udp_table(unsigned id, const u64 *a) {
    if (!a[1])
        return IpInvalid;
    int v6 = id == ApiGetUdp6Table;
    Message m = {0};
    u32 keys[NetSlots];
    unsigned count = udp_snapshot(&m, v6 ? NetInet6 : NetInet, keys, (u32)a[2] != 0);
    unsigned width = v6 ? 24 : 8;
    u8 *out;
    unsigned status = ip_reserve(a[0], a[1], 4 + count * width, IpTooSmall, &out);
    if (status)
        return status;
    encode(out, 4, count);
    for (unsigned i = 0; i < count; ++i) {
        u8 *row = out + 4 + width * i;
        if (keys[i] >> 16) {
            if (v6)
                row[15] = 1;
            else
                encode(row, 4, ip_local_v4());
        }
        encode(row + width - 4, 4, __builtin_bswap16((u16)keys[i]));
    }
    return 0;
}
