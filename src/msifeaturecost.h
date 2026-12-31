// Model fresh, file-only feature costs on the single guest volume. The
// returned unit is 512 bytes. Each file consumes whole volume clusters,
// even when two files share one compressed cabinet block.
static u32 msi_fresh_cost_path(MsiSession *s, MsiText dir, MsiText leaf) {
    MsiText folder = msi_cost_path(s, dir, 0);
    ResolvedPath path;
    if (!folder.n || !resolve_counted((const u8 *)folder.s, 2 * folder.n, 0, &path) ||
        !msi_leaf(&path.relative, leaf, 0))
        return 50;
    Message m = {.op = AttributesDisk};
    put_path(&m, &path.relative);
    // Existing files need replacement and version costing. Do not count
    // them as fresh allocations, or disclose host disk metadata.
    if (rpc(&m) != ~0u)
        return 50;
    return m.error == 2 || m.error == 3 ? 0 : m.error ? m.error : 13;
}
static u32 msi_feature_cost(unsigned id, const u64 *a) {
    MsiSession *s = msi_session(a[0]);
    if (!s)
        return 6;
    if (!a[1] || !a[4])
        return 87;
    if (s->cost_step != CostDone)
        return 1627;
    unsigned tree = a[2];
    int state = (int)(u32)a[3];
    if (tree > 2 || (state != -1 && state != 2 && state != 3 && state != 4 && state != 5))
        return 87;
    MsiData *db = msi_books + s->index;
    MsiTable *features = msi_table(db, MSI_LITERAL("Feature"));
    MsiTable *components = msi_table(db, MSI_LITERAL("Component"));
    MsiTable *links = msi_table(db, MSI_LITERAL("FeatureComponents"));
    MsiTable *files = msi_table(db, MSI_LITERAL("File"));
    if (!features || !components || !links || !files || !features->data || !components->data ||
        !links->data || !files->data || features->rows > ChoiceFeatures ||
        components->rows > ChoiceComponents || files->rows > FileCount)
        return MsiInvalid;
    unsigned index;
    u32 status = msi_selection_index(db, features, a[1], id == ApiMsiGetFeatureCostW, 1606, &index);
    if (status)
        return status;
    if (state == 4 || msi_get(s, MSI_LITERAL("Installed")).n ||
        msi_table(db, MSI_LITERAL("ReserveCost")) || msi_table(db, MSI_LITERAL("DuplicateFile")) ||
        msi_table(db, MSI_LITERAL("MoveFile")) || msi_table(db, MSI_LITERAL("Shortcut")))
        return 50;
    unsigned root = 1u << index;
    unsigned wanted = tree == 2 ? s->choices.path[index] : root;
    if (tree == 1)
        for (unsigned i = 0; i < features->rows; ++i)
            if (s->choices.path[i] & root)
                wanted |= 1u << i;
    // Collect the union before counting files. A shared component may
    // be linked to a parent and its child in the same requested tree.
    u64 members = 0;
    for (unsigned i = 0; i < links->rows; ++i) {
        unsigned f = msi_row_key(features, msi_raw(links, i, 0));
        unsigned c = msi_row_key(components, msi_raw(links, i, 1));
        if (f >= features->rows || c >= components->rows)
            return MsiInvalid;
        if (wanted & (1u << f))
            members |= 1ull << c;
    }
    members &= state == -1 ? s->cost_enabled : state == 2 ? 0 : s->choices.eligible;
    u64 sectors = 0;
    for (unsigned i = 0; i < files->rows; ++i) {
        unsigned c = msi_row_key(components, msi_raw(files, i, 1));
        if (c >= components->rows)
            return MsiInvalid;
        if (!(members & (1ull << c)))
            continue;
        int bytes = msi_int(files, i, 3);
        if (bytes < 0)
            return MsiInvalid;
        status = msi_fresh_cost_path(s, db->strings[msi_raw(components, c, 2)],
                                     db->strings[msi_raw(files, i, 2)]);
        if (status)
            return status;
        sectors += ((u64)bytes + ClusterBytes - 1) / ClusterBytes * SectorsPerCluster;
    }
    if (sectors > 0x7fffffff)
        return 534;
    save(a[4], 4, sectors);
    return 0;
}
