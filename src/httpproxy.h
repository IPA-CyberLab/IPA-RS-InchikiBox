#include "networkquery.h"
// The user's proxy profile is read through the existing guest HKCU IPC.
// Never read the host environment or make a resolver request to Linux.
static void http_reg_name(Message *m, const u16 *value) {
    for (unsigned i = 0; value[i]; ++i) {
        if (i + 1 == NameUnits)
            fail("internal proxy registry name", i);
        encode(m->data + 2 * i, 2, value[i]);
        m->n = m->b = 2 * (i + 1);
    }
}
static u32 http_read_setting(u64 key, const u16 *name, u32 *enabled, u64 *text) {
    Message value = {.op = QueryValue, .value = key, .a = ValueBytes, .c = 1};
    http_reg_name(&value, name);
    u32 code = rpc(&value);
    if (code)
        return code == 2 ? 0 : code;
    if (enabled) {
        if (value.a != 4 || value.n != 4)
            return 13;
        *enabled = !!decode(value.data, 4);
    } else {
        if (value.a != 1 || value.n % 2)
            return 13;
        unsigned n = 0;
        while (n < value.n && decode(value.data + n, 2))
            n += 2;
        if (n) {
            Block *copy = allocate(n + 2, GlobalFixed);
            if (!copy)
                return 8;
            memcpy(pool + copy->offset, value.data, n);
            *text = address_of(copy);
        }
    }
    return 0;
}
static u64 http_user_proxy(u64 out) {
    if (!out)
        return error(87);
    u8 *p = access_at(out, 32, W);
    Message open = {.op = OpenKey, .value = USER_HIVE, .a = KeyQuery};
    http_reg_name(&open, u"Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings");
    u32 code = rpc(&open);
    if (code)
        return error(code);
    u64 key = open.a;
    u32 enabled = 0;
    u64 items[3] = {0};
    code = http_read_setting(key, u"ProxyEnable", &enabled, 0);
    if (!code)
        code = http_read_setting(key, u"AutoConfigURL", 0, items);
    if (!code && enabled)
        code = http_read_setting(key, u"ProxyServer", 0, items + 1);
    if (!code && enabled && items[1])
        code = http_read_setting(key, u"ProxyOverride", 0, items + 2);
    Message close = {.op = CloseKey, .value = key};
    if (rpc(&close))
        fail("proxy settings key cleanup", key);
    if (code) {
        for (unsigned i = 0; i < 3; i++)
            if (items[i])
                discard(by_handle(items[i]));
        return error(code);
    }
    // No per-connection autodetect settings are provisioned.
    memset(p, 0, 32);
    for (unsigned i = 0; i < 3; ++i)
        encode(p + 8 + 8 * i, 8, items[i]);
    return 1;
}
static u32 http_discover(u32 flags) {
    if (!flags || flags & ~3u)
        return 87;
    if (delegated_network()) {
        u32 discovered;
        u32 code = network_query(ProxyPort, flags, 0, &discovered);
        return code ? code : 50; // a PAC evaluator is not available
    }
    // The loopback interface has no DHCP lease or option 252. Lookup is
    // restricted to this session's DNS service with no suffix search.
    if (flags & 2) {
        Message query = {0};
        u32 result = dns_query_local("wpad", DnsTypeA, 0, &query);
        if (!result)
            return 50; // fetching and interpreting PAC is not implemented
        if (result != DnsNoData && result != DnsOffline && result != DnsMissing)
            return 12004;
    }
    return 12180; // ERROR_WINHTTP_AUTODETECTION_FAILED
}
static u64 http_find_proxy(const u64 *a) {
    if (!a[1] || !a[2] || !a[3])
        return error(87);
    HttpUrl url = {0};
    u32 code = http_parse_url(&url, a[1], 0, 1);
    if (code)
        return error(code);
    const u8 *opts = access_at(a[2], 32, R);
    u32 flags = decode(opts, 4), detect = decode(opts + 4, 4);
    u64 pac = decode(opts + 8, 8);
    if (!flags || decode(opts + 16, 8) || decode(opts + 24, 4) || !!(flags & 2) != !!pac)
        return error(87);
    if (flags & ~3u)
        return error(50);
    if (flags & 1) {
        code = http_discover(detect);
        if (code != 12180 || !pac)
            return error(code);
    }
    if (!pac)
        return error(87);
    HttpUrl config = {0};
    code = http_parse_url(&config, pac, 0, 1);
    return error(code ? code : 50); // no arbitrary script execution
}
