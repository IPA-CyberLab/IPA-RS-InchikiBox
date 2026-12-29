// One synchronous Binary-table DLL entry, in-script and NoImpersonate.
// This is a virtual installation identity, never a host credential.
// Planning cannot invoke DllMain or expose the live property collection.
static u32 msi_plan_scheduled(MsiPlan *p, MsiText name, MsiTable *custom, unsigned row,
                              unsigned number, unsigned completed, unsigned skipped) {
    if (!p->session->assignment || p->session->assignment != package_request ||
        package_request != assigned_request || !number)
        return msi_dll_stop(p, 1625, "scheduled-assignment");
    MsiText source = msi_field(p, custom, row, 2), target = msi_field(p, custom, row, 3);
    unsigned index;
    Export *entry;
    u32 status = msi_dll_entry(p, source, target, &index, &entry);
    if (status)
        return status;
    MsiText data = msi_get(p->session, name);
    if (data.n > MsiStringMax)
        return 8;
    if (data.n)
        memcpy(p->scheduled.data, data.s, data.n * 2);
    p->scheduled.units = data.n;
    p->scheduled.source = source;
    p->scheduled.target = target;
    p->scheduled.name = name;
    p->scheduled.number = number;
    p->scheduled.completed = completed;
    p->scheduled.skipped = skipped;
    return 0;
}
static u32 msi_run_scheduled(MsiPlan *p) {
    if (!p->archive || !p->scheduled.number || !package_request || script_floor ||
        p->session->assignment != package_request || package_request != assigned_request)
        return 1625;
    script_floor = MsiStart + msi.issued * MsiHandles;
    script_package = p->session->token;
    script_data = (MsiText){p->scheduled.data, p->scheduled.units};
    p->action_stop = 0;
    u32 status = msi_call_dll(p, p->scheduled.source, p->scheduled.target);
    for (unsigned i = 0; i < MsiHandles; i++) {
        MsiObject *o = msi.handles + i;
        if (o->token >= script_floor && o->kind == MsiRecord)
            msi_close_handle(o);
    }
    script_data = (MsiText){0};
    script_floor = script_package = 0;
    memset(p->scheduled.data, 0, sizeof p->scheduled.data);
    if (status)
        return msi_sequence_error(p->scheduled.name, p->scheduled.number, 3073, status,
                                  p->scheduled.completed, p->scheduled.skipped, p->action_stop);
    return 0;
}
