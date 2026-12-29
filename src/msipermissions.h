// Resolve each lock object through the selected component, never through
// a host path. Only the installer can request this create-only operation.
static u32 compile_permissions(const u16 *, unsigned, int, u8 *, unsigned, unsigned *, unsigned *,
                               unsigned *);
static u32 msi_lock_target(MsiPlan *p, MsiText table, unsigned id, Name *target,
                           unsigned *kind, int *local) {
    *target = (Name){0};
    *local = 0;
    if (msi_same(table, MSI_LITERAL("ServiceInstall"))) {
        MsiTable *t = msi_table(p->db, MSI_LITERAL("ServiceInstall"));
        if (!t || t->rows != 1 || msi_raw(t, 0, 0) != id)
            return MsiInvalid;
        *kind = SecureService;
        return msi_selected_row(p, msi_raw(t, 0, 11), local);
    }
    if (msi_same(table, MSI_LITERAL("CreateFolder"))) {
        MsiTable *t = msi_table(p->db, MSI_LITERAL("CreateFolder"));
        if (!p->create_folders || !t)
            return 50;
        unsigned dir = msi_row_key(p->dirs, id);
        if (dir >= p->dirs->rows || dir >= FileCount)
            return MsiInvalid;
        unsigned matches = 0;
        for (unsigned i = 0; i < t->rows; ++i) {
            if (msi_raw(t, i, 0) != id)
                continue;
            int selected;
            u32 error = msi_selected_row(p, msi_raw(t, i, 1), &selected);
            if (error)
                return error;
            *local |= selected;
            ++matches;
        }
        if (!matches || (*local && !p->folders[dir].include))
            return MsiInvalid;
        *kind = SecureDirectory;
        *target = p->folders[dir].target;
        return 0;
    }
    if (!msi_same(table, MSI_LITERAL("File")))
        return 50;
    unsigned file = msi_row_key(p->files, id);
    if (file >= p->files->rows)
        return MsiInvalid;
    unsigned owner = msi_raw(p->files, file, 1);
    u32 error = msi_selected_row(p, owner, local);
    if (error || !*local)
        return error;
    unsigned component = msi_row_key(p->components, owner);
    unsigned dir = msi_row_key(p->dirs, msi_raw(p->components, component, 2));
    if (dir >= p->dirs->rows || dir >= FileCount || !p->folders[dir].include)
        return MsiInvalid;
    *kind = SecureFile;
    *target = p->folders[dir].target;
    return msi_leaf(target, msi_field(p, p->files, file, 2), 0) ? 0 : MsiInvalid;
}
static u32 msi_permissions(MsiPlan *p, u8 *data, unsigned room, unsigned *bytes) {
    MsiTable *t = msi_table(p->db, MSI_LITERAL("MsiLockPermissionsEx"));
    *bytes = 0;
    if (!t)
        return 0;
    if (!p->archive || !p->costed || !install_service || room < 4 ||
        msi_table(p->db, MSI_LITERAL("LockPermissions")) ||
        !msi_columns_limit(t, "MsiLockPermissionsEx LockObject Table SDDLText Condition",
                           0, 1, MsiRows))
        return 50;
    unsigned used = 4, count = 0;
    Name names[FileCount + 1];
    for (unsigned i = 0; i < t->rows; ++i) {
        unsigned id = msi_raw(t, i, 1);
        if (!id || !msi_raw(t, i, 0) || !msi_raw(t, i, 3))
            return MsiInvalid;
        unsigned active = msi_condition(p->session, msi_field(p, t, i, 4));
        if (active == ConditionError)
            return 13;
        if (!active)
            continue;
        unsigned kind;
        int local;
        Name name;
        u32 err = msi_lock_target(p, msi_field(p, t, i, 2), id, &name, &kind, &local);
        if (err)
            return err;
        if (!local)
            continue;
        if (kind != SecureService && !name.ch[0])
            return 50;
        for (unsigned k = 0; k < count; ++k)
            if (same_disk_name(names + k, &name))
                return msi_plan_error("permissions-conflict-1942", 1603);
        if (count == FileCount + 1)
            return 50;
        names[count++] = name;
        MsiText sddl = msi_field(p, t, i, 3);
        for (unsigned k = 0; k < sddl.n; ++k)
            if (sddl.s[k] == '[' || sddl.s[k] == ']')
                return 50;
        unsigned path = 2 * units(&name), header = 8 + path;
        if (header > room - used)
            return 112;
        u8 *out = data + used;
        unsigned dacl, sacl, control;
        err = compile_permissions(sddl.s, sddl.n, kind == SecureService, out + header,
                                  room - used - header, &dacl, &sacl, &control);
        if (err)
            return msi_plan_error("permissions-descriptor-1943", err == 50 ? 50 : 1603);
        encode(out, 2, kind | control);
        encode(out + 2, 2, path);
        encode(out + 4, 2, dacl);
        encode(out + 6, 2, sacl);
        memcpy(out + 8, name.ch, path);
        used += header + dacl + sacl;
    }
    if (count) {
        encode(data, 2, used);
        encode(data + 2, 2, count);
        *bytes = used;
    }
    return 0;
}
