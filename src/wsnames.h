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
        return error(NetInvalid);
    char text[IpTextSize];
    if (family == NetInet6)
        ip_format6(text, access_at(a[1], 16, R));
    else
        ip_format(text, __builtin_bswap32(load(a[1], 4)));
    unsigned size = ip_length(text) + 1;
    if (a[3] < size)
        return error(NetInvalid);
    ip_write_name(access_at(a[2], size * (wide ? 2 : 1), W), wide, text);
    return a[2];
}
// Winsock names may carry a numeric zone. InetPton itself only accepts an
// address. Include '%' and up to ten decimal digits in the temporary text.
enum { WsNodeSize = IpTextSize + 11 };
static void wsa_ip6_text(char *text, const u8 *addr, u32 scope) {
    ip_format6(text, addr);
    if (scope) {
        unsigned n = ip_length(text);
        text[n++] = '%';
        ip_digits(text + n, scope);
    }
}
static int wsa_ip6_node(char *node, u8 *addr, u32 *scope) {
    char *end = node;
    while (*end && *end != '%')
        ++end;
    if (!*end)
        return ip_parse6(node, addr);
    const char *zone = end + 1;
    unsigned number;
    if (!ip_decimal(&zone, 0x0fffffff, &number) || *zone)
        return 0;
    *end = 0;
    int ok = ip_parse6(node, addr);
    *end = '%';
    if (ok)
        *scope = number;
    return ok;
}
static int wsa_lookup(const char *node, unsigned type, char *canon) {
    Message lookup = {0};
    if (dns_query_local(node, type, 0, &lookup))
        return 0;
    if (lookup.c != type || dns_record_type(lookup.a) != type || !dns_key_matches(lookup.a, node))
        fail("inconsistent Winsock address lookup", type);
    dns_text(lookup.a, canon);
    return 1;
}
// Each element has an LLP64 ADDRINFO followed by its sockaddr_in or
// sockaddr_in6. Keep all elements and the single canonical name inside
// one typed allocation. Free never traverses guest-provided links.
static u32 wsa_addresses(const u64 *a, int wide) {
    if (!a[3])
        return wsa_name_error(NetFault);
    save(a[3], 8, 0);
    if (!wsa_users)
        return wsa_name_error(NetUninitialized);
    if (!a[0] && !a[1])
        return wsa_name_error(NetNameMissing);
    unsigned flags = 0, family = 0, type = 0, proto = 0;
    if (a[2]) {
        const u8 *hint = access_at(a[2], 48, R);
        flags = decode(hint, 4);
        family = decode(hint + 4, 4);
        type = decode(hint + 8, 4);
        proto = decode(hint + 12, 4);
        if (flags & ~15u || decode(hint + 16, 8) || decode(hint + 24, 8) || decode(hint + 32, 8) ||
            decode(hint + 40, 8))
            return wsa_name_error(NetInvalid);
        if (family && family != NetInet && family != NetInet6)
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
    if (((flags & 4) && !a[0]) || ((flags & 8) && !a[1]))
        return wsa_name_error(NetNameMissing);
    unsigned port = 0;
    if (a[1]) {
        char service[16];
        if (!ip_read_name(a[1], wide, service, sizeof service))
            return wsa_name_error(flags & 8 ? NetNameMissing : NetServiceMissing);
        const char *digits = service;
        if ((!*digits && (flags & 8)) ||
            (*digits && (!ip_decimal(&digits, 65535, &port) || *digits)))
            return wsa_name_error(flags & 8 ? NetNameMissing : NetServiceMissing);
    }
    int v4 = family != NetInet6, v6 = family != NetInet;
    int local = a[0] || !(flags & 1); // NULL + AI_PASSIVE gives wildcard addresses.
    u32 ip = local ? NetLocalAddress : 0, scope = 0;
    u8 ip6[16] = {0};
    ip6[15] = local;
    char canon[WsNodeSize] = {0};
    if (a[0]) {
        char node[256];
        if (!ip_read_name(a[0], wide, node, sizeof node))
            return wsa_name_error(NetNameMissing);
        if (ip_parse(node, &ip)) {
            v6 = 0;
            ip_format(canon, ip);
        } else if (wsa_ip6_node(node, ip6, &scope)) {
            v4 = 0;
            wsa_ip6_text(canon, ip6, scope);
        } else {
            if (flags & 4)
                return wsa_name_error(NetNameMissing);
            if (!*node)
                ip_station(node);
            v6 = v6 && wsa_lookup(node, DnsTypeAaaa, canon);
            v4 = v4 && wsa_lookup(node, DnsTypeA, canon);
        }
    }
    unsigned count = v4 + v6;
    if (!count)
        return wsa_name_error(NetNameMissing);
    unsigned has_name = (flags & 2) && a[0];
    unsigned extra = has_name ? (ip_length(canon) + 1) * (wide ? 2 : 1) : 0;
    unsigned end = count * 80;
    Block *b = allocate(end + extra, NetAddressList);
    if (!b)
        return wsa_name_error(8);
    u64 base = address_of(b);
    u8 *out = pool + b->offset;
    for (unsigned i = 0; i < count; ++i) {
        int six = v6 && !i;
        unsigned af = six ? NetInet6 : NetInet;
        u8 *p = out + i * 80;
        encode(p + 4, 4, af);
        encode(p + 8, 4, type);
        encode(p + 12, 4, proto);
        encode(p + 16, 8, six ? 28 : 16);
        encode(p + 32, 8, base + i * 80 + 48);
        if (i + 1 < count)
            encode(p + 40, 8, base + 80);
        encode(p + 48, 2, af);
        encode(p + 50, 2, __builtin_bswap16(port));
        if (six) {
            memcpy(p + 56, ip6, 16);
            encode(p + 72, 4, scope);
        } else
            encode(p + 52, 4, __builtin_bswap32(ip));
    }
    if (has_name) {
        encode(out + 24, 8, base + end);
        ip_write_name(out + end, wide, canon);
    }
    save(a[3], 8, base);
    return 0;
}
static u32 wsa_reverse(const u64 *a, int wide) {
    if (!wsa_users)
        return wsa_name_error(NetUninitialized);
    if ((!a[2] && !a[4]) || ((u32)a[6] & ~31u))
        return wsa_name_error(NetInvalid);
    if (!a[0] || (int)a[1] < 16)
        return wsa_name_error(NetFault);
    char host[WsNodeSize], service[6];
    const char *ptr = 0;
    const u8 *p = access_at(a[0], 16, R);
    unsigned family = decode(p, 2);
    if (family == NetInet6) {
        if ((int)a[1] < 28)
            return wsa_name_error(NetFault);
        p = access_at(a[0], 28, R);
        unsigned scope = decode(p + 24, 4);
        if (scope > 0x0fffffff)
            return wsa_name_error(NetUnsupported);
        wsa_ip6_text(host, p + 8, scope);
        if (!scope && !decode(p + 8, 8) && !decode(p + 16, 7) && p[23] == 1)
            ptr = DNS_REVERSE6;
    } else if (family == NetInet) {
        u32 ip = __builtin_bswap32(decode(p + 4, 4));
        ip_format(host, ip);
        if (ip == NetLocalAddress)
            ptr = DNS_REVERSE;
    } else
        return wsa_name_error(NetFamily);
    ip_digits(service, __builtin_bswap16(decode(p + 2, 2)));
    if (a[2] && !(a[6] & 2)) {
        Message answer = {0};
        if (ptr && !dns_query_local(ptr, DnsTypePtr, 0, &answer))
            memcpy(host, "localhost", 10);
        else if (a[6] & 4)
            return wsa_name_error(NetNameMissing);
    }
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
