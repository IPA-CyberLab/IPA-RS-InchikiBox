// NETIOAPI uses the same LLP64 table layout on Windows AMD64 and ARM64.
// There is no Linux route or adapter query. The guest service, when
// present, must resolve even a known destination before it is reported.
enum {
    IpSockaddr = 28,
    IpForwardRow = 104,
    IpAddressRow = 80,
    IpTableHeader = 8,
    IpDestination = 12,
    IpNext = 44
};
static int ip_family(unsigned af) {
    return af == 2 || af == NetInet6;
}
static unsigned ip_bits(unsigned af) {
    return af == 2 ? 32 : 128;
}
static void ip_loop_endpoint(u8 *p, unsigned af) {
    memset(p, 0, IpSockaddr);
    encode(p, 2, af);
    if (af == 2)
        encode(p + 4, 4, ip_local_v4());
    else
        p[23] = 1;
}
static int ip_unspecified(const u8 *addr) {
    return decode(addr, 2) == 2 ? !decode(addr + 4, 4)
                                : !decode(addr + 8, 8) && !decode(addr + 16, 8) &&
                                      !decode(addr + 24, 4);
}
static void ip_target(Message *m, const u8 *addr) {
    if (decode(addr, 2) == NetInet6) {
        m->b = decode(addr + 24, 4);
        m->c = NetInet6;
        m->n = 16;
        memcpy(m->data, addr + 8, 16);
    } else {
        m->b = decode(addr + 4, 4);
    }
}
static unsigned ip_resolve_route(Message *m, u32 *index) {
    if (delegated_network()) {
        u32 code = rpc(m);
        if (code)
            return code;
        *index = m->a;
    } else {
        if (!ip_route_exists(m))
            return IpNoRoute;
        *index = IpIndex;
    }
    return 0;
}
static unsigned ip_verify_local(unsigned af) {
    Message m = {.op = NetworkQuery, .a = RoutePort};
    u8 dest[IpSockaddr];
    ip_loop_endpoint(dest, af);
    ip_target(&m, dest);
    u32 index;
    unsigned code = ip_resolve_route(&m, &index);
    if (code)
        return code;
    return index == IpIndex ? 0 : 1168;
}
// MIB_IPFORWARD_ROW2 contains two SOCKADDR_INET structures, not pointers.
// A local host route has a zero next hop of the same address family.
static void ip_forward_row(u8 *row, unsigned af) {
    memset(row, 0, IpForwardRow);
    encode(row, 8, IP_LUID);
    encode(row + 8, 4, IpIndex);
    ip_loop_endpoint(row + IpDestination, af);
    row[IpDestination + IpSockaddr] = ip_bits(af);
    encode(row + IpNext, 2, af);
    row[72] = ip_bits(af);
    memset(row + 76, 255, 8); // ValidLifetime, PreferredLifetime
    encode(row + 88, 4, 2);   // MIB_IPPROTO_LOCAL
    row[92] = row[95] = 1;     // Loopback, Immortal
    encode(row + 100, 4, 1);  // NlroWellKnown
}
static u32 ip_mib_table(unsigned af, u64 result, unsigned size,
                        void (*write_row)(u8 *, unsigned)) {
    if (!result || (af && !ip_family(af)))
        return IpInvalid;
    unsigned n = af ? 1 : 2, first = af ? af : 2;
    unsigned code = ip_verify_local(first);
    if (!code && n > 1)
        code = ip_verify_local(NetInet6);
    if (code)
        return code;
    Block *block = allocate(IpTableHeader + n * size, MibTableAllocation);
    if (!block)
        return 8;
    u8 *p = pool + block->offset;
    encode(p, 4, n);
    write_row(p + IpTableHeader, first);
    if (n > 1)
        write_row(p + IpTableHeader + size, NetInet6);
    save(result, 8, block->handle);
    return 0;
}
static int ip_interface_match(u64 luid, u32 index) {
    return luid ? luid == IP_LUID : index == IpIndex;
}
static u32 ip_forward_entry(u64 address) {
    if (!address)
        return IpInvalid;
    const u8 *row = access_at(address, IpForwardRow, R);
    const u8 *dest = row + IpDestination, *next = row + IpNext;
    unsigned af = decode(dest, 2);
    u64 luid = decode(row, 8);
    u32 index = decode(row + 8, 4);
    if ((!luid && !index) || !ip_family(af) || decode(next, 2) != af ||
        dest[IpSockaddr] > ip_bits(af))
        return IpInvalid;
    if (!ip_interface_match(luid, index) || dest[IpSockaddr] != ip_bits(af) ||
        !ip_unspecified(next))
        return 1168;
    Message m = {.op = NetworkQuery, .a = RoutePort};
    ip_target(&m, dest);
    unsigned code = ip_resolve_route(&m, &index);
    if (code)
        return code == IpNoRoute ? 1168 : code;
    ip_forward_row(access_at(address, IpForwardRow, W), af);
    return 0;
}
static u32 ip_best_route(const u64 *a) {
    if (!a[3] || !a[5] || !a[6])
        return IpInvalid;
    const u8 *dest = access_at(a[3], IpSockaddr, R);
    unsigned af = decode(dest, 2);
    if (!ip_family(af))
        return IpInvalid;
    if ((u32)a[4] || (af == NetInet6 && decode(dest + 4, 4)))
        return 50;
    Message m = {.op = NetworkQuery, .a = RoutePort};
    ip_target(&m, dest);
    u64 luid = a[0] ? load(a[0], 8) : 0;
    u32 index = a[1];
    if ((luid || index) && !ip_interface_match(luid, index))
        return 2;
    if (a[2]) {
        const u8 *src = access_at(a[2], IpSockaddr, R);
        if (decode(src, 2) != af)
            return IpInvalid;
        if (!ip_unspecified(src)) {
            Message source = {.op = NetworkQuery, .a = RoutePort};
            ip_target(&source, src);
            if (!ip_route_exists(&source))
                return IpNoRoute;
        }
    }
    unsigned code = ip_resolve_route(&m, &index);
    if (code)
        return code;
    ip_forward_row(access_at(a[5], IpForwardRow, W), af);
    ip_loop_endpoint(access_at(a[6], IpSockaddr, W), af);
    return 0;
}
// MIB_UNICASTIPADDRESS_ROW on both Windows 64-bit ABIs. Padding after
// SOCKADDR_INET is required before the 64-bit LUID. No host addresses.
static void ip_unicast_row(u8 *row, unsigned af) {
    memset(row, 0, IpAddressRow);
    ip_loop_endpoint(row, af);
    encode(row + 32, 8, IP_LUID);
    encode(row + 40, 4, IpIndex);
    encode(row + 44, 4, 2); // IpPrefixOriginWellKnown
    encode(row + 48, 4, 2); // IpSuffixOriginWellKnown
    memset(row + 52, 255, 8);
    row[60] = ip_bits(af);
    encode(row + 64, 4, 4); // IpDadStatePreferred
    encode(row + 72, 8, machine_epoch);
}
static u32 ip_unicast_entry(u64 address) {
    if (!address)
        return IpInvalid;
    const u8 *row = access_at(address, IpAddressRow, R);
    u64 luid = decode(row + 32, 8);
    u32 index = decode(row + 40, 4);
    unsigned af = decode(row, 2);
    if ((!luid && !index) || !ip_family(af) || ip_unspecified(row) ||
        (af == 2 ? (row[4] & 0xf0) == 0xe0 || decode(row + 4, 4) == ~0u : row[8] == 0xff))
        return IpInvalid;
    if (!ip_interface_match(luid, index))
        return 2;
    Message m = {.op = NetworkQuery, .a = RoutePort};
    ip_target(&m, row);
    unsigned code = ip_resolve_route(&m, &index);
    if (code)
        return code == IpNoRoute ? 1168 : code;
    ip_unicast_row(access_at(address, IpAddressRow, W), af);
    return 0;
}
