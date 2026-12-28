// Small offline ADSI WinNT provider. Every bind and every membership
// change is resolved in the session's directory, including the server name.
enum {
    AdsBadPath = 0x80005000u,
    AdsNoComputer = 0x80005003u,
    AdsMissing = 0x80005004u,
    AdsUnsupported = 0x80005006u,
    AdsInvalid = 0x80005007u
};
static unsigned ads_key(const GuestAccount *entry) {
    const LocalIdentity *row = account_data(entry);
    return row ? row->rid : entry->kind;
}
static u32 ads_parse(u64 p, int string, const GuestAccount **result) {
    u16 path[192], host[StationLength + 1];
    unsigned bytes, at = 8;
    if (string) {
        bytes = automation_bytes(p);
        if (!p || bytes > sizeof path || (bytes & 1))
            return AdsBadPath;
        memcpy(path, access_at(p, bytes, R), bytes);
    } else if (!p || !guest_text(&p, 1, (u8 *)path, sizeof path, &bytes))
        return AdsBadPath;
    unsigned n = bytes / 2;
    if (n <= at || !account_equal(path, at, u"WinNT://"))
        return AdsBadPath;
    unsigned start = at;
    while (at < n && path[at] != '/')
        at++;
    station_name(host);
    if (at == start || at == n)
        return AdsBadPath;
    if (!account_equal(path + start, at - start, host) &&
        !account_equal(path + start, at - start, u"."))
        return AdsNoComputer;
    start = ++at;
    while (at < n && path[at] != ',') {
        if (path[at] == '/' || path[at] == '\\' || path[at] < 32)
            return AdsBadPath;
        at++;
    }
    if (start == at)
        return AdsBadPath;
    unsigned use = 0;
    if (at < n) {
        if (account_equal(path + at + 1, n - at - 1, u"user"))
            use = 1;
        else if (account_equal(path + at + 1, n - at - 1, u"group"))
            use = 4;
        else
            return AdsMissing;
    }
    for (unsigned i = 0; i < AllAccounts; i++) {
        const GuestAccount *r = account_at(i);
        if (r && (r->use == 1 || r->use == 4) && (!use || r->use == use) &&
            account_equal(path + start, at - start, r->name)) {
            *result = r;
            return 0;
        }
    }
    return AdsMissing;
}
static u32 directory_api(unsigned api, const u64 *a) {
    if (api != ApiADsGetObject)
        return ComNotImplemented;
    if (!a[1] || !a[2])
        return ComPointer;
    save(a[2], 8, 0);
    u32 kind, qualifier;
    if (!com_apartment(&kind, &qualifier))
        return ComNotInitialized;
    account_snapshot();
    const GuestAccount *entry;
    u32 status = ads_parse(a[0], 0, &entry);
    if (status)
        return status;
    status = com_offer(entry->use == 4 ? AdsGroupKind : AdsUserKind, a[1], a[2]);
    if (!status) {
        unsigned index = (load(a[2], 8) - COM_OBJECTS) / 8;
        if (index >= ComObjectCount)
            fail("ADSI binding", index);
        com_objects[index].principal = ads_key(entry);
    }
    return status;
}
static u32 ads_text(const GuestAccount *r, unsigned property, u64 out, int variant) {
    const LocalIdentity *row = account_data(r);
    const u16 *value;
    u16 path[8 + StationLength + 1 + NameUnits] = u"WinNT://";
    if (!out)
        return ComPointer;
    switch (property) {
    case 7:
        value = r->name;
        break;
    case 8:
        value = r->use == 4 ? u"Group" : u"User";
        break;
    case 10:
    case 11:
        station_name(path + 8);
        if (property == 10) {
            path[8 + StationLength] = '/';
            unsigned n = account_length(r->name);
            if (n >= NameUnits)
                return AdsInvalid;
            memcpy(path + 9 + StationLength, r->name, 2 * (n + 1));
        }
        value = path;
        break;
    case 20:
        value = row ? row->remark.ch : u"";
        break;
    case 26:
        if (r->use != 1)
            return AdsUnsupported;
        value = row ? row->full.ch : r->name;
        break;
    default:
        return AdsUnsupported;
    }
    unsigned bytes = 2 * account_length(value);
    access_at(out, variant ? VariantSize : 8, W);
    u64 bstr = automation_alloc(0, bytes);
    if (!bstr)
        return ComNoMemory;
    if (bytes)
        memcpy(access_at(bstr, bytes, W), value, bytes);
    if (variant) {
        u8 *v = access_at(out, VariantSize, W);
        memset(v, 0, VariantSize);
        encode(v, 2, TypeBstr);
        encode(v + 8, 8, bstr);
    } else
        save(out, 8, bstr);
    return 0;
}
static unsigned ads_field(u64 name, int bstr) {
    u16 key[32];
    unsigned n;
    if (!name)
        return 0;
    if (bstr) {
        n = automation_bytes(name);
        if (!n || n > sizeof key || (n & 1))
            return 0;
        memcpy(key, access_at(name, n, R), n);
    } else if (!guest_text(&name, 1, (u8 *)key, sizeof key, &n))
        return 0;
    static const struct {
        const u16 *name;
        unsigned id;
    } fields[] = {{u"Name", 7},    {u"Class", 8},        {u"ADsPath", 10},
                  {u"Parent", 11}, {u"Description", 20}, {u"FullName", 26}};
    for (unsigned i = 0; i < sizeof fields / sizeof *fields; i++)
        if (account_equal(key, n / 2, fields[i].name))
            return fields[i].id;
    return 0;
}
static u32 ads_dispatch(const GuestAccount *r, unsigned slot, const u64 *a) {
    if (slot == 3) {
        if (!a[1])
            return ComPointer;
        save(a[1], 4, 0); // No type library is supplied by this provider.
        return 0;
    }
    if (slot == 4)
        return 0x8002000bu;
    u64 riid = a[slot == 5 ? 1 : 2];
    if (!riid || load(riid, 8) || load(riid + 8, 8))
        return 0x80020001u;
    if (slot == 5) {
        if (!a[2] || (u32)a[3] != 1 || !a[5])
            return ComArgument;
        unsigned id = ads_field(load(a[2], 8), 0);
        save(a[5], 4, id ? id : ~0u);
        return id ? 0 : 0x80020006u;
    }
    if ((u16)a[4] != 2 || !a[6])
        return 0x80020003u;
    if (!a[5] || load(a[5] + 16, 4) || load(a[5] + 20, 4))
        return 0x8002000eu;
    u32 status = ads_text(r, (u32)a[1], a[6], 1);
    return status == AdsUnsupported ? 0x80020003u : status;
}
static u32 ads_membership(const GuestAccount *group, unsigned slot, const u64 *a) {
    const GuestAccount *user;
    u32 status = ads_parse(a[1], 1, &user);
    if (status)
        return status;
    if (user->use != 1)
        return com_from_win32(InvalidMember);
    if (slot == 23) {
        if (!a[2])
            return ComPointer;
        save(a[2], 2, net_member(user, group) ? 0xffff : 0);
        return 0;
    }
    Message m = {.op = IdentityCatalog,
                 .n = CatalogField,
                 .a = slot == 24 ? AliasInsert : AliasErase,
                 .b = alias_bit(user),
                 .c = visible_revision};
    unsigned n = account_length(group->name);
    if (n >= NameUnits)
        return AdsBadPath;
    memcpy(m.data, group->name, 2 * n);
    status = rpc(&m);
    return status ? com_from_win32(status) : 0;
}
static u32 ads_method(const ComObject *o, unsigned slot, const u64 *a) {
    account_snapshot();
    const GuestAccount *r = 0;
    for (unsigned i = 0; i < AllAccounts; i++) {
        const GuestAccount *item = account_at(i);
        if (item && ads_key(item) == o->principal) {
            r = item;
            break;
        }
    }
    // Match on the non-reusable RID. Recreating the same name must not
    // rebind an interface held by another process in the session.
    if (!r)
        return AdsMissing;
    if (slot <= 6)
        return ads_dispatch(r, slot, a);
    if ((slot >= 7 && slot <= 12) || slot == 20)
        return ads_text(r, slot, a[1], 0);
    if (slot == 13)
        return 0; // GetInfo refreshed and resolved the live entry above.
    if (slot == 15) {
        unsigned field = ads_field(a[1], 1);
        return field ? ads_text(r, field, a[2], 1) : AdsInvalid;
    }
    if (slot >= 23 && slot <= 25 && o->kind == AdsGroupKind)
        return ads_membership(r, slot, a);
    return ComNotImplemented;
}
