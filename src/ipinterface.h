// MIB_IF_ROW2 for the session's virtual adapter. As in GetAdaptersAddresses
// the index, LUID, GUID and both names refer to a single loopback device.
enum { IpInterfaceBytes = 1352, IpFamilyBytes = 168, IfNoCounters = 2 };
static void ip_interface_row(u8 *p, unsigned level) {
    memset(p, 0, IpInterfaceBytes);
    encode(p, 8, IP_LUID);
    encode(p + 8, 4, IpIndex);
    ip_guid(p + 12);
    ip_write_name(p + 28, 1, ip_alias);
    ip_write_name(p + 542, 1, ip_description);
    encode(p + 1124, 4, IpMtu);
    encode(p + 1128, 4, IpLoopback);
    encode(p + 1136, 4, 17); // NdisMediumLoopback
    encode(p + 1144, 4, 1);  // NET_IF_ACCESS_LOOPBACK, bidirectional
    encode(p + 1156, 4, 1);  // OperStatus up
    encode(p + 1160, 4, 1);  // AdminStatus up
    encode(p + 1164, 4, 1);  // MediaConnectStateConnected
    encode(p + 1184, 4, 1);  // dedicated
    encode(p + 1192, 8, ~0ul);
    encode(p + 1200, 8, ~0ul);
    if (level == IfNoCounters)
        return;
    // This interface has no filter stack. Raw and normal views share
    // one snapshot; no Linux interface, resolver or packet is queried.
    Message m = {.op = ReadNetTotals};
    if (rpc(&m) || m.n != NetTotalBytes)
        fail("interface counters", m.n);
    u64 rx = decode(m.data, 8), received = decode(m.data + 8, 8);
    u64 tx = decode(m.data + 16, 8), sent = decode(m.data + 24, 8);
    encode(p + 1208, 8, rx);
    encode(p + 1216, 8, received);
    encode(p + 1232, 8, sent - received); // InDiscards
    encode(p + 1256, 8, rx);              // InUcastOctets
    encode(p + 1280, 8, tx);
    encode(p + 1288, 8, sent);
    encode(p + 1320, 8, tx); // OutUcastOctets
}
static u32 ip_interface_entry(u32 level, u64 address) {
    if (!address || (level && level != IfNoCounters))
        return IpInvalid;
    u64 luid = load(address, 8);
    u32 index = load(address + 8, 4);
    if (!luid && !index)
        return IpInvalid;
    if (!ip_interface_match(luid, index))
        return 2; // ERROR_FILE_NOT_FOUND
    ip_interface_row(access_at(address, IpInterfaceBytes, W), level);
    return 0;
}
static u32 ip_interface_table(u32 level, u64 result) {
    if (!result || level > IfNoCounters)
        return IpInvalid;
    Block *table = allocate(IpTableHeader + IpInterfaceBytes, MibTableAllocation);
    if (!table)
        return 8;
    u8 *p = pool + table->offset;
    encode(p, 8, 1); // count and alignment padding
    ip_interface_row(p + IpTableHeader, level);
    save(result, 8, table->handle);
    return 0;
}
// Win64 InitializeIpInterfaceEntry prepares an input row, distinct
// from the populated row returned by GetIpInterfaceEntry. 26100.34034
// writes all-ones defaults even in the padding on both tested fills.
static void ip_family_defaults(u8 *p) {
    memset(p, 0xff, IpFamilyBytes);
    encode(p, 2, 0);       // AF_UNSPEC
    encode(p + 8, 8, 0);   // InterfaceLuid
    encode(p + 16, 4, 0);  // InterfaceIndex
    encode(p + 60, 4, 0);  // BaseReachableTime
    encode(p + 64, 4, 0);  // RetransmitTime
    encode(p + 68, 4, 0);  // PathMtuDiscoveryTimeout
    encode(p + 152, 4, 0); // NlMtu
}
// MIB_IPINTERFACE_ROW is per address family. The route table has no
// gateway and the two loopback addresses use the same fixed metric.
static void ip_family_row(u8 *p, unsigned af) {
    memset(p, 0, IpFamilyBytes);
    encode(p, 2, af);
    encode(p + 8, 8, IP_LUID);
    encode(p + 16, 4, IpIndex);
    if (af == NetInet6) {
        encode(p + 32, 4, 200);
        encode(p + 36, 4, 600);
    }
    encode(p + 148, 4, IpMetric);
    encode(p + 152, 4, IpMtu);
    p[156] = 1; // Connected
    p[166] = 1; // DisableDefaultRoutes
}
static u32 ip_family_entry(u64 address) {
    if (!address)
        return IpInvalid;
    u16 af = load(address, 2);
    if (!ip_family(af))
        return IpInvalid;
    u64 luid = load(address + 8, 8);
    u32 index = load(address + 16, 4);
    if (!luid && !index)
        return IpInvalid;
    if (!ip_interface_match(luid, index))
        return 2;
    unsigned code = ip_verify_local(af);
    if (code)
        return code;
    ip_family_row(access_at(address, IpFamilyBytes, W), af);
    return 0;
}
