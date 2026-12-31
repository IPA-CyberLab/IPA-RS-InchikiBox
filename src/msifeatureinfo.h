// CostInitialize loads and validates the Feature table. Do not mutate
// pooled data shared with other sessions or read-only database views.
static u32 msi_set_feature_attributes(unsigned id, const u64 *a) {
    MsiSession *s = msi_session(a[0]);
    if (!s)
        return 6;
    if (s->cost_step == CostDone || (!s->cost_step && !s->before_cost_info))
        return 1627;
    MsiData *db = msi_books + s->index;
    MsiTable *features = msi_table(db, MSI_LITERAL("Feature"));
    if (!features || !features->data || features->rows > ChoiceFeatures)
        return MsiInvalid;
    unsigned i;
    u32 status =
        msi_selection_index(db, features, a[1], id == ApiMsiSetFeatureAttributesW, 1606, 0, &i);
    if (status)
        return status;
    if (!s->cost_step && !(s->before_cost_info & (1u << i)))
        return 1627;
    u32 attrs = a[2], preference = attrs & 7;
    if ((attrs & ~63u) || (preference & (preference - 1)) ||
        ((attrs & 4) && !msi_raw(features, i, 1)) || (attrs & 24) == 24)
        return 87;
    // Support explicit local choices. Source, advertising, and inherited
    // selection need different costing and installation rules.
    if (preference != 1 || (attrs & 8) || ((unsigned)msi_int(features, i, 7) & ~63u))
        return 50;
    s->feature_attributes[i] = attrs;
    return 0;
}
// When metadata precedes CostInitialize, later changes affect the new
// cost plan but do not replace that feature's original information.
static unsigned msi_reported_flags(MsiSession *s, MsiTable *t, unsigned row) {
    if (row < ChoiceFeatures && s->cost_step && (s->cost_info & (1u << row)))
        return msi_int(t, row, 7);
    return msi_feature_flags(s, t, row);
}
// Query the *possible* installation states, independent of the current
// selection or whether a component condition evaluated to false.
static u32 msi_feature_valid_states(const u64 *a, int wide) {
    MsiSession *s = msi_session(a[0]);
    if (!s)
        return 6;
    if (!a[1] || !a[2])
        return 87;
    if (!s->cost_step)
        return 1609; // ERROR_INVALID_HANDLE_STATE
    MsiData *db = msi_books + s->index;
    MsiTable *features = msi_table(db, MSI_LITERAL("Feature"));
    MsiTable *components = msi_table(db, MSI_LITERAL("Component"));
    MsiTable *links = msi_table(db, MSI_LITERAL("FeatureComponents"));
    if (!features || !components || !links || !features->data || !components->data ||
        !links->data || features->rows > ChoiceFeatures || components->rows > ChoiceComponents)
        return MsiInvalid;
    unsigned row;
    u32 status = msi_selection_index(db, features, a[1], wide, 1606, 2711, &row);
    if (status)
        return status;
    unsigned flags = msi_reported_flags(s, features, row);
    if (flags & ~56u)
        return 50; // Source and parent-following policies have separate constraints.
    unsigned states = 0;
    if (!(flags & 8))
        states |= 1u << 1; // ADVERTISED
    if (!(flags & 16))
        states |= 1u << 2; // ABSENT
    unsigned key = msi_raw(features, row, 0);
    for (unsigned i = 0; i < links->rows; i++) {
        if (msi_raw(links, i, 0) != key)
            continue;
        unsigned c = msi_row_key(components, msi_raw(links, i, 1));
        if (c == components->rows)
            return MsiInvalid;
        // Our cost planner admits local-only components with optional
        // registry-key-path and 64-bit flags. Do not infer source support.
        if ((unsigned)msi_int(components, c, 3) & ~260u)
            return 50;
        states |= 1u << 3; // LOCAL
    }
    // A feature with no direct component permits both local and source.
    if (!(states & (1u << 3)))
        states |= (1u << 3) | (1u << 4);
    save(a[2], 4, states);
    return 0;
}
// The read-only product cache and package session have separate handle
// types. Only package handles participate in a later cost cycle.
static u32 msi_feature_info(const u64 *a, int wide) {
    MsiSession *session = msi_product_session(a[0]);
    int package = !session;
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
        unsigned flags = msi_reported_flags(session, features, i);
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
        if (!first && !second && package && !session->cost_step && i < ChoiceFeatures)
            session->before_cost_info |= 1u << i;
        return first ? first : second;
    }
    return 1606;
}
