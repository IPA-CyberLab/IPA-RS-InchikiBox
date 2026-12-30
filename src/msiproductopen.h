// Registration and reopen use exactly the same columns. The package
// code lives in summary property 9, not in the Property table.
static MsiText msi_product_value(MsiSession *s, MsiData *db, unsigned field) {
    static const MsiText keys[ProductFields] = {
        MSI_LITERAL("ProductCode"),    MSI_LITERAL("UpgradeCode"),     {0},
        MSI_LITERAL("ProductVersion"), MSI_LITERAL("ProductLanguage"), MSI_LITERAL("ProductName"),
        MSI_LITERAL("Manufacturer")};
    return field == ProductPackage ? db->summary.field[9].text : msi_get(s, keys[field]);
}
// A product is a read-only snapshot. It cannot be used as an installation
// session, an action's borrowed package, or a caller-chosen cache path.
static MsiSession *msi_product_session(u32 token) {
    MsiObject *o = msi_lookup(token);
    return o && o->kind == MsiProduct ? msi_sessions + o->count : 0;
}
static u32 msi_open_product(u64 code, u64 out, int wide) {
    Name filter = {0};
    if (!out || !msi_read_product_code(code, wide, &filter))
        return 87;
    // A braced code of the right length with bad digits or delimiters cannot match a
    // registered code. Never pass it into the registration parser.
    if (!product_guid(&filter))
        return 1605;
    unsigned slot;
    u32 status = msi_free_session(out, &slot);
    if (status)
        return status;
    ProductRecord record;
    status = msi_registered(&record);
    if (status)
        return status;
    if (!same_name(record.fields + ProductId, &filter))
        return 1605;
    unsigned index;
    status = msi_acquire_local_book(&product_cache, &index, 1);
    if (status)
        return status == 1619 ? 1612 : status == MsiInvalid ? 1610 : status;
    MsiSession *s = msi_sessions + slot;
    s->index = index;
    s->restricted = 1;
    MsiData *db = msi_books + index;
    status = msi_load_properties(s, db);
    for (unsigned i = 0; !status && i < ProductFields; i++)
        if (!msi_product_match(&record, i, msi_product_value(s, db, i)))
            status = 1610;
    return msi_publish_session(slot, MsiProduct, out, status == MsiInvalid ? 1610 : status);
}
static u32 msi_get_product_property(const u64 *a, int wide) {
    MsiSession *s = msi_product_session(a[0]);
    if (!s)
        return 6;
    if (!a[1] || (a[2] && !a[3]))
        return 87;
    unsigned n;
    u32 status = msi_read_text(a[1], wide, &n);
    if (status || n > MsiPropertyName)
        return status ? status : 87;
    MsiText value = msi_get(s, (MsiText){msi.scratch, n});
    if (!a[3])
        return 0;
    return msi_copy_text(value.s, value.n, wide, a[2], a[3]);
}
