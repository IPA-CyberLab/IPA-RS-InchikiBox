#include "ipstrings.h"
#include "networkquery.h"
// DNSAPI allocates an independent result for each caller. Windows handles
// DNS records and DnsQueryConfig's LocalAlloc buffers differently.
static u32 dns_config(const u64 *a) {
    unsigned type = a[0], flags = a[1];
    if (a[3] || !a[5] || (flags & ~1u) || (flags && !a[4]))
        return 87;
    if (a[2])
        return 50;
    char text[StationLength + 1] = {0};
    if (type >= 12 && type <= 17)
        ip_station(text);
    else if (type > 2 && type != 6)
        return 50;
    int wide = type % 3 == 0;
    unsigned size = type == 6 ? 4 : (ip_length(text) + 1) * (wide ? 2 : 1);
    u32 capacity = flags ? 0 : load(a[5], 4);
    save(a[5], 4, size);
    u64 dest = a[4];
    if (flags) {
        save(dest, 8, 0);
        Block *b = allocate(size, LocalFixed);
        if (!b)
            return 8;
        dest = address_of(b);
        save(a[4], 8, dest);
    } else if (!dest || capacity < size)
        return 234;
    if (type == 6)
        save(dest, 4, 0); // IP4_ARRAY with zero DNS servers
    else
        ip_write_name(access_at(dest, size, W), wide, text);
    return 0;
}
// Hold only successful service replies in this process. Charge every
// lookup to the monotonic clock and expire a second early, since the
// service may round the remaining TTL up to a whole second. Explicit
// flags, including BYPASS_CACHE, always reach the service.
static u64 dns_valid[3];
static u32 dns_query_local(const char *name, u32 type, u32 flags, Message *m) {
    int cache = delegated_network() && (type == DnsTypeA || type == DnsTypePtr);
    u64 now = 0;
    if (cache) {
        m->op = Timestamp;
        now = rpc(m);
        if (!flags) {
            for (unsigned k = 0; k <= DnsPtr; ++k) {
                if ((k == DnsPtr) != (type == DnsTypePtr) || now >= dns_valid[k])
                    continue;
                char canon[sizeof DNS_REVERSE];
                dns_text(k, canon);
                if (!ip_label(name, canon))
                    continue;
                m->a = k;
                m->b = (dns_valid[k] - now + DNS_SECOND - 1) / DNS_SECOND;
                m->c = type;
                return 0;
            }
        }
    }
    m->op = ResolveDns;
    m->a = type;
    m->b = flags;
    m->n = ip_length(name) + 1;
    if (m->n > DnsNameLimit)
        return 123;
    memcpy(m->data, name, m->n);
    u32 status = rpc(m);
    if (!status && cache) {
        if (m->a > DnsPtr || m->c != type || (m->a == DnsPtr) != (type == DnsTypePtr) ||
            m->b > DnsLife)
            fail("invalid DNS service reply", m->a);
        if (!flags || flags == DnsBypass)
            dns_valid[m->a] = m->b > 1 ? now + (m->b - 1) * DNS_SECOND : 0;
    }
    return status;
}
static u32 dns_query_record(unsigned id, const u64 *a) {
    if (!a[4])
        return 87;
    save(a[4], 8, 0);
    if (!a[0] || a[5])
        return 87;
    if (a[3])
        return 50;
    unsigned encoding = id == ApiDnsQuery_W ? 1 : id == ApiDnsQuery_UTF8 ? 2 : 3;
    int wide = encoding == 1;
    char name[DnsNameLimit];
    if (!ip_read_name(a[0], wide, name, sizeof name))
        return DnsBadName;
    Message m = {0};
    u32 code = dns_query_local(name, (u16)a[1], a[2], &m);
    if (code)
        return code;
    int ptr = m.c == DnsTypePtr;
    dns_text(m.a, name);
    // Space for the fixed record and data union, followed by terminated
    // strings. The mutable pointers stored there never drive a free.
    unsigned owner_bytes = (ip_length(name) + 1) * (wide ? 2 : 1);
    unsigned target_bytes = ptr ? (wide ? 20 : 10) : 0;
    Block *record = allocate(128 + owner_bytes + target_bytes, DnsRecordList);
    if (!record)
        return 8;
    u64 base = address_of(record);
    u8 *p = pool + record->offset;
    encode(p + 8, 8, base + 128);
    encode(p + 16, 2, m.c);
    encode(p + 18, 2, ptr ? 8 : 4);
    encode(p + 20, 4, 1 | (encoding << 3));
    encode(p + 24, 4, m.b);
    ip_write_name(p + 128, wide, name);
    if (ptr) {
        encode(p + 32, 8, base + 128 + owner_bytes);
        ip_write_name(p + 128 + owner_bytes, wide, "localhost");
    } else
        encode(p + 32, 4, __builtin_bswap32(NetLocalAddress));
    save(a[4], 8, base);
    return 0;
}
static u32 dnsapi_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiDnsQueryConfig:
        return dns_config(a);
    case ApiDnsQuery_A:
    case ApiDnsQuery_W:
    case ApiDnsQuery_UTF8:
        return dns_query_record(id, a);
    case ApiDnsRecordListFree:
    case ApiDnsFree:
        if (a[0]) {
            Block *b = by_handle(a[0]);
            if ((u32)a[1] != 1 || !b || b->kind != DnsRecordList)
                fail("invalid DNS record list", a[0]);
            discard(b);
        }
        return 0;
    default:
        fail("unsupported DNS call", id);
    }
}
