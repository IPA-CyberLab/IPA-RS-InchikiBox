// Model fresh, file-only feature costs on the single guest volume. The
// returned unit is 512 bytes. Each file consumes whole volume clusters,
// even when two files share one compressed cabinet block.
static u32 msi_fresh_cost_path(MsiSession *s, MsiText dir, MsiText leaf, Name *name) {
    MsiText folder = msi_cost_path(s, dir, 0);
    ResolvedPath path;
    if (!folder.n || !resolve_counted((const u8 *)folder.s, 2 * folder.n, 0, &path) ||
        !msi_leaf(&path.relative, leaf, 0))
        return 50;
    *name = path.relative;
    Message m = {.op = AttributesDisk};
    put_path(&m, &path.relative);
    // Existing files need replacement and version costing. Do not count
    // them as fresh allocations, or disclose host disk metadata.
    if (rpc(&m) != ~0u)
        return 50;
    return m.error == 2 || m.error == 3 ? 0 : m.error ? m.error : 13;
}
// A standalone, non-mutating file-space check. Never run actions or
// obtain an installation grant. A later deployment must recheck paths
// and free space in the broker's atomic commit.
static __attribute__((noinline)) u32 msi_check_space(MsiSession *s, int publish) {
    // IGNORE_MACHINE sessions cannot inspect a volume. No probe or
    // commit request is sent to the broker through this handle.
    if (s->restricted)
        return 1626;
    if (s->cost_step != CostDone || msi_get(s, MSI_LITERAL("Installed")).n)
        return 1627;
    MsiData *db = msi_books + s->index;
    static const MsiText supported[] = {MSI_LITERAL("Property"),
                                        MSI_LITERAL("Directory"),
                                        MSI_LITERAL("Component"),
                                        MSI_LITERAL("Feature"),
                                        MSI_LITERAL("FeatureComponents"),
                                        MSI_LITERAL("File"),
                                        MSI_LITERAL("Media"),
                                        MSI_LITERAL("InstallExecuteSequence"),
                                        MSI_LITERAL("Condition")};
    if (publish)
        s->space_checked = s->space_short = 0;
    for (unsigned i = 0; i < db->count; i++)
        if (!msi_table_named(db->tables[i].name, supported, sizeof supported / sizeof(*supported)))
            return 50;
    MsiTable *components = msi_table(db, MSI_LITERAL("Component"));
    MsiTable *files = msi_table(db, MSI_LITERAL("File"));
    if (!files || !files->data || !components || !components->data || files->rows > FileCount ||
        components->rows > ChoiceComponents)
        return 50;
    Name paths[FileCount];
    unsigned count = 0;
    u64 total = 0;
    u32 units[ChoiceComponents] = {0};
    for (unsigned i = 0; i < files->rows; ++i) {
        unsigned c = msi_row_key(components, msi_raw(files, i, 1));
        int bytes = msi_int(files, i, 3);
        if (c >= components->rows || bytes < 0)
            return MsiInvalid;
        u64 bit = 1ull << c;
        if (!(s->choices.eligible & bit))
            continue;
        u32 status = msi_fresh_cost_path(s, db->strings[msi_raw(components, c, 2)],
                                         db->strings[msi_raw(files, i, 2)], &paths[count]);
        if (status)
            return status;
        for (unsigned k = 0; k < count; k++)
            if (same_disk_name(&paths[count], &paths[k]))
                return 50;
        count++;
        u64 sectors = ((u64)bytes + ClusterBytes - 1) / ClusterBytes * SectorsPerCluster;
        if (sectors + units[c] > 0x7fffffff)
            return 534;
        units[c] += sectors;
        if (s->cost_enabled & bit)
            total += sectors;
    }
    Message m = {0};
    if (!volume_query(&m))
        return m.error ? m.error : 13;
    int insufficient = total > (m.b - m.a) / SectorBytes;
    if (publish) {
        // InstallValidate publishes a consistent snapshot. Verification
        // alone must not freeze choices or expose tentative costs.
        memcpy(s->component_sectors, units, sizeof units);
        s->space_short = insufficient;
        s->space_checked = 1;
        s->choices.frozen = 1;
    }
    return insufficient ? 1603 : 0;
}
static u32 msi_verify_space(const u64 *a) {
    MsiSession *s = msi_session(a[0]);
    return s ? msi_check_space(s, 0) : 6;
}
// Enumerate a named component on the one writable guest drive. A fresh
// file needs no backup or temporary guest allocation. Machine cache
// costs for the whole installation are outside this model.
static u32 msi_component_cost(unsigned id, const u64 *a) {
    MsiSession *s = msi_session(a[0]);
    if (!s)
        return 6;
    if (!a[4] || !a[5] || !a[6] || !a[7])
        return 87;
    if (s->cost_step != CostDone || !s->space_checked)
        return 1626;
    int wide = id == ApiMsiEnumComponentCostsW;
    if (!a[1] || !load(a[1], wide ? 2 : 1))
        return 50;
    int state = (int)(u32)a[3];
    if (state != -1 && state != 2 && state != 3 && state != 4 && state != 5)
        return 87;
    MsiData *db = msi_books + s->index;
    MsiTable *components = msi_table(db, MSI_LITERAL("Component"));
    if (!components || !components->data || components->rows > ChoiceComponents)
        return MsiInvalid;
    unsigned row;
    u32 status = msi_selection_index(db, components, a[1], wide, 1607, 0, &row);
    if (status)
        return status;
    if ((u32)a[2])
        return 259;
    int local = state == 3 || (state == 5 && (s->cost_enabled & (1ull << row)));
    static const u16 drive[] = {'C', ':'};
    status = msi_copy_text(drive, 2, wide, a[4], a[5]);
    save(a[6], 4, local ? s->component_sectors[row] : 0);
    save(a[7], 4, 0);
    return status;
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
    u32 status =
        msi_selection_index(db, features, a[1], id == ApiMsiGetFeatureCostW, 1606, 2711, &index);
    if (status) {
        if (status == 1606)
            save(a[4], 4, 0);
        return status;
    }
    if (msi_get(s, MSI_LITERAL("Installed")).n || msi_table(db, MSI_LITERAL("ReserveCost")) ||
        msi_table(db, MSI_LITERAL("DuplicateFile")) || msi_table(db, MSI_LITERAL("MoveFile")) ||
        msi_table(db, MSI_LITERAL("Shortcut")))
        return 50;
    // CostFinalize has chosen the components, but disk space can
    // still be unknown. Do not expose a provisional sum as a result.
    if (!s->space_checked) {
        save(a[4], 4, state >= 2 && state <= 4 ? MsiNull : 0);
        return 0;
    }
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
    u64 sectors = 0;
    if (state == 3)
        for (unsigned i = 0; i < components->rows; i++)
            if (members & (1ull << i))
                sectors += s->component_sectors[i];
    if (sectors > 0x7fffffff)
        return 534;
    save(a[4], 4, sectors);
    return 0;
}
