// Implement a single machine Path append on a fresh, assigned product.
// Validate the costed directory identity, the expansion in this property
// scope and the private volume path independently. No host path search.
static int msi_machine_path(MsiText name) {
    if (name.n != 7)
        return 0;
    unsigned flags = 0;
    for (unsigned i = 0; i < 3; ++i) {
        unsigned c = name.s[i];
        flags |= c == '=' ? 1 : c == '-' ? 2 : c == '*' ? 4 : 0;
    }
    for (unsigned i = 0; i < 4; ++i)
        if (fold_ascii_name(name.s[i + 3]) != fold_ascii_name(env_path_name.ch[i]))
            return 0;
    return flags == 7;
}
static u32 msi_plan_environment(MsiPlan *p) {
    p->action_stop = "environment-assignment";
    if (!p->session->assignment || p->session->assignment != package_request)
        return 1625;
    p->action_stop = "environment-table";
    MsiTable *t;
    u32 status = msi_action_table(p, MSI_LITERAL("Environment"), &t);
    if (status)
        return status;
    if (!msi_columns_limit(t, "Environment Name Value Component_", 0, 1, MsiRows))
        return 50;
    unsigned changed = 0;
    for (unsigned i = 0; i < t->rows; ++i) {
        int local;
        p->action_stop = "environment-component";
        status = msi_selected_row(p, msi_raw(t, i, 3), &local);
        if (status)
            return status;
        if (!local)
            continue;
        p->action_stop = "environment-path";
        if (!msi_machine_path(msi_field(p, t, i, 1)))
            return 50;
        if (changed++)
            return 183;
        MsiText text = msi_field(p, t, i, 2);
        if (text.n < 7 || !msi_same((MsiText){text.s, 5}, MSI_LITERAL("[~];[")) ||
            text.s[text.n - 1] != ']')
            return 50;
        MsiText field = {text.s + 5, text.n - 6};
        for (unsigned j = 0; j < field.n; ++j)
            if (!msi_name_char(field.s[j], !j))
                return 50;
        p->action_stop = "environment-directory";
        MsiText dir = msi_cost_path(p->session, field, 0);
        u16 expanded[PathUnits];
        unsigned n = 0;
        status = msi_expand_property(p->session, (MsiText){text.s + 4, text.n - 4},
                                     expanded, PathUnits, &n);
        if (status)
            return status;
        RegEdit edit = {.root = RegPathAppend};
        if (!msi_same((MsiText){expanded, n}, dir) || n <= RootLength + 2 ||
            !msi_same((MsiText){expanded, RootLength}, (MsiText){volume_root, RootLength}) ||
            expanded[RootLength] != '\\' || expanded[n - 1] != '\\' ||
            !disk_name(&edit.key, (const u8 *)(expanded + RootLength + 1),
                       2 * (n - RootLength - 2), 0) || !valid_path_folder(&edit.key))
            return 123;
        if (!product_reg_add(&p->reg_batch, &edit))
            return 8;
    }
    p->write_environment = 1;
    return 0;
}
