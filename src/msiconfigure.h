// This profile supports a complete, silent, local removal. Other states
// need source selection and UI semantics that are not implemented here.
static u32 msi_configure(unsigned id, const u64 *a) {
    int wide = id == ApiMsiConfigureProductW || id == ApiMsiConfigureProductExW;
    int extended = id == ApiMsiConfigureProductExW || id == ApiMsiConfigureProductExA;
    u32 state = a[2];
    Name key = {0};
    if (!msi_read_product_guid(a[0], wide, &key) || state < 1 || state > 5)
        return 87;
    if (state != 2 || borrowed_package || msi_ui.text.handler || msi_ui.record.handler ||
        msi_ui_level != 2)
        return 50;
    if (extended && a[3]) {
        unsigned n;
        if (msi_read_text(a[3], wide, &n))
            return 87;
        if (n && !msi_same((MsiText){msi.scratch, n}, MSI_LITERAL("REMOVE=ALL")))
            return 50;
    }
    ProductRecord record;
    u32 status = msi_registered(&record);
    if (status)
        return status;
    if (!same_name(record.fields + ProductId, &key))
        return 1605;
    if (!removal_package[0])
        return 1625;
    Message m = {.op = RemoveApplication, .n = 2 * 38};
    for (unsigned i = 0; i < 38; ++i)
        encode(m.data + i * 2, 2, key.ch[i]);
    return rpc(&m);
}
