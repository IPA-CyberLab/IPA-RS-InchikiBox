// Cost a fresh, explicitly mounted package without constructing an
// installation plan. More components can participate in selection than
// fit in a deployment transaction. These masks never grant file access.
static u32 cost_media_load(MsiPlan *p) {
    int selection = msi_installer_thread() && (package_machine & StagePackageFiles) &&
                    (package_machine & SelectPackageFiles);
    int machine = install_service && msi_installer_thread() && !p->session->restricted &&
                  !(package_machine & (StagePackageFiles | SelectPackageFiles));
    if ((!query_media && !selection && !machine) || p->session->index != MsiBooks || !msi_external)
        return 50;
    if (p->db->summary.field[15].number != 2 && p->db->summary.field[15].number != 10)
        return 50;
    p->compressed = 1;
    u32 status = msi_media_members(p);
    if (status)
        return status;
    p->dirs = msi_table(p->db, MSI_LITERAL("Directory"));
    p->features = msi_table(p->db, MSI_LITERAL("Feature"));
    p->components = msi_table(p->db, MSI_LITERAL("Component"));
    p->links = msi_table(p->db, MSI_LITERAL("FeatureComponents"));
    MsiTable *conditions = msi_table(p->db, MSI_LITERAL("Condition"));
    MsiTable *required[] = {p->dirs, p->features, p->components, p->links, conditions};
    for (unsigned i = 0; i < 4 + !!conditions; i++) {
        if (!required[i])
            return 50;
        status = msi_catalog_load(msi_external, p->db, required[i]);
        if (status)
            return status;
    }
    if (!msi_columns(p->dirs, "Directory Directory_Parent DefaultDir", 0, 1) ||
        !msi_columns_limit(p->features,
            "Feature Feature_Parent Title Description Display Level Directory_ Attributes",
            0xb0, 1, ChoiceFeatures) ||
        !msi_columns_limit(p->components,
            "Component ComponentId Directory_ Attributes Condition KeyPath", 8, 1,
            ChoiceComponents) ||
        !msi_columns_limit(p->links, "Feature_ Component_", 0, 3, MsiRows) ||
        (conditions && !msi_columns_limit(conditions, "Feature_ Level Condition", 2, 3, MsiRows)))
        return 50;
    for (unsigned i = 0; i < p->files->rows; i++)
        if (msi_row_key(p->components, msi_raw(p->files, i, 1)) == p->components->rows)
            return MsiInvalid;
    return 0;
}
static unsigned level_selection(const MsiChoices *choices, unsigned count, unsigned level) {
    unsigned active = 0, selected = 0;
    for (unsigned i = 0; i < count; i++)
        if (choices->levels[i] && choices->levels[i] <= level)
            active |= 1u << i;
    for (unsigned i = 0; i < count; i++)
        if (!(choices->path[i] & ~active))
            selected |= 1u << i;
    return selected;
}
static u32 cost_media_features(MsiPlan *p, unsigned *selected) {
    const MsiText overrides[] = {
        MSI_LITERAL("ADDLOCAL"), MSI_LITERAL("REMOVE"), MSI_LITERAL("REINSTALL"),
        MSI_LITERAL("ADDSOURCE"), MSI_LITERAL("ADVERTISE"), MSI_LITERAL("ADDDEFAULT"),
        MSI_LITERAL("COMPADDLOCAL"), MSI_LITERAL("COMPADDSOURCE"), MSI_LITERAL("COMPADDDEFAULT"),
        MSI_LITERAL("FILEADDLOCAL"), MSI_LITERAL("FILEADDSOURCE"), MSI_LITERAL("FILEADDDEFAULT"),
        MSI_LITERAL("Preselected"), MSI_LITERAL("TRANSFORMS")};
    MsiSession *s = p->session;
    for (unsigned i = 0; i < sizeof(overrides) / sizeof(*overrides); i++)
        if (msi_get(s, overrides[i]).n)
            return 50;
    unsigned threshold = 1;
    MsiText level = msi_get(s, MSI_LITERAL("INSTALLLEVEL"));
    if (level.n && !msi_decimal(level, &threshold))
        return 13;
    if (threshold > 32767)
        return 50;
    p->choices.threshold = threshold;
    unsigned *levels = p->choices.levels;
    unsigned parent[ChoiceFeatures], count = p->features->rows;
    for (unsigned i = 0; i < count; i++) {
        unsigned up = msi_raw(p->features, i, 1), folder = msi_raw(p->features, i, 6);
        unsigned flags = msi_int(p->features, i, 7);
        parent[i] = up ? msi_row_key(p->features, up) : count;
        levels[i] = msi_int(p->features, i, 5);
        // Local only. Disallow-advertise and UI absence restrictions
        // require no run-from-source or advertised components.
        if ((flags & ~24u) || levels[i] > 32767 || (up && parent[i] == count) ||
            (folder && msi_row_key(p->dirs, folder) == p->dirs->rows))
            return 50;
    }
    MsiTable *t = msi_table(p->db, MSI_LITERAL("Condition"));
    unsigned changed = 0;
    for (unsigned i = 0; t && i < t->rows; i++) {
        unsigned f = msi_row_key(p->features, msi_raw(t, i, 0));
        unsigned value = msi_int(t, i, 1);
        if (f == count || value > 32767)
            return MsiInvalid;
        unsigned match = msi_condition(s, msi_field(p, t, i, 2));
        if (match == ConditionError || match == ConditionNone)
            return 13;
        if (!match)
            continue;
        if (changed & (1u << f))
            return 50; // ambiguous overlapping conditions
        changed |= 1u << f;
        levels[f] = value;
    }
    for (unsigned i = 0; i < count; i++) {
        // Validate the full parent chain even for disabled descendants.
        unsigned seen = 0;
        for (unsigned j = i; j != count; j = parent[j]) {
            if (seen & (1u << j))
                return MsiInvalid;
            seen |= 1u << j;
        }
        p->choices.path[i] = seen;
    }
    *selected = level_selection(&p->choices, count, threshold);
    return 0;
}
static u32 cost_media_components(MsiPlan *p, unsigned features, u64 *enabled) {
    u64 attached = 0, candidates = 0;
    for (unsigned i = 0; i < p->links->rows; i++) {
        unsigned f = msi_row_key(p->features, msi_raw(p->links, i, 0));
        unsigned c = msi_row_key(p->components, msi_raw(p->links, i, 1));
        if (f == p->features->rows || c == p->components->rows)
            return MsiInvalid;
        attached |= 1ull << c;
        if (features & (1u << f))
            candidates |= 1ull << c;
    }
    *enabled = 0;
    for (unsigned i = 0; i < p->components->rows; i++) {
        unsigned attr = msi_int(p->components, i, 3);
        if (!(attached & (1ull << i)) || (attr & ~260u) ||
            msi_row_key(p->dirs, msi_raw(p->components, i, 2)) == p->dirs->rows)
            return 50;
        unsigned match = msi_condition(p->session, msi_field(p, p->components, i, 4));
        if (match == ConditionError)
            return 13;
        if (match)
            p->choices.eligible |= 1ull << i;
        if (match && (candidates & (1ull << i)))
            *enabled |= 1ull << i;
    }
    return 0;
}
