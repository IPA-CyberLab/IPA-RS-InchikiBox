// One declarative InstallServices row, using a component's installed
// KeyPath. The service's binary is never started during the transaction.
static int msi_literal_service_name(MsiText s) {
    if (!s.n || s.n >= NameUnits)
        return 0;
    for (unsigned i = 0; i < s.n; i++)
        if (s.s[i] == '[' || s.s[i] == ']' || s.s[i] < 32)
            return 0;
    return 1;
}
static u32 msi_install_services(MsiPlan *p) {
    MsiTable *t = msi_table(p->db, MSI_LITERAL("ServiceInstall"));
    if (!msi_columns(
            t,
            "ServiceInstall Name DisplayName ServiceType StartType ErrorControl LoadOrderGroup "
            "Dependencies StartName Password Arguments Component_ Description",
            0x38, 1) ||
        t->rows != 1)
        return 50;
    for (unsigned i = 3; i <= 5; i++)
        if (t->columns[i].width != 4)
            return 50;
    for (unsigned i = 6; i <= 12; i++)
        if (i != 11 && msi_raw(t, 0, i))
            return 50;
    if (msi_int(t, 0, 3) != ServiceOwn || msi_int(t, 0, 4) != 2 || msi_int(t, 0, 5) != 1)
        return 50;
    MsiText key = msi_field(p, t, 0, 1);
    MsiText display = msi_field(p, t, 0, 2);
    if (!display.n)
        display = key;
    if (!msi_literal_service_name(key) || !msi_literal_service_name(display))
        return 50;
    unsigned owner = msi_raw(t, 0, 11);
    unsigned component = msi_row_key(p->components, owner);
    if (component == p->components->rows || !(p->enabled & (1u << component)))
        return 1603;
    unsigned file = msi_row_key(p->files, msi_raw(p->components, component, 5));
    unsigned folder = msi_row_key(p->dirs, msi_raw(p->components, component, 2));
    if (folder == p->dirs->rows || !p->folders[folder].include || file == p->files->rows ||
        msi_raw(p->files, file, 1) != owner)
        return 1603;
    Name image = p->folders[folder].target;
    if (!msi_leaf(&image, msi_field(p, p->files, file, 2), 0))
        return 1603;
    // Revalidate all three names and the referenced file in the broker.
    Message *m = &p->batch;
    unsigned a = 2 * key.n, b = 2 * display.n, c = 2 * units(&image);
    if (8 + a + b + c > FileBytes - m->n)
        return 1603;
    u8 *h = m->data + m->n;
    encode(h, 2, a);
    encode(h + 2, 2, b);
    encode(h + 4, 2, c);
    encode(h + 6, 2, msi_int(t, 0, 4));
    memcpy(h + 8, key.s, a);
    memcpy(h + 8 + a, display.s, b);
    memcpy(h + 8 + a + b, image.ch, c);
    m->service_bytes = 8 + a + b + c;
    m->n += m->service_bytes;
    return 0;
}
