// Accept only the two synchronous, deferred, non-impersonating EXE
// actions explicitly pinned by the operator. Expand while costing data
// and the original property scope are still available. Do not run here.
static u32 msi_plan_program(MsiPlan *p, MsiText name, MsiTable *t, unsigned row, unsigned kind) {
    if (!deferred.slot || kind != deferred.kind ||
        !msi_same(name, (MsiText){deferred.action.ch, units(&deferred.action)}))
        return 50;
    if (p->program || !p->session->assignment || p->session->assignment != package_request)
        return 1625;
    MsiText dir = msi_cost_path(p->session, msi_field(p, t, row, 2), 0);
    u16 text[CommandUnits];
    unsigned n = full_path(&deferred.directory, 1, (u8 *)text);
    if (!msi_same(dir, (MsiText){text, n}))
        return 1625;
    u32 status = msi_expand_property(p->session, msi_field(p, t, row, 3), text,
                                     CommandUnits - 1, &n);
    if (status)
        return status;
    if (!msi_same((MsiText){text, n}, (MsiText){deferred.command, deferred.units}))
        return 1625;
    MsiTable *files = msi_table(p->db, MSI_LITERAL("File"));
    if (!files || !files->data ||
        !msi_columns(files, "File Component_ FileName FileSize Version Language Attributes Sequence",
                     0xc8, 1))
        return 50;
    unsigned matches = 0;
    const GuestImage *image = image_paths + deferred.slot;
    for (unsigned i = 0; i < files->rows; ++i) {
        n = 0;
        status = msi_formatted_path(p->session, msi_field(p, files, i, 0), 1, text, PathUnits, &n);
        if (status)
            return status;
        if (!msi_same((MsiText){image->path, image->length}, (MsiText){text, n}))
            continue;
        if ((unsigned)msi_int(files, i, 3) != deferred.bytes)
            return 1625;
        matches++;
    }
    if (matches != 1)
        return 1625;
    p->program = kind;
    return 0;
}
