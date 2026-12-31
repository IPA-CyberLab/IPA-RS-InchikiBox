// Lookups are confined to the immutable tables that CostFinalize
// validated. Neither a stale handle nor a missing key changes the plan.
static u32 msi_selection_index(MsiData *db, MsiTable *t, u64 address, int wide, unsigned missing,
                               unsigned code, unsigned *index) {
    if (!address)
        return 87;
    unsigned n;
    u32 status = msi_read_text(address, wide, &n);
    if (status)
        return status;
    MsiText key = {msi.scratch, n};
    for (unsigned i = 0; i < t->rows; ++i) {
        if (msi_same(key, db->strings[msi_raw(t, i, 0)])) {
            *index = i;
            return 0;
        }
    }
    return msi_missing(missing, code, key);
}
static u32 msi_set_component(unsigned id, const u64 *a) {
    MsiSession *s = msi_session(a[0]);
    if (!s)
        return 6;
    if (s->cost_step != CostDone)
        return 1607;
    MsiChoices *choices = &s->choices;
    if (choices->frozen)
        return 50;
    MsiData *db = msi_books + s->index;
    MsiTable *components = msi_table(db, MSI_LITERAL("Component"));
    if (!components || !components->data || components->rows > ChoiceComponents)
        return MsiInvalid;
    unsigned row;
    u32 status =
        msi_selection_index(db, components, a[1], id == ApiMsiSetComponentStateW, 1607, 2709, &row);
    if (status)
        return status;
    u32 state = a[2];
    if (state != 2 && state != 3)
        return state == 4 ? 50 : 87;
    u64 bit = 1ull << row;
    // A condition excluded at costing cannot be overridden by an action.
    if (state == 3 && !(choices->eligible & bit))
        return 1627;
    choices->direct |= bit;
    if (state == 3) {
        s->cost_enabled |= bit;
        choices->absent &= ~bit;
    } else {
        s->cost_enabled &= ~bit;
        choices->absent |= bit;
    }
    return 0;
}
