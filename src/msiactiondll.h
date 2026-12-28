// Opt-in immediate DLL actions. The launcher supplies an approval image
// and the one Binary.Name it authorizes. Load bytes obtained from the
// medium in the isolated worker, before any guest entry point can run.
static Name action_key;
static Blob action_image;
static u32 borrowed_package;
static int msi_action_key(const char *arg) {
    unsigned n = 0;
    while (arg[n]) {
        if (n >= NameUnits - 1 || !msi_name_char((u8)arg[n], !n))
            return 0;
        action_key.ch[n] = (u8)arg[n];
        n++;
    }
    return n != 0;
}
static u32 msi_binary_index(MsiData *db) {
    MsiTable *t = msi_table(db, MSI_LITERAL("Binary"));
    if (!t || t->count != 2 || !msi_same(t->columns[0].name, MSI_LITERAL("Name")) ||
        !msi_same(t->columns[1].name, MSI_LITERAL("Data")) || t->keys != 1 ||
        (t->columns[0].type & (MsiKey | MsiStringType | MsiOptional)) != (MsiKey | MsiStringType) ||
        !msi_object_type(t->columns[1].type) || t->stride != 4)
        return MsiInvalid;
    // Binary.Data is an object marker. Do not publish this table as a
    // string-valued SQL view or use that word as a string-pool reference.
    MsiTable layout = *t;
    u8 rows[4 * MsiRows];
    unsigned bytes;
    if (!msi_table_bytes(msi_external, t->name, rows, sizeof(rows), &bytes) ||
        !msi_row_layout(&layout, bytes))
        return MsiInvalid;
    layout.data = rows;
    unsigned found = 0;
    MsiText wanted = {action_key.ch, units(&action_key)};
    for (unsigned i = 0; i < layout.rows; i++) {
        unsigned ref = msi_raw(&layout, i, 0);
        if (!ref || !msi_load_ref(msi_external, db, ref) || msi_raw(&layout, i, 1) != 1)
            return MsiInvalid;
        MsiText field = db->strings[ref];
        if (!msi_name(field) || field.n > (t->columns[0].type & 255))
            return MsiInvalid;
        for (unsigned j = 0; j < i; j++)
            if (msi_raw(&layout, j, 0) == ref)
                return MsiInvalid;
        if (msi_same(field, wanted))
            found++;
    }
    return found == 1 ? 0 : 2;
}
static u32 msi_action_snapshot(const Blob *approved) {
    if (!action_image.data || !approved->used || approved->used > Capacity)
        return 8;
    unsigned index;
    u32 err = msi_media_acquire(&index, 1);
    if (err)
        return err;
    MsiData *db = msi_books + index;
    err = msi_binary_index(db);
    msi_drop(db);
    if (err)
        return err;
    MsiText prefix = MSI_LITERAL("Binary.");
    u16 full[NameUnits + 8], encoded[31];
    memcpy(full, prefix.s, 2 * prefix.n);
    unsigned count = units(&action_key);
    memcpy(full + prefix.n, action_key.ch, 2 * count);
    unsigned n = msi_encoded((MsiText){full, prefix.n + count}, encoded, 0);
    if (!n)
        return 206;
    unsigned source = 0, bytes = 0;
    err = msi_stream_source(msi_external, encoded, n, &source, &bytes);
    if (err)
        return err;
    if (!source || bytes != approved->used)
        return 5;
    err = msi_stream_piece(msi_external, source - MsiLocalStreams - 1, 0, action_image.data, bytes);
    if (err)
        return err;
    for (unsigned i = 0; i < bytes; i++)
        if (action_image.data[i] != approved->data[i])
            return 5;
    action_image.used = bytes;
    return 0;
}
static u32 msi_immediate_dll(MsiPlan *p, MsiText source, MsiText target) {
    if (!action_image.used || !msi_installer_thread() || p->session->index != MsiBooks ||
        borrowed_package || !dynamic_set || library_count != 1 ||
        !msi_same(source, (MsiText){action_key.ch, units(&action_key)}))
        return 50;
    if (package_machine != (arm ? 0xaa64u : 0x8664u))
        return 1633;
    if (!target.n || target.n >= 128)
        return 127;
    char name[128];
    for (unsigned i = 0; i < target.n; i++) {
        if (target.s[i] < 33 || target.s[i] > 126)
            return 127;
        name[i] = (char)target.s[i];
    }
    name[target.n] = 0;
    ExportTable *table = tables;
    Export *entry = named_export(table, name);
    if (!entry || entry->forward[0] || !entry->address)
        return 127;
    if (libraries[0].va || !table->deferred_base || table->pins || table->fixed)
        return 50;
    borrowed_package = p->session->token;
    if (!activate_library(0)) {
        borrowed_package = 0;
        return 1603;
    }
    table->pins++;
    access_at(entry->address, arm ? 4 : 1, X);
    u32 result = call_guest4(entry->address, borrowed_package, 0, 0, 0);
    table->pins--;
    release_unused(attached);
    borrowed_package = 0;
    // A request to skip all remaining operations (259) is outside this
    // transaction profile. It must not allow an incomplete file commit.
    if (result == 259)
        return 50;
    return !result || result == 1626 || result == 1602 ? result : 1603;
}
