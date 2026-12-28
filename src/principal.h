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
// A process-local, non-elevated primary token. The broker checks all
// token handles and rights. No guest identifier grants Linux authority.
static const unsigned token_groups[] = {1, 2, 11, 28, 67};
enum { Memberships = sizeof token_groups / sizeof token_groups[0] };
static int token_member(const GuestSid *requested) {
    GuestSid sid;
    for (unsigned i = 0; i < Memberships; i++) {
        if (token_groups[i] == 67)
            continue; // mandatory label, not a group grant
        if (sid_known(token_groups[i], 0, &sid) && sid_equal(&sid, requested))
            return 1;
    }
    return 0;
}
