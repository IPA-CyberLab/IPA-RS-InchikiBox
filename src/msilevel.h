#include "msicomponent.h"
// Selection changes affect this package session only. Keep descriptor
// ownership, source path resolution and permission to install separate.
static u32 msi_set_choice(unsigned id, const u64 *a) {
    MsiSession *s = msi_session(a[0]);
    if (!s)
        return 6;
    int level = id == ApiMsiSetInstallLevel;
    MsiChoices *choices = &s->choices;
    if (s->cost_step != CostDone)
        return level ? 1627 : 1606;
    if (choices->frozen)
        return 50;
    MsiData *db = msi_books + s->index;
    MsiTable *features = msi_table(db, MSI_LITERAL("Feature"));
    MsiTable *components = msi_table(db, MSI_LITERAL("Component"));
    MsiTable *links = msi_table(db, MSI_LITERAL("FeatureComponents"));
    if (!features || !components || !links || !features->data || !components->data ||
        !links->data || features->rows > ChoiceFeatures || components->rows > ChoiceComponents)
        return MsiInvalid;
    unsigned selected = s->cost_features, removed = choices->removed;
    unsigned threshold = choices->threshold, affected = 0;
    if (level) {
        int value = (int)(u32)a[1];
        if (value > 32767)
            return 87;
        if (value > 0)
            threshold = value;
        selected = level_selection(choices, features->rows, threshold);
        removed = 0;
    } else {
        unsigned i;
        u32 status =
            msi_selection_index(db, features, a[1], id == ApiMsiSetFeatureStateW, 1606, 2711, &i);
        if (status)
            return status;
        u32 state = a[2];
        if (state != 2 && state != 3)
            return state == 1 || state == 4 ? 50 : 87;
        // The parent must already be selected. Never enable a level-zero
        // feature or a descendant of one, even by direct request.
        unsigned bit = 1u << i;
        if (state == 3 && (!choices->levels[i] || (choices->path[i] & ~(selected | bit))))
            return 1627;
        unsigned available = 0;
        for (unsigned j = 0; j < features->rows; j++)
            if (choices->levels[j])
                available |= 1u << j;
        for (unsigned j = 0; j < features->rows; j++) {
            if (!(choices->path[j] & bit))
                continue;
            if (state == 2 || !(choices->path[j] & ~available))
                affected |= 1u << j;
        }
        if (state == 3) {
            selected |= affected;
            removed &= ~affected;
        } else {
            selected &= ~affected;
            removed |= affected;
        }
    }
    // Shared components stay local as long as any selected feature still
    // uses them. A false component condition survives every selection edit.
    u64 local = 0, absent = 0, direct = level ? 0 : choices->direct;
    for (unsigned i = 0; i < links->rows; i++) {
        unsigned f = msi_row_key(features, msi_raw(links, i, 0));
        unsigned c = msi_row_key(components, msi_raw(links, i, 1));
        if (f == features->rows || c == components->rows)
            return MsiInvalid;
        if (affected & (1u << f))
            direct &= ~(1ull << c);
        if (selected & (1u << f))
            local |= 1ull << c;
        if (removed & (1u << f))
            absent |= 1ull << c;
    }
    if (level && (int)(u32)a[1] > 0) {
        u32 status = msi_set_unsigned(s, MSI_LITERAL("INSTALLLEVEL"), threshold);
        if (status)
            return status;
    }
    choices->threshold = threshold;
    choices->removed = removed;
    // Feature edits only recompute direct requests for components in
    // their subtrees. A new install level recomputes the whole selection.
    choices->direct = direct;
    choices->absent = (choices->absent & direct) | (absent & choices->eligible & ~local & ~direct);
    s->cost_features = selected;
    s->cost_enabled = (s->cost_enabled & direct) | (local & choices->eligible & ~direct);
    return 0;
}
