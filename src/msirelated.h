// Read-only standard actions may inspect immutable catalog tables and
// update the requesting MSI session only. INSTALL has its own preflight.
static u32 msi_action_table(MsiPlan *p, MsiText name, MsiTable **table) {
    if (p->session->restricted)
        return 5;
    *table = msi_table(p->db, name);
    if (!*table)
        return 1628;
    if (p->session->index == MsiBooks)
        return msi_catalog_load(msi_external, p->db, *table);
    return 0;
}
static int msi_list_has(MsiText list, MsiText item) {
    for (unsigned i = 0, start = 0; i <= list.n; i++) {
        if (i < list.n && list.s[i] != ';')
            continue;
        if (i != start && msi_same((MsiText){list.s + start, i - start}, item))
            return 1;
        start = i + 1;
    }
    return 0;
}
static int msi_public_name(MsiText name) {
    if (!msi_name(name))
        return 0;
    for (unsigned i = 0; i < name.n; i++)
        if (name.s[i] >= 'a' && name.s[i] <= 'z')
            return 0;
    return 1;
}
static int msi_language_match(MsiText list, unsigned language, int exclusive) {
    if (!list.n)
        return 1;
    int found = 0;
    for (unsigned start = 0, i = 0; i <= list.n; i++) {
        if (i < list.n && list.s[i] != ',')
            continue;
        u32 n;
        if (!msi_decimal((MsiText){list.s + start, i - start}, &n) || n > 65535)
            return -1;
        if (n == language)
            found = 1;
        start = i + 1;
    }
    return found != !!exclusive;
}
static int msi_product_limit(MsiText text, u32 *result) {
    if (!text.n) {
        *result = 0;
        return 1;
    }
    if (text.n >= NameUnits)
        return 0;
    Name v = {0};
    memcpy(v.ch, text.s, text.n * 2);
    return product_number(&v, 1, result);
}
static u32 msi_append_product(MsiSession *s, MsiText key, MsiText product) {
    MsiText prior = msi_get(s, key);
    if (!prior.n)
        return msi_assign(s, key, product);
    if (msi_list_has(prior, product))
        return 0;
    if (prior.n + product.n + 1 > MsiStringMax)
        return 8;
    memcpy(msi.scratch, prior.s, prior.n * 2);
    msi.scratch[prior.n] = ';';
    memcpy(msi.scratch + prior.n + 1, product.s, product.n * 2);
    return msi_assign(s, key, (MsiText){msi.scratch, prior.n + product.n + 1});
}
static u32 msi_related_products(MsiSession *session, int migrate) {
    if (migrate && session->cost_step != CostDone)
        return 1627;
    MsiPlan p = {.session = session, .db = msi_books + session->index};
    MsiTable *t;
    u32 status = msi_action_table(&p, MSI_LITERAL("Upgrade"), &t);
    if (status)
        return status;
    if (!msi_columns_limit(
            t, "UpgradeCode VersionMin VersionMax Language Attributes Remove ActionProperty", 16,
            31, MsiPropertyCount) ||
        (t->columns[4].width != 2 && t->columns[4].width != 4))
        return 50;
    ProductRecord record;
    status = msi_registered(&record);
    u32 version = 0, lang = 0;
    if (status && status != 1605)
        return status;
    if (!status && (!product_number(record.fields + ProductVersion, 1, &version) ||
                    !product_number(record.fields + ProductLanguage, 0, &lang)))
        return 1610;
    // Validate the entire action before committing any property changes.
    MsiSession staged = *session;
    MsiText protected = msi_get(session, MSI_LITERAL("SecureCustomProperties"));
    for (unsigned row = 0; row < t->rows; row++) {
        MsiText code = msi_field(&p, t, row, 0);
        MsiText key = msi_field(&p, t, row, 6);
        unsigned flags = msi_int(t, row, 4);
        unsigned low = msi_raw(t, row, 1), high = msi_raw(t, row, 2);
        u32 min = 0, max = 0;
        int language = msi_language_match(msi_field(&p, t, row, 3), lang, flags & 1024);
        if (!msi_guid(code) || !msi_public_name(key) || !msi_list_has(protected, key) ||
            (!low && !high) || (flags & ~0x707u) || language < 0 ||
            (low && !msi_product_limit(msi_field(&p, t, row, 1), &min)) ||
            (high && !msi_product_limit(msi_field(&p, t, row, 2), &max)))
            return MsiInvalid;
        for (unsigned j = 0; j < row; j++)
            if (msi_same(key, msi_field(&p, t, j, 6)))
                return MsiInvalid;
        if (status || !language || !msi_product_match(&record, ProductUpgrade, code) ||
            msi_product_match(&record, ProductId, msi_get(session, MSI_LITERAL("ProductCode"))) ||
            (low && (version < min || (version == min && !(flags & 256)))) ||
            (high && (version > max || (version == max && !(flags & 512)))))
            continue;
        if (migrate) {
            // The current catalog stores product identity only, not an
            // installed feature tree. Never invent a previous selection.
            if ((flags & 1) && !msi_get(session, MSI_LITERAL("Preselected")).n)
                return 50;
            continue;
        }
        u32 error = msi_append_product(&staged, key, msi_registered_field(&record, ProductId));
        if (error)
            return error;
    }
    *session = staged;
    return 0;
}
