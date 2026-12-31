// A machine install can only reach these steps after verifying that its
// volume has no registered product. Author-directed removals still
// require an independent check, even on first install.
static int msi_fresh_step(MsiText name) {
    static const MsiText steps[] = {MSI_LITERAL("RemoveRegistryValues"),
                                    MSI_LITERAL("RemoveShortcuts"),
                                    MSI_LITERAL("RemoveEnvironmentStrings"),
                                    MSI_LITERAL("RemoveFiles"),
                                    MSI_LITERAL("RemoveFolders"),
                                    MSI_LITERAL("CreateFolders"),
                                    MSI_LITERAL("RemoveDuplicateFiles")};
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
        if (!local) {
            if (files && p->session->choices.absent) {
                unsigned owner = msi_row_key(p->components, msi_raw(t, i, 1));
                if ((p->session->choices.absent & (1ull << owner)) && (msi_int(t, i, 4) & 2))
                    return 50;
            }
            continue;
        }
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
// Use the same checked layout for the create and remove actions.
static u32 msi_resource_table(MsiPlan *p, MsiText name, MsiTable **out) {
    u32 err = msi_action_table(p, name, out);
    if (err)
        return err;
    MsiTable *t = *out;
    if (msi_same(name, MSI_LITERAL("CreateFolder")))
        return msi_columns_limit(t, "Directory_ Component_", 0, 3, MsiRows) ? 0 : 50;
    if (msi_same(name, MSI_LITERAL("Environment")))
        return msi_columns_limit(t, "Environment Name Value Component_", 0, 1, MsiRows) ? 0 : 50;
    if (!msi_same(name, MSI_LITERAL("Shortcut")))
        return 50;
    if (!msi_columns_limit(t,
                           "Shortcut Directory_ Name Component_ Target Arguments Description "
                           "Hotkey Icon_ IconIndex ShowCmd WkDir",
                           0x680, 1, MsiRows) &&
        !msi_columns_limit(t,
                           "Shortcut Directory_ Name Component_ Target Arguments Description "
                           "Hotkey Icon_ IconIndex ShowCmd WkDir DisplayResourceDLL "
                           "DisplayResourceId DescriptionResourceDLL DescriptionResourceId",
                           0xa680, 1, MsiRows))
        return 50;
    return 0;
}
static u32 msi_new_folders(MsiPlan *p) {
    MsiTable *t;
    if (!msi_table(p->db, MSI_LITERAL("CreateFolder")))
        return 0;
    u32 err = msi_resource_table(p, MSI_LITERAL("CreateFolder"), &t);
    if (err)
        return err;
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
    if (msi_same(name, MSI_LITERAL("RemoveDuplicateFiles"))) {
        // This path is only entered after checking that no product is
        // installed. Never infer permission to delete unrelated data.
        if (p->session->choices.absent || !msi_table(p->db, MSI_LITERAL("DuplicateFile")))
            return 50;
        return 0;
    }
    if (msi_same(name, MSI_LITERAL("RemoveFiles")))
        return msi_new_removals(p, 1);
    if (msi_same(name, MSI_LITERAL("CreateFolders")))
        return msi_new_folders(p);
    // An explicitly excluded component can be absent before AND after.
    // Do not infer permission to remove resources owned by that component.
    if (p->components->rows > ChoiceComponents)
        return 50;
    u64 absent = p->session->choices.absent;
    for (unsigned i = 0; i < p->components->rows; i++) {
        u64 bit = 1ull << i;
        // An explicit ABSENT action on a fresh component does not
        // imply an existing resource. Check actual ownership below.
        int excluded = p->session->choices.direct & bit ? 2 : -1;
        int installed, action;
        if (!cost_state(p->session, msi_field(p, p->components, i, 0), 0, &installed, &action) ||
            installed != 2 ||
            ((absent & bit) ? action != excluded : (action != 3 && action != -1)))
            return 50;
    }
    int folders = msi_same(name, MSI_LITERAL("RemoveFolders"));
    MsiText resource = folders ? MSI_LITERAL("CreateFolder")
                       : msi_same(name, MSI_LITERAL("RemoveShortcuts"))
                           ? MSI_LITERAL("Shortcut")
                           : MSI_LITERAL("Environment");
    if (!absent || !msi_table(p->db, resource))
        return 0;
    MsiTable *t;
    u32 err = msi_resource_table(p, resource, &t);
    if (err)
        return err;
    for (unsigned r = 0; r < t->rows; r++) {
        unsigned owner = msi_row_key(p->components, msi_raw(t, r, folders ? 1 : 3));
        if (owner == p->components->rows)
            return MsiInvalid;
        if (absent & (1ull << owner))
            return 50;
    }
    return 0;
}
