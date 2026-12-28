// Costing a package must not open destination files, prepare an archive,
// enter an action DLL, or grant a restricted handle installation rights.
static u32 cost_load(MsiPlan *p) {
    if (p->session->index >= MsiBooks)
        return 50; // no implicit external table reads
    if (msi_get(p->session, MSI_LITERAL("Installed")).n)
        return 50;
    unsigned flags = p->db->summary.field[15].number;
    if ((flags != 8 && flags != 10) || !msi_layout(p))
        return 50;
    p->compressed = !!(flags & 2);
    return 0;
}
static u32 cost_action(MsiPlan *p, unsigned action) {
    MsiSession *s = p->session;
    if (action != CostStart && s->cost_step + 1 != action)
        return 1627;
    if (action == CostStart)
        s->cost_step = s->cost_size = s->cost_enabled = s->cost_folders = 0;
    u32 status = cost_load(p);
    if (status)
        return status;
    if (action == CostStart) {
        MsiText level = msi_get(s, MSI_LITERAL("INSTALLLEVEL"));
        u32 value;
        if (level.n && !msi_decimal(level, &value))
            return 13;
    } else if (action == CostFiles) {
        if (!msi_file_cost(p))
            return 1603;
        s->cost_size = p->bytes;
    } else {
        if (!msi_file_cost(p) || p->bytes != s->cost_size)
            return 1603;
        for (unsigned i = 0; i < p->dirs->rows; i++)
            if (!msi_folder(p, i))
                return 50;
        if (!msi_select_components(p))
            return 50;
        // Only expose a complete set. The tables and component names
        // are pinned in the immutable database for the session lifetime.
        for (unsigned i = 0; i < p->dirs->rows; i++) {
            MsiDirectoryCost *out = s->cost_paths + i;
            MsiFolder *f = p->folders + i;
            out->key = msi_raw(p->dirs, i, 0);
            out->target_units = full_path(&f->target, 1, (u8 *)out->target);
            out->source_units = full_path(&f->source, 1, (u8 *)out->source);
        }
        s->cost_folders = p->dirs->rows;
        s->cost_enabled = p->enabled;
    }
    s->cost_step = action;
    return 0;
}
static u32 cost_query(unsigned id, const u64 *a) {
    MsiSession *s = msi_session(a[0]);
    if (!s)
        return 6;
    if (!a[1] || !a[2] || !a[3])
        return 87;
    unsigned length = 0;
    u32 status = msi_read_text(a[1], 1, &length);
    if (status)
        return status;
    if (!length || length > MsiPropertyName)
        return 87;
    MsiText key = {msi.scratch, length};
    MsiPlan plan = {.session = s, .db = msi_books + s->index};
    if (id == ApiMsiGetComponentStateW) {
        // A new session has no component selection data yet.
        if (!s->cost_step)
            return 1607;
        status = cost_load(&plan);
        if (status)
            return status;
        unsigned index = msi_find_named(&plan, plan.components, key);
        if (index == plan.components->rows)
            return 1607;
        u8 *current = access_at(a[2], 4, W), *action = access_at(a[3], 4, W);
        // Fresh packages only. Before finalization no component has
        // been selected. A selected local component is INSTALLSTATE_LOCAL.
        encode(current, 4, s->cost_step == CostDone ? 2 : ~0u);
        encode(action, 4, s->cost_step == CostDone && (s->cost_enabled & (1u << index)) ? 3 : ~0u);
        return 0;
    }
    if (msi_same(key, MSI_LITERAL("SourceDir")))
        key = MSI_LITERAL("TARGETDIR");
    if (s->cost_step != CostDone) {
        if (!s->cost_step || id != ApiMsiGetSourcePathW)
            return 267;
        // The compressed/loose media path is known before there is
        // a target. Resolve only its own Directory ancestry.
        status = cost_load(&plan);
        if (status)
            return status;
        unsigned index = msi_find_named(&plan, plan.dirs, key);
        if (index == plan.dirs->rows)
            return 267;
        plan.source_only = 1;
        if (!msi_folder(&plan, index))
            return 50;
        u16 source[PathUnits];
        unsigned units = full_path(&plan.folders[index].source, 1, (u8 *)source);
        return msi_copy_text(source, units, 1, a[2], a[3]);
    }
    MsiText path = msi_cost_path(s, key, id == ApiMsiGetSourcePathW);
    if (!path.n)
        return 267;
    return msi_copy_text(path.s, path.n, 1, a[2], a[3]);
}
