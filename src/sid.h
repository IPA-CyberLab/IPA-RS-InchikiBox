// SID revision one uses a big-endian, six-byte authority followed by
// little-endian 32-bit subauthorities. Never import Linux UID/GID data.
enum { SidLimit = 15, SidBytes = 8 + 4 * SidLimit, SidInvalid = 1337, NoSidMapping = 1332 };
typedef struct {
    u8 data[SidBytes];
} GuestSid;
static unsigned sid_size(const GuestSid *s) {
    return 8 + 4 * s->data[1];
}
static void sid_begin(GuestSid *s, u64 authority) {
    *s = (GuestSid){0};
    s->data[0] = 1;
    for (unsigned i = 0; i < 6; i++)
        s->data[7 - i] = authority >> (8 * i);
}
static u64 sid_authority(const GuestSid *s) {
    u64 v = 0;
    for (unsigned i = 2; i < 8; i++)
        v = v * 256 + s->data[i];
    return v;
}
static int sid_add(GuestSid *s, u32 value) {
    if (s->data[1] >= SidLimit)
        return 0;
    encode(s->data + sid_size(s), 4, value);
    s->data[1]++;
    return 1;
}
static u32 sid_at(const GuestSid *s, unsigned i) {
    return decode(s->data + 8 + i * 4, 4);
}
static int sid_equal(const GuestSid *a, const GuestSid *b) {
    if (sid_size(a) != sid_size(b))
        return 0;
    for (unsigned i = 0; i < sid_size(a); i++)
        if (a->data[i] != b->data[i])
            return 0;
    return 1;
}
static int sid_fetch(u64 p, GuestSid *s) {
    if (!p || load(p, 1) != 1 || load(p + 1, 1) > SidLimit)
        return 0;
    unsigned n = 8 + 4 * load(p + 1, 1);
    memcpy(s->data, access_at(p, n, R), n);
    return 1;
}
static void sid_local_domain(GuestSid *s) {
    sid_begin(s, 5);
    sid_add(s, 21);
    // This is the public virtual machine identity, never a capability.
    sid_add(s, 0x49424f58);
    sid_add(s, (u32)volume_serial);
    sid_add(s, (u32)(volume_serial >> 32));
}
static int sid_known(u32 kind, const GuestSid *domain, GuestSid *out) {
    if (kind <= 2) {
        sid_begin(out, kind);
        return sid_add(out, 0);
    }
    if (kind >= 3 && kind <= 6) {
        sid_begin(out, 3);
        return sid_add(out, kind - 3);
    }
    if (kind >= 8 && kind <= 20) {
        static const u8 rids[] = {1, 2, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14};
        sid_begin(out, 5);
        return sid_add(out, rids[kind - 8]);
    }
    if (kind >= 22 && kind <= 24) {
        sid_begin(out, 5);
        return sid_add(out, kind - 4);
    }
    if (kind == 25 || (kind >= 26 && kind <= 37) || (kind >= 56 && kind <= 62) || kind == 64) {
        sid_begin(out, 5);
        sid_add(out, 32);
        if (kind == 25)
            return 1;
        if (kind == 62)
            return sid_add(out, 568);
        if (kind == 64)
            return sid_add(out, 569);
        return sid_add(out, kind <= 34   ? 544 + kind - 26
                            : kind <= 37 ? 554 + kind - 35
                                         : 557 + kind - 56);
    }
    if (kind >= 38 && kind <= 50) {
        static const u16 rid[] = {500, 501, 502, 512, 513, 514, 515, 516, 517, 518, 519, 520, 553};
        if (domain) {
            if (domain->data[1] != 4 || sid_authority(domain) != 5 || sid_at(domain, 0) != 21)
                return 0;
            *out = *domain;
        } else
            sid_local_domain(out);
        return sid_add(out, rid[kind - 38]);
    }
    if ((kind >= 65 && kind <= 69) || kind == 79) {
        sid_begin(out, 16);
        return sid_add(out, kind == 79 ? 8448 : (kind - 65) * 4096);
    }
    if (kind == 84) {
        sid_begin(out, 15);
        sid_add(out, 2);
        return sid_add(out, 1);
    }
    if (kind >= 85 && kind <= 94) {
        sid_begin(out, 15);
        sid_add(out, 3);
        return sid_add(out, kind - 84);
    }
    return 0;
}
static u64 sid_emit(const GuestSid *sid, u64 output, u64 length) {
    if (!length)
        return error(87);
    unsigned capacity = load(length, 4), n = sid_size(sid);
    save(length, 4, n);
    if (!output || capacity < n)
        return error(122);
    memcpy(access_at(output, n, W), sid->data, n);
    return 1;
}
static u64 sid_allocate(const void *bytes, unsigned size, u64 output, int kind) {
    if (!output)
        return error(87);
    access_at(output, 8, W);
    Block *block = allocate(size, kind);
    if (!block)
        return error(8);
    memcpy(access_at(block->handle, size, W), bytes, size);
    save(output, 8, block->handle);
    return 1;
}
static const struct {
    const char *alias;
    unsigned kind;
} sid_aliases[] = {
    {"WD", 1},  {"CO", 3},  {"CG", 4},  {"IU", 11}, {"SU", 12}, {"AN", 13}, {"PS", 16}, {"AU", 17},
    {"SY", 22}, {"LS", 23}, {"NS", 24}, {"BA", 26}, {"BU", 27}, {"BG", 28}, {"PU", 29}, {"AO", 30},
    {"SO", 31}, {"PO", 32}, {"BO", 33}, {"RE", 34}, {"RD", 36}, {"NO", 37}, {"LA", 38}, {"LG", 39},
    {"DA", 41}, {"DU", 42}, {"DG", 43}, {"DC", 44}, {"DD", 45}, {"CA", 46}, {"SA", 47}, {"EA", 48},
    {"PA", 49}, {"LW", 66}, {"ME", 67}, {"HI", 68}, {"SI", 69}};
static int sid_parse(const u16 *text, unsigned n, GuestSid *sid) {
    if (n == 2) {
        for (unsigned i = 0; i < sizeof sid_aliases / sizeof *sid_aliases; i++)
            if (text[0] == sid_aliases[i].alias[0] && text[1] == sid_aliases[i].alias[1])
                return sid_known(sid_aliases[i].kind, 0, sid);
        return 0;
    }
    if (n < 5 || (text[0] != 'S' && text[0] != 's') || text[1] != '-' || text[2] != '1' ||
        text[3] != '-')
        return 0;
    unsigned i = 4, index = 0;
    for (;;) {
        unsigned base = 10;
        if (i + 1 < n && text[i] == '0' && (text[i + 1] == 'x' || text[i + 1] == 'X')) {
            base = 16;
            i += 2;
        }
        unsigned first = i;
        u64 value = 0, limit = index ? 0xfffffffful : 0xfffffffffffful;
        while (i < n && text[i] != '-') {
            unsigned c = text[i++];
            unsigned digit = c >= '0' && c <= '9'   ? c - '0'
                             : c >= 'a' && c <= 'f' ? c - 'a' + 10
                             : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                                    : 16;
            if (digit >= base || value > (limit - digit) / base)
                return 0;
            value = value * base + digit;
        }
        if (i == first)
            return 0;
        if (!index)
            sid_begin(sid, value);
        else if (!sid_add(sid, value))
            return 0;
        if (i == n)
            return 1;
        i++;
        index++;
    }
}
static unsigned sid_string(const GuestSid *s, u16 *out) {
    unsigned n = 0;
    out[n++] = 'S';
    out[n++] = '-';
    out[n++] = '1';
    for (unsigned i = 0; i <= s->data[1]; i++) {
        u64 value = i ? sid_at(s, i - 1) : sid_authority(s);
        out[n++] = '-';
        if (value > 0xfffffffful) {
            out[n++] = '0';
            out[n++] = 'x';
            for (unsigned j = 0; j < 12; j++)
                out[n++] = u"0123456789abcdef"[value >> (44 - 4 * j) & 15];
        } else {
            u16 digits[10];
            unsigned used = 0;
            do {
                digits[used++] = '0' + value % 10;
                value /= 10;
            } while (value);
            while (used)
                out[n++] = digits[--used];
        }
    }
    out[n] = 0;
    return n;
}
// The account directory is virtual, read-only and tied to this volume.
// No domain controller, peer machine or Linux account is consulted.
typedef struct {
    unsigned kind, use;
    const u16 *name, *domain;
} GuestAccount;
static const GuestAccount account_directory[] = {{39, 1, GUEST_LOGIN, 0},
                                                 {1, 5, u"Everyone", u""},
                                                 {11, 5, u"INTERACTIVE", u"NT AUTHORITY"},
                                                 {12, 5, u"SERVICE", u"NT AUTHORITY"},
                                                 {13, 5, u"ANONYMOUS LOGON", u"NT AUTHORITY"},
                                                 {17, 5, u"Authenticated Users", u"NT AUTHORITY"},
                                                 {22, 5, u"SYSTEM", u"NT AUTHORITY"},
                                                 {23, 5, u"LOCAL SERVICE", u"NT AUTHORITY"},
                                                 {24, 5, u"NETWORK SERVICE", u"NT AUTHORITY"},
                                                 {26, 4, u"Administrators", u"BUILTIN"},
                                                 {27, 4, u"Users", u"BUILTIN"},
                                                 {28, 4, u"Guests", u"BUILTIN"},
                                                 {36, 4, u"Remote Desktop Users", u"BUILTIN"}};
static unsigned account_length(const u16 *p) {
    unsigned n = 0;
    while (p[n])
        n++;
    return n;
}
static int account_equal(const u16 *p, unsigned n, const u16 *q) {
    if (n != account_length(q))
        return 0;
    for (unsigned i = 0; i < n; i++)
        if (nls_case(p[i], 1) != nls_case(q[i], 1))
            return 0;
    return 1;
}
static int account_local(const u16 *text, unsigned n, const u16 *host) {
    if (n >= 2 && text[0] == '\\' && text[1] == '\\') {
        text += 2;
        n -= 2;
    }
    return !n || account_equal(text, n, u".") || account_equal(text, n, host);
}
static int account_named(const GuestAccount *r, const u16 *station, const u16 *name, unsigned n) {
    unsigned i = 0;
    while (i < n && name[i] != '\\')
        i++;
    if (i == n)
        return account_equal(name, n, r->name);
    if (!i)
        return 0;
    const u16 *domain = r->domain ? r->domain : station;
    if (!account_equal(name, i, domain) && (r->domain || !account_equal(name, i, u".")))
        return 0;
    return account_equal(name + i + 1, n - i - 1, r->name);
}
static u64 account_lookup(int by_name, const u64 *a) {
    if (!a[1] || !a[3] || !a[5] || !a[6])
        return error(87);
    u16 station[StationLength + 1], text[256];
    station_name(station);
    u64 p = a[0];
    unsigned bytes = 0;
    if (p) {
        if (!guest_text(&p, 1, (u8 *)text, sizeof text, &bytes))
            return 0;
        if (!account_local(text, bytes / 2, station))
            return error(50);
    }
    GuestSid supplied, sid;
    unsigned n = 0;
    if (by_name) {
        p = a[1];
        if (!guest_text(&p, 1, (u8 *)text, sizeof text, &bytes))
            return 0;
        n = bytes / 2;
    } else if (!sid_fetch(a[1], &supplied))
        return error(SidInvalid);
    for (unsigned i = 0; i < sizeof account_directory / sizeof *account_directory; i++) {
        const GuestAccount *r = account_directory + i;
        const u16 *domain = r->domain ? r->domain : station;
        if (!sid_known(r->kind, 0, &sid))
            return error(50);
        if (by_name) {
            if (!account_named(r, station, text, n))
                continue;
        } else if (!sid_equal(&supplied, &sid))
            continue;
        unsigned name = by_name ? sid_size(&sid) : account_length(r->name);
        unsigned d = account_length(domain);
        unsigned cap = load(a[3], 4), dcap = load(a[5], 4);
        access_at(a[3], 4, W);
        access_at(a[5], 4, W);
        if (!a[2] || !a[4] || cap < name + !by_name || dcap <= d) {
            save(a[3], 4, name + !by_name);
            save(a[5], 4, d + 1);
            return error(122);
        }
        unsigned output = by_name ? name : 2 * (name + 1);
        u8 *target = access_at(a[2], output, W), *scope = access_at(a[4], 2 * (d + 1), W);
        access_at(a[6], 4, W);
        memcpy(target, by_name ? sid.data : (const u8 *)r->name, output);
        memcpy(scope, domain, 2 * (d + 1));
        // On a successful LookupAccountNameW cbSid remains the caller's
        // capacity. LookupAccountSidW returns the written character count.
        if (!by_name)
            save(a[3], 4, name);
        save(a[5], 4, d);
        save(a[6], 4, r->use);
        return 1;
    }
    return error(NoSidMapping);
}
static u64 sid_api(unsigned id, const u64 *a) {
    GuestSid sid = {0}, second = {0};
    if (id == ApiLookupAccountNameW || id == ApiLookupAccountSidW)
        return account_lookup(id == ApiLookupAccountNameW, a);
    if (id == ApiGetSidLengthRequired)
        return 8 + 4 * (u8)a[0];
    if (id == ApiCreateWellKnownSid) {
        if (a[1] && !sid_fetch(a[1], &second))
            return error(SidInvalid);
        if (!sid_known(a[0], a[1] ? &second : 0, &sid))
            return error(87);
        return sid_emit(&sid, a[2], a[3]);
    }
    if (id == ApiInitializeSid || id == ApiAllocateAndInitializeSid) {
        int init = id == ApiInitializeSid;
        u64 authority = a[init ? 1 : 0];
        unsigned n = (u8)a[init ? 2 : 1];
        if (!authority || n > (init ? SidLimit : 8))
            return error(87);
        sid.data[0] = 1;
        memcpy(sid.data + 2, access_at(authority, 6, R), 6);
        if (init) {
            sid.data[1] = n;
            if (!a[0])
                return error(87);
            memcpy(access_at(a[0], sid_size(&sid), W), sid.data, 8);
            return 1;
        }
        for (unsigned i = 0; i < n; i++)
            sid_add(&sid, a[i + 2]);
        return sid_allocate(sid.data, sid_size(&sid), a[10], SidAllocation);
    }
    if (id == ApiFreeSid) {
        Block *b = by_handle(a[0]);
        if (!b || b->kind != SidAllocation) {
            error(6);
            return a[0];
        }
        discard(b);
        return 0;
    }
    if (id == ApiConvertStringSidToSidW) {
        u16 input[192];
        unsigned bytes;
        u64 p = a[0];
        if (!guest_text(&p, 1, (u8 *)input, sizeof input, &bytes))
            return 0;
        if (!sid_parse(input, bytes / 2, &sid))
            return error(SidInvalid);
        return sid_allocate(sid.data, sid_size(&sid), a[1], LocalFixed);
    }
    if (id == ApiCopySid) {
        if (!sid_fetch(a[2], &sid))
            return error(SidInvalid);
        if ((u32)a[0] < sid_size(&sid))
            return error(122);
        if (!a[1])
            return error(87);
        memcpy(access_at(a[1], sid_size(&sid), W), sid.data, sid_size(&sid));
        return 1;
    }
    int valid = sid_fetch(a[0], &sid);
    if (id == ApiIsValidSid)
        return valid;
    if (!valid)
        return error(SidInvalid);
    switch (id) {
    case ApiGetLengthSid:
        return sid_size(&sid);
    case ApiGetSidSubAuthority:
        if ((u32)a[1] >= sid.data[1])
            return error(87);
        return a[0] + 8 + 4 * (u32)a[1];
    case ApiGetSidSubAuthorityCount:
        return a[0] + 1;
    case ApiGetSidIdentifierAuthority:
        return a[0] + 2;
    case ApiEqualSid:
        if (!sid_fetch(a[1], &second))
            return error(SidInvalid);
        return sid_equal(&sid, &second);
    case ApiIsWellKnownSid: {
        u32 kind = a[1];
        if (kind >= 38 && kind <= 50 && sid.data[1] == 5) {
            GuestSid domain = sid;
            domain.data[1]--;
            return sid_known(kind, &domain, &second) && sid_equal(&sid, &second);
        }
        return sid_known(kind, 0, &second) && sid_equal(&sid, &second);
    }
    case ApiConvertSidToStringSidW: {
        u16 out[192];
        unsigned units = sid_string(&sid, out);
        return sid_allocate(out, 2 * (units + 1), a[1], LocalFixed);
    }
    default:
        fail("unknown SID call", id);
    }
}
