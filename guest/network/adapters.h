typedef union {
    Q alignment;
    B bytes[4096];
} Buffer;
// Only directly connected prefixes are present in this guest session.
static Buffer routes;
static D route6(const Request *r, Reply *out) {
    if (r->argument)
        return 1003; // this profile has no scoped IPv6 interfaces
    D length = sizeof routes;
    Adapter *first = (Adapter *)routes.bytes;
    D code = GetAdaptersAddresses(23, 0, 0, first, &length);
    if (code)
        return code;
    D best = 0;
    for (Adapter *p = first; p; p = p->next) {
        if (p->status != 1 || !p->index6)
            continue;
        for (Unicast *u = p->unicast; u; u = u->next) {
            if (u->length < 57 || !u->addr || u->bytes != 28 || u->addr[0] != 23 ||
                u->addr[1] || u->dad != 4 || !u->bits || u->bits > 128 || u->bits <= best)
                continue;
            D i = 0;
            for (; i < u->bits; i++) {
                B diff = u->addr[8 + i / 8] ^ (B)r->name[i / 8];
                if (diff & (128u >> (i % 8)))
                    break;
            }
            if (i == u->bits) {
                best = i;
                out->value = p->index6;
            }
        }
    }
    return best ? 0 : 1003;
}
// The IPv4 table contains connected routes in this profile. Never infer
// an external default route from the presence of a loopback address.
static Addresses table;
static D route(const Request *r, Reply *out) {
    if (r->flags == 23 && r->bytes == 16)
        return route6(r, out);
    if (r->flags || r->bytes)
        return 87;
    D length = sizeof table;
    D code = GetIpAddrTable(&table, &length, 0);
    if (code)
        return code;
    if (table.count > 64)
        return 13;
    D best = 0;
    for (unsigned i = 0; i < table.count; i++) {
        Address *row = &table.rows[i];
        if (((row->address ^ r->argument) & row->mask) || (row->flags & 0x40))
            continue;
        D mask = __builtin_bswap32(row->mask);
        if (!out->value || mask > best) {
            best = mask;
            out->value = row->index;
        }
    }
    return out->value ? 0 : 1003;
}
static Buffer adapters[2];
static D read_adapters(unsigned index, Adapter **first) {
    D bytes = sizeof(Buffer);
    *first = (Adapter *)adapters[index].bytes;
    return GetAdaptersAddresses(2, 0, 0, *first, &bytes);
}
static D profile(const Request *r, Reply *out) {
    Adapter *first;
    D code = read_adapters(0, &first);
    if (code)
        return code;
    int found = 0;
    out->value = 1; // no connectivity beyond this machine
    for (Adapter *p = first; p; p = p->next) {
        if (r->flags && p->index != r->argument)
            continue;
        found = 1;
        if (p->type != 24 && p->status == 1 && p->unicast)
            out->value = 2; // local, Internet access has not been measured
    }
    return found || !r->flags ? 0 : 1168;
}
static D discover(const Request *r, Reply *out) {
    D methods = r->argument;
    if (!methods || methods & ~3u)
        return 87;
    if (methods & 1) {
        Adapter *first;
        D code = read_adapters(1, &first);
        if (code)
            return 12004;
        for (Adapter *p = first; p; p = p->next)
            if (p->status == 1 && p->type != 24 && (p->flags & 4))
                return 50; // No DHCP option 252 support yet.
    }
    if (methods & 2) {
        Record *answer = 0;
        D code = DnsQuery_A("wpad", 1, 0, 0, &answer, 0);
        if (!code) {
            out->value = answer->type == 1 && answer->data.address != 0;
            DnsFree(answer, 1);
            if (out->value)
                return 0;
        } else if (code != 9852 && code != 9501 && code != 9003)
            return 12004;
    }
    return 12180;
}
