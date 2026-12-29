// Explicit pairs of Binary.Name keys and independent reference images.
// No action may be imported eagerly by the service or a sibling DLL.
static Name action_keys[LibraryLimit];
static unsigned action_count;
static u32 borrowed_package;
// A dedicated service has already started its dispatcher and main thread
// before the first action. Thread slots are never recycled in this PE.
static unsigned resident_first_helper;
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
typedef struct {
    unsigned object, bytes;
} ActionBinary;
static u32 open_action_binary(unsigned slot, ActionBinary *binary) {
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
    if (source <= MsiLocalStreams || !bytes || bytes > ImageLimit)
        return 5;
    unsigned object = source - MsiLocalStreams - 1;
    if (bytes >= 4096) {
        if (!install_sweep)
            return 8;
        if (!cf_sweep_begin(install_sweep, &msi_external->cf, &msi_external->streams[object].chain,
                            bytes, msi_package_fetch, 0))
            return MsiInvalid;
    }
    *binary = (ActionBinary){object, bytes};
    return 0;
}
static u32 read_action_binary(const ActionBinary *b, unsigned at, u8 *dst, unsigned n) {
    if (!n || n > 4096 || at >= b->bytes || n > b->bytes - at)
        return 87;
    if (b->bytes < 4096)
        return msi_stream_piece(msi_external, b->object, at, dst, n);
    if (!cf_sweep_read(install_sweep, at, dst, n))
        return msi_media_error(&msi_external->cf);
    return 0;
}
static u32 msi_action_snapshot(Blob *approved, unsigned slot) {
    if (!approved->used || approved->used > ImageLimit)
        return 8;
    ActionBinary binary;
    u32 err = open_action_binary(slot, &binary);
    if (err)
        return err;
    unsigned bytes = binary.bytes;
    if (bytes != approved->used)
        return 5;
    // Keep the normal execution path dependent on the external reference.
    // Compare every byte, including the last sector, before any PE load.
    u8 block[4096];
    for (unsigned at = 0; at < bytes;) {
        unsigned n = bytes - at;
        if (n > sizeof(block))
            n = sizeof(block);
        err = read_action_binary(&binary, at, block, n);
        if (err)
            return err;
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
static const char failed_attach[] = "dll-attach";
// The same preflight applies when scheduling and again when dispatching.
static u32 msi_dll_entry(MsiPlan *p, MsiText source, MsiText target, unsigned *index,
                         Export **found) {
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
    int loaded = !!libraries[slot].va;
    if (!table->deferred_base || table->pins ||
        (loaded ? !resident_actions || !table->fixed || libraries[slot].va != table->deferred_base
                : !!table->fixed))
        return msi_dll_stop(p, 50, "dll-state");
    *index = slot;
    *found = entry;
    return 0;
}
static u32 msi_call_dll(MsiPlan *p, MsiText source, MsiText target) {
    unsigned slot;
    Export *entry;
    u32 status = msi_dll_entry(p, source, target, &slot, &entry);
    if (status)
        return status;
    ExportTable *table = tables + slot;
    int loaded = !!libraries[slot].va;
    unsigned first_worker = thread_count;
    if (resident_actions && !resident_first_helper)
        resident_first_helper = first_worker;
    borrowed_package = p->session->token;
    if (!loaded && !activate_library(slot)) {
        if (thread_count != first_worker)
            fail("MSI DLL failed attach after thread creation", first_worker);
        borrowed_package = 0;
        return msi_dll_stop(p, 1603, failed_attach);
    }
    // One process lifetime for every approved sibling. No worker can
    // hold a stale reference after a different action returns either.
    if (resident_actions)
        table->fixed = 1;
    table->pins++;
    access_at(entry->address, arm ? 4 : 1, X);
    action_thread_limit = 0;
    action_caller = running + 1;
    u32 result = call_guest4(entry->address, borrowed_package, 0, 0, 0);
    action_caller = 0;
    table->pins--;
    if (!resident_actions) {
        // A live thread could hold code or a return address in this DLL.
        for (unsigned i = first_worker; i < thread_count; i++)
            if (threads[i].state != Terminated)
                fail("live worker at MSI DLL unload", i);
        unsigned before_detach = thread_count;
        release_unused(attached);
        if (thread_count != before_detach)
            fail("thread created during MSI DLL detach", before_detach);
    }
    borrowed_package = 0;
    // A request to skip all remaining operations (259) is outside this
    // transaction profile. It must not allow an incomplete file commit.
    if (result == 259)
        return msi_dll_stop(p, 50, "dll-skip");
    return !result || result == 1626 || result == 1602 ? result : 1603;
}
