// One session service. Store only canonical Win64 ACL bytes. Neither a
// self-relative offset nor a worker SID is treated as the caller identity.
enum { ScAclBytes = 384, ScAuditLimit = 16, ScObjectAll = 0xf01ff };
typedef struct {
    u16 dacl, sacl;
    u8 data[ScAclBytes];
} ScProtection;
static int sc_acl_check(const u8 *p, unsigned size, int audit) {
    if (size < 8 || size > ScAclBytes || p[0] != 2 || p[1] || decode(p + 2, 2) != size ||
        decode(p + 6, 2))
        return 0;
    unsigned entries = decode(p + 4, 2);
    p += 8;
    size -= 8;
    for (unsigned i = 0; i < entries; ++i) {
        if (size < 16)
            return 0;
        unsigned n = decode(p + 2, 2);
        if (n > size || n < 16 || p[8] != 1 || p[9] > SidLimit || n != 16u + 4u * p[9] ||
            (decode(p + 4, 4) & ~ScObjectAll) || decode(p + 10, 6) == (3ul << 40))
            return 0;
        if (audit ? (p[0] != 2 || !(p[1] & 0xc0) || (p[1] & 0x3f)) : (p[0] > 1 || p[1]))
            return 0;
        p += n;
        size -= n;
    }
    return !size;
}
static int sc_acl_valid(const u8 *p, unsigned dacl, unsigned sacl) {
    return dacl <= ScAclBytes && sacl <= ScAclBytes - dacl && sc_acl_check(p, dacl, 0) &&
           (!sacl || sc_acl_check(p + dacl, sacl, 1));
}
static int sc_trustee(const u8 *p) {
    GuestSid trustee = {0}, user;
    // Validated at both ingress and volume restoration.
    memcpy(trustee.data, p + 8, decode(p + 2, 2) - 8);
    sid_known(39, 0, &user);
    return sid_equal(&trustee, &user) || token_member(&trustee);
}
typedef struct {
    unsigned actor, requested, matched, status;
} ScAccessEvent;
static ScAccessEvent sc_events[ScAuditLimit];
static unsigned sc_event_count;
static int sc_permits(const ScProtection *acl, unsigned actor, u32 rights) {
    if (!acl->dacl)
        return 1;
    const u8 *p = acl->data + 8;
    u32 remaining = rights;
    for (unsigned i = 0; remaining && i < decode(acl->data + 4, 2); ++i, p += decode(p + 2, 2)) {
        u32 bits = remaining & decode(p + 4, 4);
        if (bits && sc_trustee(p)) {
            if (p[0])
                break;
            remaining &= ~bits;
        }
    }
    if (acl->sacl) {
        const u8 *audit = acl->data + acl->dacl;
        p = audit + 8;
        u32 matched = 0;
        for (unsigned i = 0; i < decode(audit + 4, 2); ++i, p += decode(p + 2, 2))
            if ((p[1] & (remaining ? 128 : 64)) && sc_trustee(p))
                matched |= rights & decode(p + 4, 4);
        if (matched)
            sc_events[sc_event_count++ % ScAuditLimit] =
                (ScAccessEvent){actor, rights, matched, remaining ? 5u : 0u};
    }
    return !remaining;
}
