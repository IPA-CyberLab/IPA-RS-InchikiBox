// Resolve DuplicateFile rows without opening a guest path. Only a locally
// selected File from this same verified cabinet can supply the bytes.
static int msi_plan_duplicates(MsiPlan *p, unsigned selected) {
    p->action_stop = "duplicate-layout";
    MsiTable *t = msi_table(p->db, MSI_LITERAL("DuplicateFile"));
    if (!p->archive || !p->registration || !p->costed ||
        !msi_columns_limit(t, "FileKey Component_ File_ DestName DestFolder", 0, 1, MsiRows))
        return 0;
    for (unsigned i = 0; i < t->rows; ++i) {
        p->action_stop = "duplicate-source";
        unsigned owner = msi_row_key(p->components, msi_raw(t, i, 1));
        unsigned row = msi_row_key(p->files, msi_raw(t, i, 2));
        if (owner >= p->components->rows || owner >= 64 || row >= p->files->rows)
            return 0;
        if (!(p->enabled & (1ull << owner)))
            continue;
        unsigned seq = msi_int(p->files, row, 7);
        if (!seq || seq > FileCount || !(selected & (1u << (seq - 1))))
            return 0;
        unsigned component = msi_row_key(p->components, msi_raw(p->files, row, 1));
        if (component >= p->components->rows)
            return 0;
        unsigned origin = msi_row_key(p->dirs, msi_raw(p->components, component, 2));
        if (origin >= p->dirs->rows || !p->folders[origin].include)
            return 0;
        p->action_stop = "duplicate-destination";
        unsigned dir = msi_row_key(p->dirs, msi_raw(t, i, 4));
        // Directory resolution is fixed at costing. Arbitrary paths from
        // other properties are not supported by this profile.
        if (dir >= p->dirs->rows || !p->folders[dir].resolved)
            return 0;
        MsiText old = msi_field(p, p->files, row, 2), leaf = msi_field(p, t, i, 3);
        Name source = p->folders[origin].target, target = p->folders[dir].target;
        if (!msi_leaf(&source, old, 0) || !msi_leaf(&target, leaf.n ? leaf : old, 0))
            return 0;
        if (same_disk_name(&source, &target))
            continue;
        p->action_stop = "duplicate-capacity";
        unsigned size = msi_int(p->files, row, 3);
        if (!size || p->additions >= FileCount || p->added_bytes > archive_capacity ||
            size > archive_capacity - p->added_bytes)
            return 0;
        MsiCopy *copy = &p->copies[seq - 1];
        if (!copy->size) {
            p->action_stop = "duplicate-workspace";
            if (!install_copies || p->copy_bytes > install_copy_capacity ||
                size > install_copy_capacity - p->copy_bytes)
                return 0;
            copy->start = p->copy_bytes;
            copy->size = size;
            p->copy_bytes += size;
        }
        p->action_stop = "duplicate-folder";
        if (!msi_add_target(p, dir))
            return 0;
        p->extra[p->additions++] = (MsiAttachment){.name = target, .size = size, .copy = seq};
        p->added_bytes += size;
    }
    return 1;
}
