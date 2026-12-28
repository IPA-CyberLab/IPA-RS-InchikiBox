// Win64 TRUSTEE_W and EXPLICIT_ACCESS_W have 32 and 48 bytes. Their
// pointers are valid inside a specific guest only. The ACL is a value.
enum { TrusteeLength = 32, ExplicitLength = 48, ExplicitLimit = 128 };
typedef struct {
    GuestSid who;
    u32 mask;
    u8 type, flags;
} AccessRule;
typedef struct {
    AccessRule rule[ExplicitLimit];
    unsigned count, revision;
} DiscretionaryList;
static void trustee_write(u8 *out, u32 form, u64 value) {
    memset(out, 0, TrusteeLength);
    encode(out + 12, 4, form);
    encode(out + 24, 8, value);
}
static void explicit_write(u8 *out, unsigned mask, unsigned mode, unsigned inheritance,
                           unsigned form, u64 p) {
    encode(out, 4, mask);
    encode(out + 4, 4, mode);
    encode(out + 8, 4, inheritance);
    encode(out + 12, 4, 0);
    trustee_write(out + 16, form, p);
}
static u32 trustee_sid(const u8 *entry, GuestSid *out) {
    if (decode(entry, 8) || decode(entry + 8, 4))
        return 50;
    u32 form = decode(entry + 12, 4);
    u64 p = decode(entry + 24, 8);
    if (!p)
        return 87;
    if (form == 0) {
        unsigned n = security_sid(p);
        if (!n)
            return SidInvalid;
        memcpy(out->data, security_read(p, n), n);
        return 0;
    }
    if (form != 1)
        return 50;
    u16 name[256], station[StationLength + 1];
    unsigned bytes;
    if (!guest_text(&p, 1, (u8 *)name, sizeof name, &bytes))
        return last_error;
    unsigned n = bytes / 2;
    station_name(station);
    account_snapshot();
    for (unsigned i = 0; i < AllAccounts; i++) {
        const GuestAccount *r = account_at(i);
        if (!r)
            continue;
        if (account_named(r, station, name, n))
            return account_sid(r, out) ? 0 : 50;
    }
    return NoSidMapping;
}
// Check the complete original ACL. Unsupported entries must never be
// dropped by a conversion, even if a request touches another trustee.
static u32 discretionary_read(u64 p, DiscretionaryList *list) {
    GuestAcl info;
    u32 status = acl_read(p, &info);
    if (status)
        return status;
    if (info.entries > ExplicitLimit)
        return 50;
    list->count = info.entries;
    list->revision = info.revision;
    const u8 *b = security_read(p, info.size);
    unsigned offset = 8;
    for (unsigned i = 0; i < info.entries; i++) {
        const u8 *ace = b + offset;
        unsigned n = decode(ace + 2, 2);
        if (ace[0] > 1 || (ace[1] & ~31u))
            return 50;
        AccessRule *r = &list->rule[i];
        *r = (AccessRule){.mask = decode(ace + 4, 4), .type = ace[0], .flags = ace[1]};
        memcpy(r->who.data, ace + 8, n - 8);
        offset += n;
    }
    return 0;
}
static u32 explicit_entries(const u64 *a) {
    if (!a[1] || !a[2] || security_overlap(a[1], 4, a[2], 8))
        return 87;
    DiscretionaryList list;
    u32 status = discretionary_read(a[0], &list);
    if (status)
        return status;
    access_at(a[1], 4, W);
    access_at(a[2], 8, W);
    if (!list.count) {
        save(a[1], 4, 0);
        save(a[2], 8, 0);
        return 0;
    }
    unsigned offset = ExplicitLength * list.count, total = offset;
    for (unsigned i = 0; i < list.count; i++)
        total += sid_size(&list.rule[i].who);
    Block *block = allocate(total, LocalFixed);
    if (!block)
        return 8;
    u8 *dest = access_at(block->handle, total, W);
    for (unsigned i = 0; i < list.count; i++) {
        const AccessRule *r = list.rule + i;
        explicit_write(dest + i * ExplicitLength, r->mask, r->type ? 3 : 1, r->flags, 0,
                       block->handle + offset);
        unsigned n = sid_size(&r->who);
        memcpy(dest + offset, r->who.data, n);
        offset += n;
    }
    save(a[1], 4, list.count);
    save(a[2], 8, block->handle);
    return 0;
}
static u32 discretionary_publish(const DiscretionaryList *list, u64 result) {
    unsigned size = 8;
    for (unsigned i = 0; i < list->count; i++)
        size += 8 + sid_size(&list->rule[i].who);
    access_at(result, 8, W);
    Block *block = allocate(size, LocalFixed);
    if (!block)
        return 8;
    u8 *out = access_at(block->handle, size, W);
    encode(out, 8, list->revision | (size << 16) | ((u64)list->count << 32));
    unsigned offset = 8;
    for (unsigned i = 0; i < list->count; i++) {
        const AccessRule *r = list->rule + i;
        unsigned n = sid_size(&r->who);
        u8 *item = out + offset;
        item[0] = r->type;
        item[1] = r->flags;
        encode(item + 2, 2, n + 8);
        encode(item + 4, 4, r->mask);
        memcpy(item + 8, r->who.data, n);
        offset += 8 + n;
    }
    save(result, 8, block->handle);
    return 0;
}
// Edit a private copy. Preserve unrelated order, and never turn inherited
// entries into explicit grants. New deny ACEs precede new allow ACEs.
static u32 discretionary_merge(DiscretionaryList *list, const u8 *item) {
    u32 mode = decode(item + 4, 4), flags = decode(item + 8, 4), mask = decode(item, 4);
    if (mode < 1 || mode > 4 || (flags & ~15u))
        return 50;
    AccessRule entry = {.mask = mask, .type = mode == 3, .flags = flags};
    u32 status = trustee_sid(item + 16, &entry.who);
    if (status)
        return status;
    unsigned kept = 0;
    for (unsigned i = 0; i < list->count; i++) {
        AccessRule r = list->rule[i];
        if (!(r.flags & 16) && sid_equal(&r.who, &entry.who)) {
            if (mode == 2 || (mode == 4 && !r.type))
                continue;
            if ((mode == 1 || mode == 3) && r.flags == flags) {
                if (r.type == entry.type) {
                    entry.mask |= r.mask;
                    continue;
                }
                r.mask &= ~mask;
                if (!r.mask)
                    continue;
            }
        }
        list->rule[kept++] = r;
    }
    list->count = kept;
    if (mode == 4)
        return 0;
    if (kept == ExplicitLimit)
        return 50;
    unsigned index = 0;
    if (!entry.type)
        while (index < kept && list->rule[index].type && !(list->rule[index].flags & 16))
            index++;
    memmove(list->rule + index + 1, list->rule + index, (kept - index) * sizeof entry);
    list->rule[index] = entry;
    list->count++;
    return 0;
}
static u32 set_entries(const u64 *a) {
    unsigned n = (u32)a[0];
    if (!a[3] || (!a[1] && n))
        return 87;
    if (n > ExplicitLimit)
        return 50;
    DiscretionaryList list;
    list.count = 0;
    list.revision = 2;
    if (a[2]) {
        u32 status = discretionary_read(a[2], &list);
        if (status)
            return status;
    }
    if (n) {
        const u8 *entries = security_read(a[1], n * ExplicitLength);
        if (!entries)
            return 87;
        for (unsigned i = 0; i < n; i++) {
            u32 status = discretionary_merge(&list, entries + i * ExplicitLength);
            if (status)
                return status;
        }
    }
    return discretionary_publish(&list, a[3]);
}
static u64 trustee_api(unsigned id, const u64 *a) {
    if (id == ApiGetExplicitEntriesFromAclW)
        return explicit_entries(a);
    if (id == ApiSetEntriesInAclW)
        return set_entries(a);
    if (!a[0])
        return error(87);
    switch (id) {
    case ApiBuildTrusteeWithSidW:
    case ApiBuildTrusteeWithNameW:
        trustee_write(access_at(a[0], TrusteeLength, W), id == ApiBuildTrusteeWithNameW, a[1]);
        return 0;
    case ApiBuildExplicitAccessWithNameW:
        explicit_write(access_at(a[0], ExplicitLength, W), a[2], a[3], a[4], 1, a[1]);
        return 0;
    case ApiGetTrusteeFormW:
        return load(a[0] + 12, 4);
    case ApiGetTrusteeTypeW:
        return load(a[0] + 16, 4);
    case ApiGetTrusteeNameW:
        return load(a[0] + 24, 8);
    case ApiGetMultipleTrusteeW:
        return load(a[0], 8);
    case ApiGetMultipleTrusteeOperationW:
        return load(a[0] + 8, 4);
    default:
        return error(50);
    }
}
