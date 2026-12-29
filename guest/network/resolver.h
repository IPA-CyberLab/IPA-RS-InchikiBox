// One thread owns all entries. The raw session resolver is also used for
// misses. Never accept records from a caller or a host-side cache file.
typedef struct {
    Q expires;
    D key, type;
    char name[256];
} Cached;
static Cached cache[8];
static unsigned replace;
static B lower(B c) {
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}
static int same(const char *a, const char *b) {
    for (D i = 0; i < 256; i++) {
        if (lower(a[i]) != lower(b[i]))
            return 0;
        if (!a[i])
            return 1;
    }
    return 0;
}
static int is_loopback6(const B *address) {
    for (D i = 0; i < 15; ++i)
        if (address[i])
            return 0;
    return address[15] == 1;
}
static D resolve(const Request *r, Reply *out) {
    if (r->bytes < 2 || r->bytes > 255 || r->name[r->bytes - 1])
        return 123;
    Q now = GetTickCount64();
    if (!(r->flags & ~16u)) {
        for (unsigned i = 0; i < 8; ++i) {
            const Cached *e = cache + i;
            if (e->expires > now && e->type == r->argument && same(e->name, r->name)) {
                out->value = e->key;
                out->detail = (e->expires - now + 999) / 1000;
                return 0;
            }
        }
    }
    Record *record = 0;
    D code = DnsQuery_A(r->name, r->argument, r->flags, 0, &record, 0);
    if (code)
        return code;
    if (record->next || !record->name)
        code = 13;
    else if (record->type == 1 && record->length == 4 && record->data.address == 0x0100007f)
        out->value = same(record->name, "localhost") ? 0 : 1;
    else if (record->type == 28 && record->length == 16 && is_loopback6(record->data.ip6))
        out->value = same(record->name, "localhost") ? 3 : 4;
    else if (record->type == 12 && record->length == 8 && same(record->data.host, "localhost"))
        out->value = same(record->name, "1.0.0.127.in-addr.arpa") ? 2 : 5;
    else
        code = 13;
    out->detail = record->ttl;
    DnsFree(record, 1);
    if (!code && out->detail && !(r->flags & ~24u)) {
        // Refresh existing records when bypassing the cache.
        unsigned slot = 8;
        for (unsigned i = 0; i < 8; i++) {
            if (cache[i].type == r->argument && same(cache[i].name, r->name)) {
                slot = i;
                break;
            }
        }
        if (slot == 8)
            slot = replace++ % 8;
        Cached *entry = cache + slot;
        entry->type = r->argument;
        entry->key = out->value;
        entry->expires = now + 1000ull * out->detail;
        for (D i = 0; i < r->bytes; i++)
            entry->name[i] = r->name[i];
    }
    return code;
}
