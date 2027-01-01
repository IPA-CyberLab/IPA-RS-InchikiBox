// Invoked only by the broker in a single-client maintenance session.
// Validate the whole operation before unlinking the first file. No host
// object or caller-selected file path is accepted by this request.
static int application_occupied(const MemoryFile *directory) {
    for (unsigned i = 0; i < file_count; ++i)
        if (files + i != directory && files[i].pending != DetachedStream &&
            at_or_below(&files[i].name, &directory->name))
            return 1;
    return 0;
}
static u32 remove_application(unsigned owner, const Message *m) {
    if (!removal_package[0] || owner || clients != 1 || state_fd < 0 || !state_scope[0] ||
        !archive_capacity || inspect_state || media_path || machine_install() ||
        m->n != sizeof removal_package || m->a || m->b || m->c || m->value)
        return 1625;
    const Name *id = saved_product.fields + ProductId;
    const Name *package = saved_product.fields + ProductPackage;
    if (!id->ch[0])
        return 1605;
    for (unsigned i = 0; i < 38; ++i)
        if (decode(m->data + 2 * i, 2) != id->ch[i])
            return 1605;
    for (unsigned i = 0; i < 38; ++i)
        if (package->ch[i] != removal_package[i])
            return 1625;
    if (!application_files.count || saved_service.name.ch[0] ||
        (saved_product.panel & ArpNoRemove) || machine_saved(&env_machine_root) ||
        registry_key_at(registry->keys, machine_keys + 1, 1))
        return 50;
    if (!application_files_valid())
        return 1610;
    for (unsigned i = 0; i < file_count; ++i)
        if (application_index(files + i) >= 0 && (files[i].pending || disk_open(files + i)))
            return 1603; // No restart or pending file removal in this profile.

    // File identities outlive array compaction. The package cache and
    // generated links are immutable archive entries like the installed PE.
    for (unsigned i = file_count; i; --i)
        if (files[i - 1].archive)
            remove_disk(files + i - 1);
    // Revisit parents made empty by the previous pass. Existing directories
    // and any folder containing a user-created object remain in place.
    for (;;) {
        unsigned before = file_count;
        for (unsigned i = file_count; i; --i) {
            MemoryFile *f = files + i - 1;
            if (f->directory && application_index(f) >= 0 && !application_occupied(f))
                remove_disk(f);
        }
        if (before == file_count)
            break;
    }
    archive_used = 0;
    application_files = (ApplicationFiles){0};
    saved_product = (ProductRecord){0};
    state_dirty = 1;
    state_save();
    return 0;
}
