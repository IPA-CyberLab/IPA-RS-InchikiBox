#include "networkquery.h"
// The session broker has one IPv4 unicast endpoint and no default route.
// Addresses embedded in results are *guest* addresses in the caller's
// buffer. No host adapter enumeration, resolver configuration, or I/O.
enum {
    IpIndex = 1,
    IpLoopback = 24,
    IpInvalid = 87,
    IpOverflow = 111,
    IpTooSmall = 122,
    IpNoData = 232,
    IpNoRoute = 1003,
    IpAdapterBytes = 448,
    IpUnicastBytes = 64,
    IpPrefixBytes = 40,
    IpSockBytes = 16,
    IpNameBytes = 39
};
#define IP_LUID (((u64)IpLoopback << 48) | ((u64)IpIndex << 24))
static const char ip_alias[] = "InchikiBox Loopback";
static const char ip_description[] = "InchikiBox IPv4 Loopback";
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
static u8 *ip_list_entry(u8 *buf, u64 addr, unsigned slot, unsigned offset, unsigned length) {
    u8 *entry = buf + offset;
    encode(buf + slot, 8, addr + offset);
    encode(entry, 4, length);
    encode(entry + 16, 8, addr + offset + length);
    encode(entry + 24, 4, IpSockBytes);
    encode(entry + length, 2, 2);
    encode(entry + length + 4, 4, ip_local_v4());
    return entry;
}
static u32 ip_adapters(const u64 *a) {
    u32 family = a[0], flags = a[1];
    if (a[2] || !a[4] || (family && family != 2 && family != 23))
        return IpInvalid;
    if (flags & ~0x5ffu)
        return 50;
    if (family == 23)
        return IpNoData;
    unsigned need = IpAdapterBytes, unicast = 0, prefix = 0;
    if (!(flags & 1)) {
        unicast = need;
        need += IpUnicastBytes + IpSockBytes;
    }
    if (flags & 16) {
        prefix = need;
        need += IpPrefixBytes + IpSockBytes;
    }
    unsigned description = need, alias = description + 2 * sizeof ip_description;
    unsigned suffix = alias + (flags & 32 ? 0 : 2 * sizeof ip_alias);
    unsigned name = suffix + 2;
    need = name + IpNameBytes;
    u64 addr = a[3];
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
    encode(buf + 92, 4, 0x90);           // IPv4 enabled, no multicast
    encode(buf + 96, 4, FileBytes + 28); // UDP payload and headers
    encode(buf + 100, 4, IpLoopback);
    encode(buf + 104, 4, 1);    // IfOperStatusUp
    encode(buf + 184, 8, ~0ul); // unknown line speeds
    encode(buf + 192, 8, ~0ul);
    encode(buf + 216, 4, 1);
    encode(buf + 224, 8, IP_LUID);
    encode(buf + 248, 4, 1); // default compartment
    encode(buf + 268, 4, 1); // dedicated
    if (unicast) {
        u8 *p = ip_list_entry(buf, addr, 24, unicast, IpUnicastBytes);
        encode(p + 4, 4, 1);  // eligible local address
        encode(p + 32, 4, 2); // well-known prefix and suffix
        encode(p + 36, 4, 2);
        encode(p + 40, 4, 4); // preferred
        memset(p + 44, 255, 12);
        p[56] = 32; // broker permits exactly one destination
    }
    if (prefix) {
        u8 *p = ip_list_entry(buf, addr, 176, prefix, IpPrefixBytes);
        encode(p + 32, 4, 32);
    }
    return 0;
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
static u32 iphelper_api(unsigned id, const u64 *a) {
    u8 *buf;
    unsigned code;
    switch (id) {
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
        u32 dst = a[0];
        if (!a[1])
            return IpInvalid;
        if (id == ApiGetBestInterfaceEx) {
            if (!a[0])
                return IpInvalid;
            const u8 *p = access_at(a[0], 16, R);
            if (decode(p, 2) != 2)
                return 50;
            dst = decode(p + 4, 4);
        }
        if (delegated_network()) {
            u32 index;
            code = network_query(RoutePort, dst, 0, &index);
            if (!code)
                save(a[1], 4, index);
            return code;
        }
        if (dst != ip_local_v4())
            return IpNoRoute;
        save(a[1], 4, IpIndex);
        return 0;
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
