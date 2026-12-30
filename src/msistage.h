// Private file-only operation. Resolve every File row under TARGETDIR using
// the long target names. Never evaluate actions, register components, infer
// the machine's Program Files path or mark the product as installed.
static int msi_stage_target(MsiPlan *p, unsigned seq) {
    unsigned row = 0;
    while (row < p->files->rows && msi_int(p->files, row, 7) != (int)seq)
        row++;
    if (row == p->files->rows)
        return 0;
    unsigned component = msi_row_key(p->components, msi_raw(p->files, row, 1));
    if (component == p->components->rows)
        return 0;
    unsigned folder = msi_row_key(p->dirs, msi_raw(p->components, component, 2));
    if (!msi_folder(p, folder) || !msi_add_target(p, folder))
        return 0;
    Name name = p->folders[folder].target;
    return msi_leaf(&name, msi_field(p, p->files, row, 2), 0) && msi_stage_member(p, &name, seq);
}
// The staging plan is independent of the plan for INSTALL.
static __attribute__((noinline)) u32 msi_stage_sources(MsiSession *session) {
    if (!archive_capacity || session->index != MsiBooks || !(package_machine & StagePackageFiles))
        return 5;
    MsiData *db = msi_books + MsiBooks;
    MsiPlan p = {.session = session, .db = db, .compressed = 1, .archive = 1};
    u32 err = msi_plan_platform(&p);
    if (err)
        return err;
    if (db->summary.field[15].number != 2 && db->summary.field[15].number != 10)
        return 50;
    err = msi_media_members(&p);
    if (err)
        return err;
    int selected = !!(package_machine & SelectPackageFiles);
    if (!selected && p.bytes > archive_capacity)
        return 112;
    p.dirs = msi_table(db, MSI_LITERAL("Directory"));
    p.components = msi_table(db, MSI_LITERAL("Component"));
    err = msi_catalog_load(msi_external, db, p.dirs);
    if (!err)
        err = msi_catalog_load(msi_external, db, p.components);
    if (err)
        return err;
    // Registry, shortcut and service components may outnumber files.
    // Only file owners are looked up by key, never by a component bitmask.
    if (!msi_columns(p.dirs, "Directory Directory_Parent DefaultDir", 0, 1) ||
        !msi_columns_limit(p.components,
                           "Component ComponentId Directory_ Attributes Condition KeyPath", 8, 1,
                           256))
        return 50;
    err = msi_open_cabinet(&p);
    if (err)
        return err;
    unsigned mask = 0;
    if (selected) {
        // The active service session must have completed a fresh cost
        // pass on this database. Reuse only its resolved guest paths.
        if (session->cost_step != CostDone || session->cost_size != p.bytes ||
            session->cost_folders != p.dirs->rows || p.components->rows > 64)
            return 5;
        for (unsigned i = 0; i < p.dirs->rows; i++) {
            MsiDirectoryCost *dir = session->cost_paths + i;
            ResolvedPath resolved;
            if (dir->key != msi_raw(p.dirs, i, 0) ||
                !resolve_counted((const u8 *)dir->target, dir->target_units * 2, 0, &resolved))
                return 1603;
            p.folders[i].target = resolved.relative;
            p.folders[i].resolved = 1;
        }
        unsigned retained = 0;
        for (unsigned i = 0; i < p.files->rows; i++) {
            unsigned c = msi_row_key(p.components, msi_raw(p.files, i, 1));
            if (c == p.components->rows)
                return MsiInvalid;
            if (!(session->cost_enabled & (1ull << c)))
                continue;
            unsigned seq = msi_int(p.files, i, 7);
            mask |= 1u << (seq - 1);
            retained += install_cabinet->members[seq - 1].length;
        }
        if (!mask || !retained)
            return 50;
        if (retained > archive_capacity)
            return 112;
        p.bytes = retained;
    }
    for (unsigned seq = 1; seq <= p.files->rows; seq++)
        if ((!selected || (mask & (1u << (seq - 1)))) && !msi_stage_target(&p, seq))
            return 1603;
    return msi_write_archive(&p, mask);
}
