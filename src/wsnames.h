#include "ipstrings.h"
enum { NetNameMissing = 11001, NetServiceMissing = 10109 };
static u32 wsa_name_error(u32 code) {
    last_error = code;
    return code;
}
static u64 wsa_host(const u64 *a, int wide) {
    if (!wsa_users)
        return wsa_failure(NetUninitialized);
    if (!a[0] || (int)a[1] <= StationLength)
        return wsa_failure(NetFault);
    char name[StationLength + 1];
    ip_station(name);
    ip_write_name(access_at(a[0], sizeof name * (wide ? 2 : 1), W), wide, name);
    return 0;
}
static u64 wsa_pton(const u64 *a, int wide) {
    unsigned family = a[0];
    if (family != NetInet && family != NetInet6)
        return wsa_failure(NetFamily);
    if (!a[1] || !a[2])
        return wsa_failure(NetFault);
    char text[IpTextSize];
    if (!ip_read_name(a[1], wide, text, family == NetInet6 ? sizeof text : 16))
        return 0;
    if (family == NetInet6) {
        u8 ip[16];
        if (!ip_parse6(text, ip))
            return 0;
        memcpy(access_at(a[2], 16, W), ip, 16);
    } else {
        u32 ip;
        if (!ip_parse(text, &ip))
            return 0;
        save(a[2], 4, __builtin_bswap32(ip));
    }
    return 1;
}
static u64 wsa_ntop(const u64 *a, int wide) {
    unsigned family = a[0];
    if (family != NetInet && family != NetInet6)
        return error(NetFamily);
    if (!a[1] || !a[2] || !a[3])
        return error(87);
    char text[IpTextSize];
    if (family == NetInet6)
        ip_format6(text, access_at(a[1], 16, R));
    else
        ip_format(text, __builtin_bswap32(load(a[1], 4)));
    unsigned size = ip_length(text) + 1;
    if (a[3] < size)
        return error(87);
    ip_write_name(access_at(a[2], size * (wide ? 2 : 1), W), wide, text);
    return a[2];
}
// One interface, one address family. An ADDRINFOW, its optional name,
// and its sockaddr_in belong to one typed process-local guest allocation.
static u32 wsa_addresses(const u64 *a, int wide) {
    if (!a[3])
        return wsa_name_error(NetFault);
    save(a[3], 8, 0);
    if (!wsa_users)
        return wsa_name_error(NetUninitialized);
    if (!a[0] && !a[1])
        return wsa_name_error(NetNameMissing);
    unsigned flags = 0, type = 0, proto = 0;
    if (a[2]) {
        const u8 *hint = access_at(a[2], 48, R);
        flags = decode(hint, 4);
        unsigned family = decode(hint + 4, 4);
        type = decode(hint + 8, 4);
        proto = decode(hint + 12, 4);
        if (flags & ~7u || decode(hint + 16, 8) || decode(hint + 24, 8) || decode(hint + 32, 8) ||
            decode(hint + 40, 8))
            return wsa_name_error(NetInvalid);
        if (family && family != 2)
            return wsa_name_error(NetFamily);
        if (type && type != 1 && type != 2)
            return wsa_name_error(10044);
        if (proto && proto != 6 && proto != 17)
            return wsa_name_error(NetProtocol);
        if ((proto == 6 && type == 2) || (proto == 17 && type == 1))
            return wsa_name_error(NetServiceMissing);
    }
    if (!proto && type)
        proto = type == 1 ? 6 : 17;
    if (!type && proto)
        type = proto == 6 ? 1 : 2;
    unsigned port = 0;
    if (a[1]) {
        char service[16];
        if (!ip_read_name(a[1], wide, service, sizeof service))
            return wsa_name_error(NetServiceMissing);
        const char *digits = service;
        if (*digits && (!ip_decimal(&digits, 65535, &port) || *digits))
            return wsa_name_error(NetServiceMissing);
    }
    u32 ip = flags & 1 ? 0 : NetLocalAddress; // AI_PASSIVE
    char canon[StationLength + 1] = {0};
    if (a[0]) {
        char node[256];
        if (!ip_read_name(a[0], wide, node, sizeof node))
            return wsa_name_error(NetNameMissing);
        if (ip_parse(node, &ip))
            ip_format(canon, ip);
        else {
            Message lookup = {0};
            if (flags & 4)
                return wsa_name_error(NetNameMissing);
            if (!*node)
                ip_station(canon);
            else {
                if (dns_query_local(node, DnsTypeA, 0, &lookup))
                    return wsa_name_error(NetNameMissing);
                dns_text(lookup.a, canon);
            }
            ip = NetLocalAddress;
        }
    }
    unsigned has_name = (flags & 2) && a[0];
    unsigned extra = has_name ? (ip_length(canon) + 1) * (wide ? 2 : 1) : 0;
    Block *b = allocate(64 + extra, NetAddressList);
    if (!b)
        return wsa_name_error(8);
    u64 base = address_of(b);
    u8 *out = pool + b->offset;
    encode(out + 4, 4, 2);
    encode(out + 8, 4, type);
    encode(out + 12, 4, proto);
    encode(out + 16, 8, 16);
    if (has_name) {
        encode(out + 24, 8, base + 64);
        ip_write_name(out + 64, wide, canon);
    }
    encode(out + 32, 8, base + 48);
    encode(out + 48, 2, 2);
    encode(out + 50, 2, __builtin_bswap16(port));
    encode(out + 52, 4, __builtin_bswap32(ip));
    save(a[3], 8, base);
    return 0;
}
static u32 wsa_reverse(const u64 *a, int wide) {
    if (!wsa_users)
        return wsa_name_error(NetUninitialized);
    if ((!a[2] && !a[4]) || ((u32)a[6] & ~31u))
        return wsa_name_error(NetInvalid);
    Message m = {0};
    u32 status = net_address(&m, a[0], a[1]);
    if (status)
        return wsa_name_error(status);
    char host[16], service[6];
    if (m.view == NetLocalAddress && !(a[6] & 2))
        memcpy(host, "localhost", 10);
    else {
        if (a[2] && (a[6] & 4) && !(a[6] & 2))
            return wsa_name_error(NetNameMissing);
        ip_format(host, m.view);
    }
    ip_digits(service, m.b);
    unsigned nh = ip_length(host) + 1, ns = ip_length(service) + 1, unit = wide ? 2 : 1;
    if ((a[2] && (u32)a[3] < nh) || (a[4] && (u32)a[5] < ns))
        return wsa_name_error(NetFault);
    if (a[2])
        ip_write_name(access_at(a[2], nh * unit, W), wide, host);
    if (a[4])
        ip_write_name(access_at(a[4], ns * unit, W), wide, service);
    return 0;
}
static u64 wsa_name_api(unsigned id, const u64 *a) {
    switch (id) {
    case Apigethostname:
    case ApiGetHostNameW:
        return wsa_host(a, id == ApiGetHostNameW);
    case Apigetaddrinfo:
    case ApiGetAddrInfoW:
        return wsa_addresses(a, id == ApiGetAddrInfoW);
    case Apigetnameinfo:
    case ApiGetNameInfoW:
        return wsa_reverse(a, id == ApiGetNameInfoW);
    case Apifreeaddrinfo:
    case ApiFreeAddrInfoW:
        if (a[0]) {
            Block *b = by_handle(a[0]);
            if (!b || b->kind != NetAddressList)
                fail("invalid Winsock address list", a[0]);
            discard(b);
        }
        return 0;
    case Apiinet_pton:
    case ApiInetPtonW:
        return wsa_pton(a, id == ApiInetPtonW);
    case Apiinet_ntop:
    case ApiInetNtopW:
        return wsa_ntop(a, id == ApiInetNtopW);
    default:
        fail("Winsock name operation", id);
    }
}
