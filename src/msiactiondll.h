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
static u32 msi_action_snapshot(const Blob *approved) {
    if (!action_image.data || !approved->used || approved->used > Capacity)
        return 8;
    unsigned index;
    u32 err = msi_media_acquire(&index, 1);
    if (err)
        return err;
    MsiData *db = msi_books + index;
    unsigned source, bytes;
    err = msi_binary_source(db, (MsiText){action_key.ch, units(&action_key)}, &source, &bytes);
    msi_drop(db);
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
