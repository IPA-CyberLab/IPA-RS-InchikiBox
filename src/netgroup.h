// LOCALGROUP_MEMBERS_INFO_0 and _3 are arrays of guest pointers, including
// for the ARM64 ABI. Turn the entire array into one versioned broker request.
static unsigned alias_bit(const GuestAccount *r) {
    if (r->use != 1)
        return 0;
    if (r->kind == 39)
        return AliasGuest;
    unsigned slot = r->kind - DynamicBase;
    return slot < DirectorySlots ? 1u << slot : 0;
}
static u32 net_principal(u64 p, int by_name, u32 *bit) {
    u16 text[256], host[StationLength + 1];
    unsigned n = 0;
    GuestSid supplied;
    if (!p)
        return 87;
    if (by_name) {
        station_name(host);
        if (!guest_text(&p, 1, (u8 *)text, sizeof text, &n))
            return last_error;
    } else if (!sid_fetch(p, &supplied))
        return SidInvalid;
    for (unsigned i = 0; i < AllAccounts; i++) {
        const GuestAccount *r = account_at(i);
        if (!r)
            continue;
        if (by_name) {
            if (!account_named(r, host, text, n / 2))
                continue;
        } else {
            GuestSid sid;
            if (!account_sid(r, &sid) || !sid_equal(&supplied, &sid))
                continue;
        }
        *bit = alias_bit(r);
        return *bit ? 0 : InvalidMember;
    }
    return MissingMember;
}
static u32 net_group_edit(unsigned id, const u64 *a) {
    Message m = {.op = IdentityCatalog, .n = CatalogField};
    u64 name = a[1], text = 0;
    if (id == ApiNetLocalGroupAdd) {
        unsigned level = (u32)a[1];
        if (level > 1)
            return NetLevel;
        if (!a[2])
            return 87;
        access_at(a[2], level ? 16 : 8, R);
        name = load(a[2], 8);
        if (!name)
            return net_parameter(a[3], 1);
        if (level)
            text = load(a[2] + 8, 8);
        m.a = AliasCreate;
        m.n = 2 * CatalogField;
    } else if (id == ApiNetLocalGroupDel)
        m.a = AliasRemove;
    else if (id == ApiNetLocalGroupSetInfo) {
        unsigned level = (u32)a[2];
        if (level && level != 1002)
            return NetLevel;
        if (!a[3])
            return 87;
        text = load(a[3], 8);
        if (!level && !text)
            return net_parameter(a[4], 1);
        m.a = level ? AliasComment : AliasRename;
        m.n = 2 * CatalogField;
    } else if (id == ApiNetGroupAddUser || id == ApiNetGroupDelUser) {
        if (!a[2])
            return 87;
        text = a[2];
        m.a = id == ApiNetGroupAddUser ? GlobalInsert : GlobalErase;
        m.n = 2 * CatalogField;
    } else if (id == ApiNetLocalGroupAddMembers || id == ApiNetLocalGroupDelMembers) {
        u32 level = (u32)a[2], count = (u32)a[4];
        if (level && level != 3)
            return NetLevel;
        if (!count || count > DirectorySlots + 1 || !a[3])
            return 87;
        access_at(a[3], 8 * count, R);
        m.a = id == ApiNetLocalGroupAddMembers ? AliasInsert : AliasErase;
        account_snapshot();
        m.c = visible_revision;
        for (unsigned i = 0; i < count; i++) {
            u32 bit;
            u32 status = net_principal(load(a[3] + 8 * i, 8), level == 3, &bit);
            if (status)
                return status;
            if (m.b & bit)
                return m.a == AliasInsert ? InAlias : NotInAlias;
            m.b |= bit;
        }
    } else
        return 50;
    u32 status = catalog_text(name, m.data, 0);
    if (!status && text)
        status = catalog_text(text, m.data + CatalogField, 1);
    if (status)
        return status;
    return rpc(&m);
}
