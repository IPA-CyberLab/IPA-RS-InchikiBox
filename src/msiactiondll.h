// Explicit pairs of Binary.Name keys and independent reference images.
// No action may be imported eagerly by the service or a sibling DLL.
static Name action_keys[LibraryLimit];
static unsigned action_count;
static u32 borrowed_package;
static MsiText msi_action_name(unsigned slot) {
    return (MsiText){action_keys[slot].ch, units(action_keys + slot)};
}
static int msi_action_key(const char *arg) {
    if (action_count == LibraryLimit)
        return 0;
    unsigned n = 0;
    while (arg[n]) {
        if (n >= NameUnits - 1 || !msi_name_char((u8)arg[n], !n))
            return 0;
        action_keys[action_count].ch[n] = (u8)arg[n];
        n++;
    }
    if (!n)
        return 0;
    for (unsigned i = 0; i < action_count; i++)
        if (msi_same(msi_action_name(i), msi_action_name(action_count)))
            return 0;
    action_count++;
    return 1;
}
static u32 msi_action_snapshot(Blob *approved, unsigned slot) {
    if (!approved->used || approved->used > ImageLimit)
        return 8;
    unsigned index;
    u32 err = msi_media_acquire(&index, 1);
    if (err)
        return err;
    MsiData *db = msi_books + index;
    unsigned source, bytes;
    err = msi_binary_source(db, msi_action_name(slot), &source, &bytes);
    msi_drop(db);
    if (err)
        return err;
    if (source <= MsiLocalStreams || bytes != approved->used)
        return 5;
    unsigned object = source - MsiLocalStreams - 1;
    if (bytes >= 4096) {
        if (!install_sweep)
            return 8;
        if (!cf_sweep_begin(install_sweep, &msi_external->cf, &msi_external->streams[object].chain,
                            bytes, msi_package_fetch, 0))
            return MsiInvalid;
    }
    // Verify the entire stream, including the final sector. Reuse the
    // worker-private reference allocation for the checked media bytes.
    // Nothing can enter the DLL loader until all pairs have succeeded.
    u8 block[4096];
    for (unsigned at = 0; at < bytes;) {
        unsigned n = bytes - at;
        if (n > sizeof(block))
            n = sizeof(block);
        if (bytes >= 4096) {
            if (!cf_sweep_read(install_sweep, at, block, n))
                return msi_media_error(&msi_external->cf);
        } else {
            err = msi_stream_piece(msi_external, object, at, block, n);
            if (err)
                return err;
        }
        for (unsigned i = 0; i < n; i++)
            if (block[i] != approved->data[at + i])
                return 5;
        memcpy(approved->data + at, block, n);
        at += n;
    }
    return 0;
}
static u32 msi_dll_stop(MsiPlan *p, u32 status, const char *stage) {
    p->action_stop = stage;
    return status;
}
static u32 msi_immediate_dll(MsiPlan *p, MsiText source, MsiText target) {
    if (!reserved_action_library)
        return msi_dll_stop(p, 50, "no-approved-dll");
    if (!msi_installer_thread() || p->session->index != MsiBooks || borrowed_package ||
        !dynamic_set || library_count != action_count)
        return msi_dll_stop(p, 50, "dll-context");
    unsigned slot = 0;
    while (slot < action_count && !msi_same(source, msi_action_name(slot)))
        slot++;
    if (slot == action_count)
        return msi_dll_stop(p, 50, "dll-key-not-approved");
    if (package_machine != (arm ? 0xaa64u : 0x8664u))
        return msi_dll_stop(p, 1633, "dll-machine");
    if (!target.n || target.n >= 128)
        return msi_dll_stop(p, 127, "dll-entry");
    char name[128];
    for (unsigned i = 0; i < target.n; i++) {
        if (target.s[i] < 33 || target.s[i] > 126)
            return msi_dll_stop(p, 127, "dll-entry");
        name[i] = (char)target.s[i];
    }
    name[target.n] = 0;
    ExportTable *table = tables + slot;
    Export *entry = named_export(table, name);
    if (!entry || entry->forward[0] || !entry->address)
        return msi_dll_stop(p, 127, "dll-entry");
    if (libraries[slot].va || !table->deferred_base || table->pins || table->fixed)
        return msi_dll_stop(p, 50, "dll-state");
    borrowed_package = p->session->token;
    if (!activate_library(slot)) {
        borrowed_package = 0;
        return msi_dll_stop(p, 1603, "dll-attach");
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
        return msi_dll_stop(p, 50, "dll-skip");
    return !result || result == 1626 || result == 1602 ? result : 1603;
}
