// A key in Icon never resolves a Binary stream or grants image loading
// permissions. Both object tables use their own literal stream prefix.
static u32 msi_object_source(MsiData *db, MsiText key, int icon, unsigned *source,
                             unsigned *size) {
    *source = *size = 0;
    if (!msi_external || db != msi_books + MsiBooks)
        return 50;
    MsiTable *t = msi_table(db, icon ? MSI_LITERAL("Icon") : MSI_LITERAL("Binary"));
    if (!t)
        return 2;
    u32 status = msi_catalog_load(msi_external, db, t);
    if (status)
        return status;
    unsigned i = 0;
    while (i < t->rows && !msi_same(db->strings[msi_raw(t, i, 0)], key))
        i++;
    if (i == t->rows)
        return 2;
    MsiText prefix = icon ? MSI_LITERAL("Icon.") : MSI_LITERAL("Binary.");
    u16 full[62], encoded[31];
    if (key.n > 62 - prefix.n)
        return 206;
    memcpy(full, prefix.s, 2 * prefix.n);
    memcpy(full + prefix.n, key.s, 2 * key.n);
    unsigned n = msi_encoded((MsiText){full, prefix.n + key.n}, encoded, 0);
    if (!n)
        return 206;
    status = msi_stream_source(msi_external, encoded, n, source, size);
    if (status)
        return status;
    if (*source <= MsiLocalStreams || *source > MsiLocalStreams + MsiExternalStreams)
        return MsiInvalid;
    if (!icon)
        msi_external->streams[*source - MsiLocalStreams - 1].binary = 1;
    return 0;
}
static u32 msi_binary_source(MsiData *db, MsiText key, unsigned *source, unsigned *size) {
    return msi_object_source(db, key, 0, source, size);
}
static u32 msi_binary_row(MsiSelect *v, MsiObject *row, unsigned r) {
    MsiText name = v->db->strings[msi_raw(v->table, r, 0)];
    unsigned source = 0, size = 0;
    for (unsigned i = 0; i < v->count; i++) {
        u32 status;
        if (v->columns[i] == 0) {
            status = msi_put_text(row, i + 1, name);
        } else {
            if (!source) {
                int icon = msi_same(v->table->name, MSI_LITERAL("Icon"));
                status = msi_object_source(v->db, name, icon, &source, &size);
                if (status)
                    return status;
            }
            status = msi_attach_stream(row, i + 1, source, size);
        }
        if (status)
            return status;
    }
    return 0;
}
