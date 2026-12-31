// Costing a package must not open destination files, prepare an archive,
// enter an action DLL, or grant a restricted handle installation rights.
#include "msichoice.h"
static u32 cost_load(MsiPlan *p) {
    if (msi_get(p->session, MSI_LITERAL("Installed")).n)
        return 50;
    if (p->session->index == MsiBooks)
        return cost_media_load(p);
    unsigned flags = p->db->summary.field[15].number;
    if ((flags != 8 && flags != 10) || !msi_layout(p))
        return 50;
    p->compressed = !!(flags & 2);
    return 0;
}
// The fresh-install default for a feature whose information was
// acquired before costing is ABSENT. Retain the original levels for
// explicit changes, and keep components still required by a sibling.
static u32 cost_initial_info(MsiPlan *p, unsigned *features, u64 *enabled) {
    unsigned early = p->session->cost_info;
    if (!early)
        return 0;
    unsigned removed = 0;
    for (unsigned i = 0; i < p->features->rows; i++)
        if (p->choices.path[i] & early)
            removed |= 1u << i;
    unsigned selected = *features & ~removed;
    u64 local = 0, absent = 0;
    for (unsigned i = 0; i < p->links->rows; i++) {
        unsigned f = msi_row_key(p->features, msi_raw(p->links, i, 0));
        unsigned c = msi_row_key(p->components, msi_raw(p->links, i, 1));
        if (f == p->features->rows || c == p->components->rows)
            return MsiInvalid;
        if (selected & (1u << f))
            local |= 1ull << c;
        if (removed & (1u << f))
            absent |= 1ull << c;
    }
    p->choices.removed = removed;
    p->choices.absent = absent & p->choices.eligible & ~local;
    *features = selected;
    *enabled &= local;
    return 0;
}
static u32 cost_action(MsiPlan *p, unsigned action) {
    MsiSession *s = p->session;
    if (action != CostStart && s->cost_step + 1 != action)
        return 1627;
    if (action == CostStart) {
        s->space_checked = s->space_short = 0;
        memset(s->feature_attributes, 0, sizeof s->feature_attributes);
        s->cost_step = s->cost_size = s->cost_features = s->cost_enabled = s->cost_folders =
            s->changed_targets = 0;
    }
    u32 status = cost_load(p);
    if (status)
        return status;
    int media = s->index == MsiBooks;
    if (action == CostStart) {
        MsiText level = msi_get(s, MSI_LITERAL("INSTALLLEVEL"));
        u32 value;
        if (level.n && !msi_decimal(level, &value))
            return 13;
        s->cost_info = s->before_cost_info;
        s->before_cost_info = 0;
    } else if (action == CostFiles) {
        if (!media && !msi_file_cost(p))
            return 1603;
        s->cost_size = p->bytes;
    } else {
        if ((!media && !msi_file_cost(p)) || p->bytes != s->cost_size)
            return 1603;
        for (unsigned i = 0; i < p->dirs->rows; i++)
            if (!msi_folder(p, i))
                return 50;
        unsigned features;
        u64 enabled;
        if (media) {
            status = cost_media_features(p, &features);
            if (!status)
                status = cost_media_components(p, features, &enabled);
            if (status)
                return status;
        } else {
            if (!msi_select_components(p))
                return 50;
            features = p->chosen_features;
            enabled = p->enabled;
        }
        status = cost_initial_info(p, &features, &enabled);
        if (status)
            return status;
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
        s->cost_enabled = enabled;
        s->cost_features = features;
        s->choices = p->choices;
    }
    s->cost_step = action;
    return 0;
}
#include "msilevel.h"
#include "msifeaturecost.h"
#include "msitarget.h"
// Keep this standalone cost plan off the shared Installer API dispatch stack.
static __attribute__((noinline)) u32 cost_query(unsigned id, const u64 *a) {
    MsiSession *s = msi_session(a[0]);
    if (!s)
        return 6;
    if (!a[1] || !a[2] || !a[3])
        return 87;
    int wide = id == ApiMsiGetFeatureStateW || id == ApiMsiGetComponentStateW ||
               id == ApiMsiGetSourcePathW || id == ApiMsiGetTargetPathW;
    int source_path = id == ApiMsiGetSourcePathW || id == ApiMsiGetSourcePathA;
    unsigned length = 0;
    u32 status = msi_read_text(a[1], wide, &length);
    if (status)
        return status;
    if (!length || length > MsiPropertyName)
        return 87;
    MsiText key = {msi.scratch, length};
    MsiPlan plan = {.session = s, .db = msi_books + s->index};
    int feature = id == ApiMsiGetFeatureStateW || id == ApiMsiGetFeatureStateA;
    if (feature || id == ApiMsiGetComponentStateW || id == ApiMsiGetComponentStateA) {
        u32 missing = feature ? 1606 : 1607;
        if (!s->cost_step)
            return missing;
        int installed = -1, action = -1;
        if (s->cost_step == CostDone) {
            if (!cost_state(s, key, feature, &installed, &action))
                return msi_missing(missing, 2711, key);
        } else {
            status = cost_load(&plan);
            if (status)
                return status;
            MsiTable *t = feature ? plan.features : plan.components;
            if (msi_find_named(&plan, t, key) == t->rows)
                return msi_missing(missing, 2711, key);
        }
        access_at(a[2], 4, W);
        access_at(a[3], 4, W);
        save(a[2], 4, (u32)installed);
        save(a[3], 4, (u32)action);
        return 0;
    }
    // External compressed source paths have no host-directory mapping.
    if (s->index == MsiBooks && source_path)
        return 50;
    if (msi_same(key, MSI_LITERAL("SourceDir")))
        key = MSI_LITERAL("TARGETDIR");
    if (s->cost_step != CostDone) {
        if (!s->cost_step || !source_path)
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
        return msi_copy_text(source, units, wide, a[2], a[3]);
    }
    MsiText path = msi_cost_path(s, key, source_path);
    if (!path.n)
        return msi_missing(267, 2727, key);
    return msi_copy_text(path.s, path.n, wide, a[2], a[3]);
}
