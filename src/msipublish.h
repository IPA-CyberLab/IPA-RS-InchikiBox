// Only the fresh per-machine profile with local features is publishable.
// RegisterProduct writes the product and the original database. Feature
// links in the same generation make that product visible after commit.
static u32 msi_publish_product(MsiPlan *p) {
    MsiSession *s = p->session;
    if (!p->publish_features || !p->clients || !s->cost_features || s->cost_step != CostDone ||
        !msi_guid(msi_get(s, MSI_LITERAL("ProductCode"))) ||
        !msi_same(msi_get(s, MSI_LITERAL("ALLUSERS")), MSI_LITERAL("1")))
        return 50;
    return 0;
}
// RemoveExistingProducts is safe to fold into the final commit only if
// there are no product codes to uninstall. Validate Upgrade and all
// ActionProperty values again after the final immediate setters.
static u32 msi_empty_removal(MsiPlan *p) {
    ProductRecord record;
    u32 status = msi_registered(&record);
    if (status != 1605)
        return status ? status : 50;
    status = msi_related_products(p->session, 0);
    if (status)
        return status;
    MsiTable *t = msi_table(p->db, MSI_LITERAL("Upgrade"));
    for (unsigned i = 0; i < t->rows; ++i) {
        MsiText property = msi_field(p, t, i, 6);
        if (msi_get(p->session, property).n)
            return 50;
    }
    return 0;
}
