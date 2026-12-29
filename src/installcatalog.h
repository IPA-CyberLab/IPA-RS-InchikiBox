// One ephemeral service catalog for a claimed package request. Its
// handles have distinct kinds and are never controller handles. Guest
// access masks apply to this catalog alone. It exposes the launcher's
// five records and reads live status, never saved or host services.
static int install_catalog;
enum {
    CatalogManager = 256,
    CatalogItem,
    ManagerAccess = 0xf003f,
    ServiceAccess = 0xf01ff
};
// Mapping is object-specific. Maximum access is limited to the local
// catalog, never to a real service handle or to the security log.
static int catalog_mask(u32 requested, int manager, u32 *mapped) {
    const u32 all = manager ? ManagerAccess : ServiceAccess;
    const u32 specific = requested & ~0xf2000000u;
    if (specific & ~all)
        return 0;
    u32 granted = specific;
    if (requested & 0x80000000u)
        granted |= manager ? 0x20014 : 0x2008d;
    if (requested & 0x40000000u)
        granted |= manager ? 0x20022 : 0x20002;
    if (requested & 0x20000000u)
        granted |= manager ? 0x20009 : 0x20170;
    if (requested & (0x10000000u | 0x02000000u))
        granted |= all;
    *mapped = granted | !!manager;
    return 1;
}
static unsigned catalog_handle(Message *m, unsigned kind, unsigned rights) {
    unsigned slot = sc_slot();
    if (slot == OpenCount)
        return 4;
    m->value = sc_assign(1, slot, kind, rights);
    return 0;
}
static unsigned catalog_request(Message *m, unsigned n) {
    if (!split_network || !install_service || !install_slices || service_clients() != install_participants())
        return 5;
    u32 rights;
    if (m->op == ScManager) {
        if (n || m->b || m->view)
            return 87;
        if (!catalog_mask(m->a, 1, &rights))
            return 5;
        return catalog_handle(m, CatalogManager, rights);
    }
    if (m->op != ScOpen && m->op != ScClose && m->op != ScConfig && m->op != ScQuery)
        return 5;
    ScHandle *h = sc_handle(1, m->value);
    if (!h || h->kind < CatalogManager || h->kind >= CatalogItem + SharedServices)
        return 6;
    if (m->op == ScClose) {
        if (n || m->a || m->b || m->view)
            return 87;
        h->kind = 0;
        m->value = 1;
        return 0;
    }
    if (m->op == ScOpen) {
        if (h->kind != CatalogManager)
            return 6;
        if (!(h->access & 1) || !catalog_mask(m->a, 0, &rights))
            return 5;
        if (n != m->b || !n || n > 2 * NameUnits || m->view)
            return 87;
        Message arg = {.n = n};
        memcpy(arg.data, m->data, n);
        Name name = {0};
        if (!parse_name(&name, &arg, 0))
            return 123;
        unsigned index = group_index(&name);
        if (index >= service_group.count)
            return 1060;
        return catalog_handle(m, CatalogItem + index, rights);
    }
    unsigned index = h->kind - CatalogItem;
    if (index >= service_group.count)
        return 6;
    // Construct a temporary, strictly read-only selector. Do not forward
    // the catalog handle, access mask or request token to the controller.
    ScHandle read = {.owner = 1, .kind = GroupHandle + index,
                     .access = h->access & (ScQueryAccess | ScQueryStatus)};
    if (m->op == ScQuery) {
        if (m->a || m->b || m->view)
            return 87;
        int defer = 0;
        return group_action(&read, m, n, &defer);
    }
    if (m->view == ReadUnknown && !n && !m->b)
        return (read.access & ScQueryAccess) ? 50 : 5;
    if (n || m->b || (m->view && m->view != ServiceDescription && !sc_number_view(m->view)))
        return 5;
    unsigned token = m->c;
    m->c = 0;
    unsigned status = m->view ? sc_extra(&read, m, n) : sc_config_reply(&read, m, n);
    m->c = token;
    return status;
}
