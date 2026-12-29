// A machine install can only reach these steps after verifying that its
// volume has no registered product. There are no source or uninstall
// component states in this profile. Author-directed removals on first
// install still need an explicit check.
static int msi_fresh_step(MsiText name) {
    static const MsiText steps[] = {
        MSI_LITERAL("RemoveRegistryValues"), MSI_LITERAL("RemoveShortcuts"),
        MSI_LITERAL("RemoveEnvironmentStrings"), MSI_LITERAL("RemoveFiles"),
        MSI_LITERAL("RemoveFolders"), MSI_LITERAL("CreateFolders")};
    return msi_table_named(name, steps, sizeof steps / sizeof(*steps));
}
static u32 msi_selected_row(MsiPlan *p, unsigned owner, int *local) {
    if (!p->costed || p->session->cost_step != CostDone ||
        p->components->rows > ChoiceComponents)
        return 50;
    unsigned component = msi_row_key(p->components, owner);
    if (component >= p->components->rows)
        return MsiInvalid;
    *local = !!(p->session->cost_enabled & (1ull << component));
    return 0;
}
static u32 msi_new_removals(MsiPlan *p, int files) {
    MsiText name = files ? MSI_LITERAL("RemoveFile") : MSI_LITERAL("RemoveRegistry");
    MsiTable *t;
    if (!msi_table(p->db, name))
        return 0; // no old product and no extra removals authored
    u32 err = msi_action_table(p, name, &t);
    if (err)
        return err;
    if (!msi_columns_limit(t, files ? "FileKey Component_ FileName DirProperty InstallMode" :
                           "RemoveRegistry Root Key Name Component_", files ? 16 : 2, 1, MsiRows))
        return 50;
    for (unsigned i = 0; i < t->rows; i++) {
        int local;
        err = msi_selected_row(p, msi_raw(t, i, files ? 1 : 4), &local);
        if (err)
            return err;
        if (!local)
            continue;
        if (!files)
            return 50; // registry deletions at install are not implemented
        int mode = msi_int(t, i, 4);
        if (mode < 1 || mode > 3)
            return MsiInvalid;
        if (!(mode & 1))
            continue;
        unsigned folder = msi_row_key(p->dirs, msi_raw(t, i, 3));
        if (folder == p->dirs->rows || !p->folders[folder].resolved)
            return 50;
        Name dest = p->folders[folder].target;
        // Only a literal file that is still absent at commit is safe.
        // Never delete an existing guest file or expand a wildcard.
        if (!msi_leaf(&dest, msi_field(p, t, i, 2), 0))
            return 50;
        u8 *entry = p->batch.data + p->batch.n;
        if (!msi_stage(p, 0, &dest, 0))
            return 8;
        encode(entry, 2, DeployAbsent);
    }
    if (files)
        p->remove_files = 1;
    else
        p->remove_registry = 1;
    return 0;
}
static u32 msi_new_folders(MsiPlan *p) {
    MsiTable *t;
    if (!msi_table(p->db, MSI_LITERAL("CreateFolder")))
        return 0;
    u32 err = msi_action_table(p, MSI_LITERAL("CreateFolder"), &t);
    if (err)
        return err;
    if (!msi_columns_limit(t, "Directory_ Component_", 0, 3, MsiRows))
        return 50;
    for (unsigned i = 0; i < t->rows; i++) {
        int local;
        err = msi_selected_row(p, msi_raw(t, i, 1), &local);
        if (err)
            return err;
        unsigned row = msi_row_key(p->dirs, msi_raw(t, i, 0));
        if (row >= p->dirs->rows)
            return MsiInvalid;
        if (local && !msi_add_target(p, row))
            return 50;
    }
    p->create_folders = 1;
    return 0;
}
static u32 msi_fresh_effects(MsiPlan *p, MsiText name) {
    if (p->create_folders || !p->costed || !p->dirs || !p->components ||
        p->session->cost_step != CostDone || msi_get(p->session, MSI_LITERAL("Installed")).n)
        return 50;
    if (msi_same(name, MSI_LITERAL("RemoveRegistryValues")))
        return msi_new_removals(p, 0);
    if (msi_same(name, MSI_LITERAL("RemoveFiles")))
        return msi_new_removals(p, 1);
    if (msi_same(name, MSI_LITERAL("CreateFolders")))
        return msi_new_folders(p);
    // RemoveShortcuts, RemoveFolders and RemoveEnvironmentStrings
    // apply to uninstall or run-from-source transitions only. Require
    // proof that all selected components are new and local. The write
    // actions for their tables must still pass independent checks.
    for (unsigned i = 0; i < p->components->rows; i++) {
        int installed, action;
        if (!cost_state(p->session, msi_field(p, p->components, i, 0), 0, &installed, &action) ||
            installed != 2 || (action != 3 && action != -1))
            return 50;
    }
    return 0;
}
