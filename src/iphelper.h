#include "networkquery.h"
// The session broker has one dual-stack loopback interface and no default route.
// Addresses embedded in results are *guest* addresses in the caller's
// buffer. No host adapter enumeration, resolver configuration, or I/O.
enum {
    IpLoopback = 24,
    IpMtu = FileBytes + 48, // UDP payload and headers
    IpMetric = 1,
    IpInvalid = 87,
    IpOverflow = 111,
    IpTooSmall = 122,
    IpNoRoute = 1003,
    IpAdapterBytes = 448,
    IpUnicastBytes = 64,
    IpPrefixBytes = 40,
    IpNameBytes = 39
};
#define IP_LUID (((u64)IpLoopback << 48) | ((u64)IpIndex << 24))
// Stable virtual device name. Distinct from the friendly alias, the
// adapter's GUID string and the session's DNS station name.
static const char ip_name[] = "loopback_1";
static const char ip_alias[] = "InchikiBox Loopback";
static const char ip_description[] = "InchikiBox Dual Stack Loopback";
static u32 ip_local_v4(void) {
    return __builtin_bswap32(NetLocalAddress);
}
static void ip_guid(u8 *guid) {
    // Stable name derived from the guest volume identity. Not a secret.
    encode(guid, 4, 0x584f4249);
    encode(guid + 4, 2, volume_serial >> 48);
    encode(guid + 6, 2, 0x8000 | IpIndex);
    encode(guid + 8, 2, 0x0180);
    for (unsigned i = 0; i < 6; ++i)
        guid[10 + i] = volume_serial >> (40 - i * 8);
}
static void ip_adapter_name(u8 *p) {
    static const char digits[] = "0123456789ABCDEF";
    static const u8 order[] = {3, 2, 1, 0, 5, 4, 7, 6, 8, 9, 10, 11, 12, 13, 14, 15};
    u8 guid[16];
    ip_guid(guid);
    *p++ = '{';
    for (unsigned i = 0; i < 16; i++) {
        if (i == 4 || i == 6 || i == 8 || i == 10)
            *p++ = '-';
        u8 v = guid[order[i]];
        *p++ = digits[v >> 4];
        *p++ = digits[v & 15];
    }
    *p++ = '}';
    *p = 0;
}
static unsigned ip_reserve(u64 addr, u64 size, unsigned required, unsigned code, u8 **out) {
    if (!size)
        return IpInvalid;
    unsigned capacity = load(size, 4);
    if (!addr || capacity < required) {
        save(size, 4, required);
        return code;
    }
    *out = access_at(addr, required, W);
    memset(*out, 0, required);
    return 0;
}
// Both the unicast and prefix lists have a SOCKET_ADDRESS at offset 16.
// A sizing pass and an encoding pass use identical layout rules.
static unsigned ip_list(u8 *buf, u64 addr, unsigned slot, unsigned offset, unsigned length,
                        unsigned family) {
    for (unsigned i = 0; i != 2; i++) {
        unsigned af = i ? NetInet6 : 2;
        if (family && family != af)
            continue;
        unsigned bytes = i ? 28 : 16, bits = i ? 128 : 32;
        if (buf) {
            u8 *entry = buf + offset, *sa = entry + length;
            encode(buf + slot, 8, addr + offset);
            encode(entry, 4, length);
            encode(entry + 16, 8, addr + offset + length);
            encode(entry + 24, 4, bytes);
            encode(sa, 2, af);
            if (i)
                sa[23] = 1;
            else
                encode(sa + 4, 4, ip_local_v4());
            if (length == IpUnicastBytes) {
                encode(entry + 4, 4, 1);  // eligible local address
                encode(entry + 32, 4, 2); // well-known prefix and suffix
                encode(entry + 36, 4, 2);
                encode(entry + 40, 4, 4); // preferred
                memset(entry + 44, 255, 12);
                entry[56] = bits;
            } else {
                encode(entry + 32, 4, bits);
            }
        }
        slot = offset + 8;
        offset += length + ((bytes + 7) & ~7u);
    }
    return offset;
}
static unsigned ip_lists(u8 *buf, u64 addr, unsigned family, unsigned flags) {
    unsigned offset = IpAdapterBytes;
    if (!(flags & 1))
        offset = ip_list(buf, addr, 24, offset, IpUnicastBytes, family);
    if (flags & 16)
        offset = ip_list(buf, addr, 176, offset, IpPrefixBytes, family);
    return offset;
}
static u32 ip_adapters(const u64 *a) {
    u32 family = a[0], flags = a[1];
    if (a[2] || !a[4] || (family && family != 2 && family != 23))
        return IpInvalid;
    if (flags & ~0x5ffu)
        return 50;
    u64 addr = a[3];
    unsigned description = ip_lists(0, addr, family, flags);
    unsigned alias = description + 2 * sizeof ip_description;
    unsigned suffix = alias + (flags & 32 ? 0 : 2 * sizeof ip_alias);
    unsigned name = suffix + 2;
    unsigned need = name + IpNameBytes;
    u8 *buf;
    unsigned code = ip_reserve(addr, a[4], need, IpOverflow, &buf);
    if (code)
        return code;
    encode(buf, 4, IpAdapterBytes);
    encode(buf + 4, 4, IpIndex);
    encode(buf + 16, 8, addr + name);
    ip_adapter_name(buf + name);
    encode(buf + 56, 8, addr + suffix);
    encode(buf + 64, 8, addr + description);
    ip_write_name(buf + description, 1, ip_description);
    if (!(flags & 32)) {
        encode(buf + 72, 8, addr + alias);
        ip_write_name(buf + alias, 1, ip_alias);
    }
    encode(buf + 92, 4, 0x190);          // IPv4 and IPv6 enabled, no multicast
    encode(buf + 96, 4, IpMtu);
    encode(buf + 100, 4, IpLoopback);
    encode(buf + 104, 4, 1);    // IfOperStatusUp
    encode(buf + 108, 4, IpIndex);
    encode(buf + 184, 8, ~0ul); // unknown line speeds
    encode(buf + 192, 8, ~0ul);
    encode(buf + 216, 4, IpMetric);
    encode(buf + 220, 4, IpMetric);
    encode(buf + 224, 8, IP_LUID);
    encode(buf + 248, 4, 1); // default compartment
    encode(buf + 268, 4, 1); // dedicated
    ip_lists(buf, addr, family, flags);
    return 0;
}
static unsigned ip_device_name(u64 addr, int wide) {
    int match = 1;
    for (unsigned i = 0; i <= 256; ++i) {
        unsigned c = load(addr + i * (wide ? 2 : 1), wide ? 2 : 1);
        if (!c)
            return match && i + 1 == sizeof ip_name ? 0 : 123;
        if (c >= 'A' && c <= 'Z')
            c += 32;
        if (i >= sizeof ip_name - 1 || c != (unsigned)ip_name[i])
            match = 0;
    }
    return wide ? 123 : IpOverflow;
}
static int ip_matches_alias(u64 addr) {
    char text[sizeof ip_alias];
    if (!ip_read_name(addr, 1, text, sizeof text))
        return 0;
    return ip_label(text, ip_alias);
}
static u32 ip_convert(unsigned id, const u64 *a) {
    if (!a[1])
        return IpInvalid;
    if (id == ApiConvertInterfaceIndexToLuid) {
        int found = (u32)a[0] == IpIndex;
        save(a[1], 8, found ? IP_LUID : 0);
        return found ? 0 : 2;
    }
    if (!a[0])
        return IpInvalid;
    if (id == ApiConvertInterfaceNameToLuidA || id == ApiConvertInterfaceNameToLuidW) {
        unsigned code = ip_device_name(a[0], id == ApiConvertInterfaceNameToLuidW);
        if (!code)
            save(a[1], 8, IP_LUID);
        return code;
    }
    if (id == ApiConvertInterfaceGuidToLuid || id == ApiConvertInterfaceAliasToLuid) {
        int found;
        if (id == ApiConvertInterfaceGuidToLuid) {
            u8 guid[16];
            ip_guid(guid);
            const u8 *p = access_at(a[0], 16, R);
            found = decode(p, 8) == decode(guid, 8) && decode(p + 8, 8) == decode(guid + 8, 8);
        } else
            found = ip_matches_alias(a[0]);
        save(a[1], 8, found ? IP_LUID : 0);
        return found ? 0 : IpInvalid;
    }
    int found = load(a[0], 8) == IP_LUID;
    switch (id) {
    case ApiConvertInterfaceLuidToGuid: {
        u8 *p = access_at(a[1], 16, W);
        if (found)
            ip_guid(p);
        else
            memset(p, 0, 16);
        break;
    }
    case ApiConvertInterfaceLuidToNameA:
    case ApiConvertInterfaceLuidToNameW: {
        if (!found)
            return IpInvalid;
        int wide = id == ApiConvertInterfaceLuidToNameW;
        if (a[2] < sizeof ip_name)
            return 8;
        ip_write_name(access_at(a[1], sizeof ip_name * (wide ? 2 : 1), W), wide, ip_name);
        break;
    }
    case ApiConvertInterfaceLuidToAlias:
        if (!found)
            return IpInvalid;
        if (a[2] < sizeof ip_alias)
            return 8;
        ip_write_name(access_at(a[1], 2 * sizeof ip_alias, W), 1, ip_alias);
        break;
    case ApiConvertInterfaceLuidToIndex:
        save(a[1], 4, found ? IpIndex : 0);
        break;
    default:
        fail("unsupported IP Helper conversion", id);
    }
    return found ? 0 : IpInvalid;
}
#include "iproutes.h"
#include "ipinterface.h"
#include "ipudp.h"
static u64 mib_subscribe(unsigned id, const u64 *a);
static u64 mib_cancel(u64 token);
static u64 iphelper_api(unsigned id, const u64 *a) {
    u8 *buf;
    unsigned code;
    switch (id) {
    case ApiNotifyIpInterfaceChange:
    case ApiNotifyRouteChange2:
    case ApiNotifyUnicastIpAddressChange:
        return mib_subscribe(id, a);
    case ApiCancelMibChangeNotify2:
        return mib_cancel(a[0]);
    case ApiGetUdpStatistics:
    case ApiGetUdpStatisticsEx:
    case ApiGetUdpStatisticsEx2:
        return udp_statistics(id, a);
    case ApiGetUdpTable:
    case ApiGetUdp6Table:
    case ApiGetExtendedUdpTable:
        return udp_table(id, a);
    case Apiif_indextoname:
        if ((u32)a[0] != IpIndex || !a[1])
            return 0;
        ip_write_name(access_at(a[1], sizeof ip_name, W), 0, ip_name);
        return a[1];
    case Apiif_nametoindex:
        return a[0] && !ip_device_name(a[0], 0) ? IpIndex : 0;
    case ApiGetIpInterfaceTable:
        return ip_mib_table((u16)a[0], a[1], IpFamilyBytes, ip_family_row);
    case ApiGetIpInterfaceEntry:
        return ip_family_entry(a[0]);
    case ApiInitializeIpInterfaceEntry:
        ip_family_defaults(access_at(a[0], IpFamilyBytes, W));
        return 0;
    case ApiGetIfEntry2:
        return ip_interface_entry(0, a[0]);
    case ApiGetIfEntry2Ex:
        return ip_interface_entry(a[0], a[1]);
    case ApiGetIfTable2:
        return ip_interface_table(0, a[0]);
    case ApiGetIfTable2Ex:
        return ip_interface_table(a[0], a[1]);
    case ApiFreeMibTable:
        if (a[0]) {
            Block *table = by_handle(a[0]);
            if (!table || table->kind != MibTableAllocation)
                fail("invalid IP table", a[0]);
            discard(table);
        }
        return 0;
    case ApiGetIpForwardTable2:
        return ip_mib_table((u16)a[0], a[1], IpForwardRow, ip_forward_row);
    case ApiGetUnicastIpAddressTable:
        return ip_mib_table((u16)a[0], a[1], IpAddressRow, ip_unicast_row);
    case ApiGetUnicastIpAddressEntry:
        return ip_unicast_entry(a[0]);
    case ApiInitializeUnicastIpAddressEntry:
        buf = access_at(a[0], IpAddressRow, W);
        memset(buf, 0, IpAddressRow);
        encode(buf + 44, 4, 16); // IpPrefixOriginUnchanged
        encode(buf + 48, 4, 16); // IpSuffixOriginUnchanged
        memset(buf + 52, 255, 9);
        return 0;
    case ApiInitializeIpForwardEntry:
        buf = access_at(a[0], IpForwardRow, W);
        memset(buf, 0, IpForwardRow);
        buf[72] = 255;
        memset(buf + 76, 255, 16);
        memset(buf + 92, 1, 4);
        return 0;
    case ApiGetIpForwardEntry2:
        return ip_forward_entry(a[0]);
    case ApiGetBestRoute2:
        return ip_best_route(a);
    case ApiGetAdaptersAddresses:
        return ip_adapters(a);
    case ApiGetNumberOfInterfaces:
        if (!a[0])
            return IpInvalid;
        save(a[0], 4, 1);
        return 0;
    case ApiGetIpAddrTable:
        code = ip_reserve(a[0], a[1], 28, IpTooSmall, &buf);
        if (code)
            return code;
        encode(buf, 4, 1);
        encode(buf + 4, 4, ip_local_v4());
        encode(buf + 8, 4, IpIndex);
        encode(buf + 12, 4, ~0u);
        encode(buf + 16, 4, 1);
        encode(buf + 20, 4, 65535);
        encode(buf + 26, 2, 1); // primary address
        return 0;
    case ApiGetNetworkParams: {
        code = ip_reserve(a[0], a[1], 600, IpOverflow, &buf);
        if (code)
            return code;
        char station[StationLength + 1];
        ip_station(station);
        ip_write_name(buf, 0, station);
        encode(buf + 320, 4, 1); // B-node, no DNS server, proxy, or routing
        return 0;
    }
    case ApiGetBestInterface:
    case ApiGetBestInterfaceEx: {
        if (!a[1])
            return IpInvalid;
        Message m = {.op = NetworkQuery, .a = RoutePort, .b = (u32)a[0]};
        if (id == ApiGetBestInterfaceEx) {
            if (!a[0])
                return IpInvalid;
            const u8 *p = access_at(a[0], 16, R);
            if (decode(p, 2) == NetInet6) {
                p = access_at(a[0], 28, R);
                if (decode(p + 4, 4))
                    return 50;
            } else if (decode(p, 2) != 2)
                return 50;
            ip_target(&m, p);
        }
        u32 index;
        code = ip_resolve_route(&m, &index);
        if (!code)
            save(a[1], 4, index);
        return code;
    }
    case ApiGetNetworkConnectivityHint:
    case ApiGetNetworkConnectivityHintForInterface: {
        int per_interface = id == ApiGetNetworkConnectivityHintForInterface;
        if (!a[per_interface])
            return IpInvalid;
        u32 level = 1; // NetworkConnectivityLevelHintNone
        if (delegated_network()) {
            code = network_query(ProfilePort, per_interface ? a[0] : 0, per_interface, &level);
            if (code)
                return code;
        } else if (per_interface && (u32)a[0] != IpIndex)
            return 1168;
        // A lone loopback is not a connection to another machine.
        buf = access_at(a[per_interface], 12, W);
        memset(buf, 0, 12);
        encode(buf, 4, level);
        return 0;
    }
    default:
        return ip_convert(id, a);
    }
}
