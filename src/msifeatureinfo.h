// The read-only product cache and package session have separate handle
// types. Neither title lookup nor querying attributes changes selection.
static u32 msi_feature_info(const u64 *a, int wide) {
    MsiSession *session = msi_product_session(a[0]);
    if (!session)
        session = msi_session(a[0]);
    if (!session)
        return 6;
    if (!a[1] || (a[3] && !a[4]) || (a[5] && !a[6]))
        return 87;
    unsigned length = 0;
    u32 err = msi_read_text(a[1], wide, &length);
    if (err)
        return err;
    if (!length || length > MsiPropertyName)
        return 1606;
    MsiData *db = msi_books + session->index;
    MsiTable *features = msi_table(db, MSI_LITERAL("Feature"));
    if (!features)
        return 1606;
    if (!features->data) {
        MsiCached *reader = msi_cache_reader(session->index);
        MsiCatalog *source = session->index == MsiBooks ? msi_external
                             : reader                   ? &reader->catalog
                                                        : 0;
        if (!source)
            return MsiInvalid;
        err = msi_catalog_load(source, db, features);
        if (err)
            return err;
    }
    if (!features->rows)
        return 1606;
    if (!msi_feature_columns(features, MsiRows))
        return 50;
    MsiText key = {msi.scratch, length};
    for (unsigned i = 0; i < features->rows; i++) {
        if (!msi_same(key, db->strings[msi_raw(features, i, 0)]))
            continue;
        unsigned flags = msi_int(features, i, 7);
        if (flags & ~63u)
            return 50;
        MsiText title = db->strings[msi_raw(features, i, 2)];
        MsiText help = db->strings[msi_raw(features, i, 3)];
        if (a[2]) {
            // UIDisallowAbsent is a UI choice, not a public feature bit.
            // NoUnsupportedAdvertise has the same value in both sets.
            // FavorAdvertise can coexist with the default FavorLocal.
            unsigned attrs = ((flags & 15) << 1) | (flags & 32) | !(flags & 3);
            save(a[2], 4, attrs);
        }
        // A short title must not suppress the caller's independent help
        // request. Report the original count of each pooled field.
        u32 first =
            a[4] ? msi_copy_field(title.s, title.n, msi_field_length(db, title), wide, a[3], a[4])
                 : 0;
        u32 second =
            a[6] ? msi_copy_field(help.s, help.n, msi_field_length(db, help), wide, a[5], a[6]) : 0;
        return first ? first : second;
    }
    return 1606;
}
