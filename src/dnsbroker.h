#include "iplocal.h"
// Only the broker owns this cache. Its six authoritative RRsets are
// derived from the session's volume label and the loopback interface.
// There is no upstream server, host search list, or guest cache insertion.
enum {
    DnsTypeA = 1,
    DnsTypePtr = 12,
    DnsTypeAaaa = 28,
    DnsTypeAny = 255,
    DnsBypass = 8,
    DnsCacheOnly = 16,
    DnsSkipLocal = 32,
    DnsWire = 256,
    DnsLife = 60,
    DnsNameLimit = 255,
    DnsMissing = 9003,
    DnsNoData = 9501,
    DnsBadName = 9560,
    DnsOffline = 9852
};
#define DNS_REVERSE "1.0.0.127.in-addr.arpa"
#define DNS_REVERSE6 "1.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.ip6.arpa"
#define DNS_SECOND 1000000000ul
static void dns_seed(DnsCache *cache, u64 now) {
    for (unsigned i = 0; i < DnsKeys; i++)
        cache->until[i] = now + DnsLife * DNS_SECOND;
}
static void dns_text(unsigned key, char *name) {
    if (key == DnsStation || key == DnsStation6)
        ip_station(name);
    else if (key == DnsLocal || key == DnsLocal6)
        memcpy(name, "localhost", 10);
    else if (key == DnsPtr6)
        memcpy(name, DNS_REVERSE6, sizeof DNS_REVERSE6);
    else
        memcpy(name, DNS_REVERSE, sizeof DNS_REVERSE);
}
static unsigned dns_record_type(unsigned key) {
    if (key == DnsPtr || key == DnsPtr6)
        return DnsTypePtr;
    return key == DnsLocal6 || key == DnsStation6 ? DnsTypeAaaa : DnsTypeA;
}
static int dns_key_matches(unsigned key, const char *name) {
    if (key >= DnsKeys)
        return 0;
    char canon[sizeof DNS_REVERSE6];
    dns_text(key, canon);
    return ip_label(name, canon);
}
// Input is a bounded, terminated byte string. Only the canonical indices,
// type and TTL are returned. Never echo a path, a pointer, or resolver data.
static u32 dns_lookup(DnsCache *cache, Message *m, u64 now) {
    u32 type = m->a, flags = m->b;
    if (m->n < 2 || m->n > DnsNameLimit || m->data[m->n - 1])
        return 123;
    if (type != DnsTypeA && type != DnsTypePtr && type != DnsTypeAaaa && type != DnsTypeAny)
        return 50;
    if (flags & ~(0x1ffu | 0x1800u))
        return 50;
    if ((flags & DnsCacheOnly) && (flags & (DnsWire | DnsBypass)))
        return 87;
    if (flags & DnsWire)
        return DnsOffline;
    unsigned length = 0, last = 0;
    for (unsigned i = 0; i + 1 < m->n; ++i) {
        u8 c = m->data[i];
        if (c == '.') {
            if (!length)
                return 123;
            length = 0;
            if (i + 2 < m->n)
                last = i + 1;
        } else {
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                  c == '-' || c == '_'))
                return DnsBadName;
            if (++length > 63)
                return 123;
        }
    }
    if (length && m->n > 254)
        return 123;
    const char *name = (const char *)m->data;
    unsigned key;
    char station[StationLength + 1];
    ip_station(station);
    if (ip_label(name, "localhost"))
        key = type == DnsTypeAaaa ? DnsLocal6 : DnsLocal;
    else if (ip_label(name, DNS_REVERSE))
        key = DnsPtr;
    else if (ip_label(name, DNS_REVERSE6))
        key = DnsPtr6;
    else if (ip_label(name, station))
        key = type == DnsTypeAaaa ? DnsStation6 : DnsStation;
    else if (ip_label(name + last, "invalid"))
        return DnsMissing;
    else
        return (flags & DnsCacheOnly) ? DnsNoData : DnsOffline;
    if ((key == DnsStation || key == DnsStation6) && (flags & DnsSkipLocal))
        return DnsNoData;
    unsigned record_type = dns_record_type(key);
    if (type != DnsTypeAny && type != record_type)
        return DnsNoData;
    if (now >= cache->until[key] || (flags & DnsBypass)) {
        if (flags & DnsCacheOnly)
            return DnsNoData;
        cache->until[key] = now + DnsLife * DNS_SECOND;
    }
    m->a = key;
    m->b = (cache->until[key] - now + DNS_SECOND - 1) / DNS_SECOND;
    m->c = record_type;
    return 0;
}
static void dns_request(DnsCache *cache, Message *m, u64 now) {
    m->value = dns_lookup(cache, m, now);
    if (m->value)
        m->a = m->b = m->c = 0;
    m->n = 0;
}
