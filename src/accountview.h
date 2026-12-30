// Workers take one consistent snapshot per API call. The pointers in
// GuestAccount refer only to worker-local memory, never to broker data.
enum { DynamicBase = 0x10000, AllAccounts = FixedAccounts + DirectorySlots };
static LocalIdentity visible_accounts[DirectorySlots];
static GuestAccount visible_rows[DirectorySlots];
static u32 visible_revision;
static void account_snapshot(void) {
    // No other profile can create an identity. In particular, do not add
    // an IPC operation to the restricted installer worker's allow list.
    if (!service_mode || device_mode || persistent_service || network_services || system_services ||
        machine_install() || service_group.count || driver_worker)
        return;
    Message m = {.op = IdentityCatalog, .a = DirectoryList};
    if (rpc(&m) || m.n != DirectoryBytes || !m.c)
        fail("account directory snapshot", m.n);
    visible_revision = m.c;
    for (unsigned i = 0; i < DirectorySlots; i++) {
        LocalIdentity *r = visible_accounts + i;
        const u8 *p = m.data + i * DirectoryRowBytes;
        *r = (LocalIdentity){0};
        visible_rows[i] = (GuestAccount){0};
        r->rid = decode(p + 3 * CatalogField, 4);
        if (!r->rid)
            continue;
        r->use = decode(p + 3 * CatalogField + 4, 4);
        r->flags = decode(p + 3 * CatalogField + 8, 4);
        r->links = decode(p + 3 * CatalogField + 12, 4);
        if (r->rid < DirectoryFirstRid || (r->use != 1 && r->use != 4) ||
            !identity_label(&r->label, p) || !catalog_field(&r->remark, p + CatalogField, 1) ||
            !catalog_field(&r->full, p + 2 * CatalogField, 1))
            fail("account directory entry", i);
        if ((r->use == 1 && (!disabled_flags(r->flags) || r->links)) ||
            (r->use == 4 && (r->flags || (r->links & ~(AliasGuest * 2u - 1)))))
            fail("account directory attributes", i);
        visible_rows[i] = (GuestAccount){DynamicBase + i, r->use, r->label.ch, 0};
    }
}
static const GuestAccount *account_at(unsigned index) {
    if (index < FixedAccounts)
        return account_directory + index;
    unsigned slot = index - FixedAccounts;
    return slot < DirectorySlots && visible_accounts[slot].rid ? visible_rows + slot : 0;
}
static const LocalIdentity *account_data(const GuestAccount *r) {
    unsigned slot = r->kind - DynamicBase;
    return slot < DirectorySlots ? visible_accounts + slot : 0;
}
static int account_sid(const GuestAccount *r, GuestSid *sid) {
    const LocalIdentity *s = account_data(r);
    if (!s)
        return sid_known(r->kind, 0, sid);
    sid_local_domain(sid);
    return sid_add(sid, s->rid);
}
