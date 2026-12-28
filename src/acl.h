// Win64 ACL editing. The structures contain guest addresses only. Validate
// every entry before editing so a bad tail cannot partially change the list.
enum { AclInvalid = 1336, DescriptorInvalid = 1338, BadRevision = 1305, BadFormat = 1361 };
typedef struct {
    unsigned size, entries, used, revision;
} GuestAcl;
static int security_overlap(u64 a, unsigned na, u64 b, unsigned nb) {
    return na && nb && (a <= b ? b - a < na : a - b < nb);
}
static const u8 *security_read(u64 p, unsigned size) {
    if (!p || !size || p + size < p)
        return 0;
    return resolve_address(p, size, R, OptionalRead);
}
static unsigned sid_extent(const u8 *sid, unsigned remaining) {
    if (remaining < 8 || sid[0] != 1 || sid[1] > SidLimit)
        return 0;
    unsigned n = 8 + 4 * sid[1];
    return n <= remaining ? n : 0;
}
static unsigned security_sid(u64 p) {
    const u8 *s = security_read(p, 8);
    if (!s || s[0] != 1 || s[1] > SidLimit)
        return 0;
    unsigned n = 8 + 4 * s[1];
    return security_read(p, n) ? n : 0;
}
// Only non-object ACEs have a SID immediately following the access mask.
static u32 ace_size(const u8 *ace, unsigned remaining, unsigned *result) {
    if (remaining < 4)
        return AclInvalid;
    unsigned n = decode(ace + 2, 2);
    if (n < 16 || n > remaining || (n & 3))
        return AclInvalid;
    if (ace[0] > 2 && ace[0] != 17)
        return 50;
    if (sid_extent(ace + 8, n - 8) != n - 8)
        return AclInvalid;
    *result = n;
    return 0;
}
static u32 acl_read(u64 p, GuestAcl *info) {
    const u8 *b = security_read(p, 8);
    if (!b || (b[0] != 2 && b[0] != 4))
        return AclInvalid;
    *info = (GuestAcl){
        .size = decode(b + 2, 2), .entries = decode(b + 4, 2), .revision = b[0], .used = 8};
    if (info->size < 8 || (info->size & 3) || info->entries > (info->size - 8) / 16)
        return AclInvalid;
    b = security_read(p, info->size);
    if (!b)
        return AclInvalid;
    for (unsigned i = 0; i < info->entries; i++) {
        unsigned n;
        u32 status = ace_size(b + info->used, info->size - info->used, &n);
        if (status)
            return status;
        info->used += n;
    }
    return 0;
}
static unsigned acl_position(const u8 *b, unsigned index) {
    unsigned pos = 8;
    for (unsigned i = 0; i < index; i++)
        pos += decode(b + pos + 2, 2);
    return pos;
}
static u32 acl_insert(u64 p, const GuestAcl *acl, unsigned revision, unsigned index,
                      const u8 *items, unsigned length, unsigned count) {
    if (revision != 2 && revision != 4)
        return BadRevision;
    if (length > acl->size - acl->used)
        return 1344; // ERROR_ALLOTTED_SPACE_EXCEEDED
    if (index > acl->entries)
        index = acl->entries;
    u8 *dst = access_at(p, acl->size, W);
    unsigned offset = acl_position(dst, index);
    memmove(dst + offset + length, dst + offset, acl->used - offset);
    memcpy(dst + offset, items, length);
    encode(dst + 4, 2, acl->entries + count);
    if (revision > acl->revision)
        dst[0] = revision;
    return 0;
}
static u64 acl_api(unsigned id, const u64 *a) {
    u64 p = a[0];
    if (id == ApiInitializeAcl) {
        unsigned size = (u32)a[1], revision = (u32)a[2];
        if (revision != 2 && revision != 4)
            return error(BadRevision);
        if (!p || size < 8 || size > 65535 || (size & 3))
            return error(87);
        u8 *b = access_at(p, size, W);
        encode(b, 8, revision | (size << 16));
        return 1;
    }
    GuestAcl info;
    u32 status = acl_read(p, &info);
    if (id == ApiIsValidAcl)
        return !status;
    if (status)
        return error(status);
    unsigned index = (u32)a[1];
    if (id == ApiGetAclInformation) {
        unsigned kind = (u32)a[3], length = kind == 1 ? 4 : 12;
        if (!a[1] || (kind != 1 && kind != 2))
            return error(87);
        if ((u32)a[2] < length)
            return error(122);
        u8 *b = access_at(a[1], length, W);
        if (kind == 1)
            encode(b, 4, info.revision);
        else {
            encode(b, 4, info.entries);
            encode(b + 4, 4, info.used);
            encode(b + 8, 4, info.size - info.used);
        }
        return 1;
    }
    if (id == ApiGetAce || id == ApiDeleteAce) {
        if (index >= info.entries)
            return error(87);
        const u8 *b = security_read(p, info.size);
        unsigned pos = acl_position(b, index);
        if (id == ApiGetAce) {
            if (!a[2])
                return error(87);
            save(a[2], 8, p + pos);
        } else {
            unsigned n = decode(b + pos + 2, 2);
            u8 *w = access_at(p, info.size, W);
            memmove(w + pos, w + pos + n, info.used - pos - n);
            encode(w + 4, 2, info.entries - 1);
        }
        return 1;
    }
    if (id == ApiAddAce) {
        unsigned size = (u32)a[4];
        if (size > 65535 || !size || security_overlap(p, info.size, a[3], size))
            return error(87);
        const u8 *items = security_read(a[3], size);
        if (!items)
            return error(AclInvalid);
        unsigned count = 0;
        for (unsigned off = 0; off < size; count++) {
            unsigned n;
            status = ace_size(items + off, size - off, &n);
            if (status)
                return error(status);
            off += n;
        }
        status = acl_insert(p, &info, index, (u32)a[2], items, size, count);
    } else {
        int deny = id == ApiAddAccessDeniedAce || id == ApiAddAccessDeniedAceEx;
        int ex = id == ApiAddAccessDeniedAceEx || id == ApiAddAccessAllowedAceEx;
        if (!deny && id != ApiAddAccessAllowedAce && id != ApiAddAccessAllowedAceEx)
            return error(50);
        unsigned flags = ex ? (u32)a[2] : 0;
        if (flags & ~31u)
            return error(87);
        u64 sid = a[3 + ex];
        unsigned n = security_sid(sid);
        if (!n)
            return error(SidInvalid);
        u8 entry[8 + SidBytes] = {(u8)deny, (u8)flags};
        encode(entry + 2, 2, 8 + n);
        encode(entry + 4, 4, a[2 + ex]);
        memcpy(entry + 8, security_read(sid, n), n);
        status = acl_insert(p, &info, index, info.entries, entry, n + 8, 1);
    }
    return status ? error(status) : 1;
}
