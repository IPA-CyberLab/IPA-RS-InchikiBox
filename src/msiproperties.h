// A package session has its own mutable property set. The original Property
// table and all queries through database handles remain read-only.
enum { MsiPropertyCount = 128, MsiPropertyUnits = 8192 };
enum { CostStart = 1, CostFiles, CostDone };
enum { ChoiceFeatures = 16, ChoiceComponents = 64 };
// CostFinalize freezes the effective levels, parent paths and component
// conditions. Later selections may change the subset, never those constraints.
typedef struct {
    unsigned threshold, removed, frozen;
    unsigned levels[ChoiceFeatures], path[ChoiceFeatures];
    u64 eligible, absent, direct;
} MsiChoices;
typedef struct {
    unsigned offset, key, length;
} MsiProperty;
typedef struct {
    u32 key, target_units, source_units;
    u16 target[PathUnits], source[PathUnits];
} MsiDirectoryCost;
typedef struct {
    u32 token, restricted, index, count, used, restart_flags;
    u32 machine_source, assignment;
    u32 cost_step, cost_size, cost_features, cost_folders, changed_targets;
    u64 cost_enabled;
    MsiChoices choices;
    // Zero preserves the authored flags. Edits belong to this session.
    u8 feature_attributes[ChoiceFeatures];
    // Pre-cost feature information and the current cost cycle have
    // separate lifetimes. Neither is shared with another package handle.
    u32 before_cost_info, cost_info;
    u32 space_checked, space_short, component_sectors[ChoiceComponents];
    MsiDirectoryCost cost_paths[FileCount];
    MsiProperty entries[MsiPropertyCount];
    u16 text[MsiPropertyUnits];
} MsiSession;
static MsiSession msi_sessions[MsiBooks];
static u32 msi_ui_level = 1;
static MsiSession *msi_session(u32 handle) {
    MsiObject *o = msi_lookup(handle);
    return o && o->kind == MsiPackage ? msi_sessions + o->count : 0;
}
static MsiProperty *msi_find(MsiSession *session, MsiText key) {
    for (unsigned i = 0; i < session->count; i++) {
        MsiProperty *p = session->entries + i;
        if (msi_same(key, (MsiText){session->text + p->offset, p->key}))
            return p;
    }
    return 0;
}
static MsiText msi_cost_path(MsiSession *s, MsiText key, int source) {
    if (s->cost_step == CostDone)
        for (unsigned i = 0; i < s->cost_folders; i++) {
            const MsiDirectoryCost *p = s->cost_paths + i;
            if (msi_same(msi_books[s->index].strings[p->key], key))
                return source ? (MsiText){p->source, p->source_units}
                              : (MsiText){p->target, p->target_units};
        }
    return (MsiText){0};
}
static MsiText msi_get(MsiSession *session, MsiText key) {
    // This property describes an authorized installation. It is never
    // consulted to grant authority to a caller or a service.
    if (msi_same(key, MSI_LITERAL("Privileged"))) {
        if (session->assignment && session->assignment == assigned_request &&
            assigned_request == package_request && session->index == MsiBooks && !session->restricted)
            return MSI_LITERAL("1");
        return (MsiText){0};
    }
    if (session->cost_step) {
        if (msi_same(key, MSI_LITERAL("CostingComplete")))
            return session->cost_step == CostDone && session->space_checked ? MSI_LITERAL("1")
                                                                            : MSI_LITERAL("0");
        if (session->cost_step == CostDone && session->space_checked &&
            msi_same(key, MSI_LITERAL("OutOfDiskSpace")))
            return session->space_short ? MSI_LITERAL("1") : (MsiText){0};
        MsiText target = msi_cost_path(session, key, 0);
        if (target.n)
            return target;
    }
    MsiProperty *p = msi_find(session, key);
    if (!p)
        return (MsiText){0};
    return (MsiText){session->text + p->offset + p->key, p->length};
}
// The execute script cannot look up live session properties. UserSID is
// undefined on the target Windows version. Unset strings are empty.
static MsiText script_data;
static MsiText msi_visible_property(MsiSession *s, MsiText key) {
    if (!script_floor)
        return msi_get(s, key);
    if (s->token != script_package)
        return (MsiText){0};
    if (msi_same(key, MSI_LITERAL("CustomActionData")))
        return script_data;
    if (msi_same(key, MSI_LITERAL("ProductCode")))
        return msi_get(s, key);
    return (MsiText){0};
}
// Key and value must be external to the compacted session storage.
static u32 msi_assign(MsiSession *session, MsiText key, MsiText value) {
    if (!msi_name(key))
        return 87;
    // Database rows, type-51 setters and guest DLLs cannot assert or
    // erase the launcher's private decision.
    if (msi_same(key, MSI_LITERAL("Privileged")))
        return 5;
    MsiProperty *p = msi_find(session, key);
    unsigned prior = p ? p->key + p->length : 0;
    if (value.n && ((!p && session->count == MsiPropertyCount) ||
                    key.n + value.n > MsiPropertyUnits - session->used + prior))
        return 8;
    // The last resolved paths and component state remain observable
    // after ordinary property edits. Changing a directory explicitly
    // invalidates its dependants. INSTALL always recomputes from scratch.
    if (msi_cost_path(session, key, 0).n)
        session->cost_step = 0;
    if (p) {
        unsigned pos = p->offset;
        session->used -= prior;
        memmove(session->text + pos, session->text + pos + prior, 2 * (session->used - pos));
        memset(session->text + session->used, 0, 2 * prior);
        *p = session->entries[--session->count];
        for (unsigned i = 0; i < session->count; i++)
            if (session->entries[i].offset > pos)
                session->entries[i].offset -= prior;
    }
    if (value.n) {
        p = session->entries + session->count++;
        *p = (MsiProperty){session->used, key.n, value.n};
        memcpy(session->text + session->used, key.s, key.n * 2);
        session->used += key.n;
        memcpy(session->text + session->used, value.s, value.n * 2);
        session->used += value.n;
    }
    return 0;
}
static int msi_guid(MsiText t) {
    if (t.n != 38 || t.s[0] != '{' || t.s[37] != '}')
        return 0;
    for (unsigned i = 1; i < 37; i++) {
        u16 c = t.s[i];
        int dash = i == 9 || i == 14 || i == 19 || i == 24;
        if (dash ? c != '-' : !((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F')))
            return 0;
    }
    return 1;
}
static int assign_package_code(u16 *target, const char *text) {
    if (target[0])
        return 0;
    u16 key[38];
    for (unsigned i = 0; i < 38; i++) {
        if (!text[i])
            return 0;
        key[i] = (u8)text[i];
    }
    if (text[38] || !msi_guid((MsiText){key, 38}))
        return 0;
    memcpy(target, key, sizeof key);
    return 1;
}
static int msi_decimal(MsiText text, u32 *value) {
    if (!text.n)
        return 0;
    unsigned n = 0;
    for (unsigned i = 0; i < text.n; i++) {
        unsigned digit = text.s[i] - '0';
        if (digit > 9 || n > (~0u - digit) / 10)
            return 0;
        n = 10 * n + digit;
    }
    *value = n;
    return 1;
}
static int msi_version(MsiText t) {
    unsigned start = 0, parts = 0;
    for (unsigned i = 0; i <= t.n; i++) {
        if (i < t.n && t.s[i] != '.')
            continue;
        u32 n;
        if (!msi_decimal((MsiText){t.s + start, i - start}, &n) || n > (parts < 2 ? 255u : 65535u))
            return 0;
        parts++;
        start = i + 1;
    }
    return parts == 3 || parts == 4;
}
#include "msiproduct.h"
// Numeric properties use the same decimal representation as record fields.
static u32 msi_set_unsigned(MsiSession *s, MsiText key, u32 number) {
    if (number > 0x7fffffff)
        return MsiInvalid;
    MsiCell value = {.integer = number};
    u16 buf[12];
    unsigned n = msi_text(&value, buf, 12);
    return msi_assign(s, key, (MsiText){buf, n});
}
static u32 msi_environment(MsiSession *s) {
    // The in-process package session follows the calling executable's
    // manifest, including the current OS when explicitly declared.
    const u32 *v = versions[app_level].field;
    u32 version = v[VerMajor] * 100 + v[VerMinor];
    u32 level = arm ? GuestArmLevel : GuestX64Level;
    u32 err = msi_set_unsigned(s, MSI_LITERAL("VersionNT"), version);
    if (!err)
        err = msi_set_unsigned(s, MSI_LITERAL("VersionNT64"), version);
    if (!err)
        err = msi_set_unsigned(s, MSI_LITERAL("WindowsBuild"), v[VerBuild]);
    if (!err)
        err = msi_set_unsigned(s, MSI_LITERAL("ServicePackLevel"), v[VerSPMajor]);
    if (!err)
        err = msi_set_unsigned(s, MSI_LITERAL("ServicePackLevelMinor"), v[VerSPMinor]);
    if (!err)
        err = msi_set_unsigned(s, MSI_LITERAL("MsiNTProductType"), v[VerProduct]);
    if (!err)
        err = msi_assign(s, MSI_LITERAL("VersionMsi"), MSI_LITERAL("5.00"));
    if (!err)
        err = msi_set_unsigned(s, MSI_LITERAL("UILevel"), msi_ui_level == 1 ? 3 : msi_ui_level);
    // Both native 64-bit reference processes report their processor
    // level under both spellings, including Windows 11 on Arm.
    if (!err)
        err = msi_set_unsigned(s, MSI_LITERAL("Msix64"), level);
    if (!err)
        err = msi_set_unsigned(s, MSI_LITERAL("MsiAMD64"), level);
    return err;
}
static u32 msi_load_properties(MsiSession *s, MsiData *db) {
    MsiTable *props = msi_table(db, MSI_LITERAL("Property"));
    if (!props || props->count != 2 || !msi_same(props->columns[0].name, MSI_LITERAL("Property")) ||
        !msi_same(props->columns[1].name, MSI_LITERAL("Value")) ||
        !(props->columns[0].type & MsiStringType) || !(props->columns[1].type & MsiStringType) ||
        !msi_summary(db))
        return MsiInvalid;
    const MsiInfoField *fields = db->summary.field;
    if (!fields[7].text.n || !msi_guid(fields[9].text) || !fields[14].number || !fields[15].type)
        return MsiInvalid;
    if (fields[14].number > 500)
        return 1613;
    for (unsigned row = 0; row < props->rows; row++) {
        MsiText key = db->strings[msi_raw(props, row, 0)],
                value = db->strings[msi_raw(props, row, 1)];
        if (!value.n || msi_find(s, key))
            return MsiInvalid;
        u32 err = msi_assign(s, key, value);
        if (err)
            return err;
    }
    // Capture the original installation context before any mutable
    // command-line properties or package actions can change it.
    s->machine_source = !s->restricted && s->index == MsiBooks && fields[15].number == 2 &&
                        msi_same(msi_get(s, MSI_LITERAL("ALLUSERS")), MSI_LITERAL("1"));
    u32 lang;
    if (!msi_guid(msi_get(s, MSI_LITERAL("ProductCode"))) ||
        !msi_get(s, MSI_LITERAL("ProductName")).n || !msi_get(s, MSI_LITERAL("Manufacturer")).n ||
        !msi_version(msi_get(s, MSI_LITERAL("ProductVersion"))) ||
        !msi_decimal(msi_get(s, MSI_LITERAL("ProductLanguage")), &lang) || lang > 65535)
        return MsiInvalid;
    return 0;
}
static u32 msi_defaults(MsiSession *s, MsiData *db, const Name *path) {
    u32 status = msi_load_properties(s, db);
    if (status)
        return status;
    u16 buf[PathUnits];
    unsigned n;
    if (path)
        n = full_path(path, 0, (u8 *)buf);
    else {
        const MsiText media = MSI_LITERAL("D:\\Package.msi");
        n = media.n;
        memcpy(buf, media.s, n * 2);
    }
    u32 err = msi_assign(s, MSI_LITERAL("OriginalDatabase"), (MsiText){buf, n});
    if (!err)
        err = msi_assign(s, MSI_LITERAL("Database"), (MsiText){buf, n});
    while (n && buf[n - 1] != '\\')
        --n;
    if (!err)
        err = msi_assign(s, MSI_LITERAL("SourceDir"), (MsiText){buf, n});
    if (!err)
        err = msi_assign(s, MSI_LITERAL("ROOTDRIVE"), MSI_LITERAL("C:\\"));
    if (!err)
        err = msi_assign(s, MSI_LITERAL("WindowsFolder"), MSI_LITERAL("C:\\Windows\\"));
    if (!err)
        err = msi_assign(s, MSI_LITERAL("UserLanguageID"), MSI_LITERAL("1041"));
    if (!err)
        err = msi_assign(s, MSI_LITERAL("SystemLanguageID"), MSI_LITERAL("1041"));
    if (!err)
        err = msi_environment(s);
    if (!err && !s->restricted) {
        ProductRecord record;
        u32 status = msi_registered(&record);
        if (!status &&
            msi_product_match(&record, ProductId, msi_get(s, MSI_LITERAL("ProductCode"))))
            err = msi_assign(s, MSI_LITERAL("Installed"), MSI_LITERAL("1"));
        else if (status && status != 1605)
            err = status;
    }
    return err;
}
static int msi_installer_thread(void) {
    return system_services && process_id == 8 && package_request &&
           service_threads[InstallerPort].thread == running &&
           !service_threads[InstallerPort].stopped && !in_callback && !nesting;
}
static u32 msi_free_session(u64 out, unsigned *number) {
    access_at(out, 4, W);
    u32 kind, q;
    if (!com_apartment(&kind, &q))
        return 1603;
    unsigned slot = 0;
    while (slot < MsiBooks && msi_sessions[slot].token)
        slot++;
    if (slot == MsiBooks)
        return 8;
    *number = slot;
    return 0;
}
static u32 msi_publish_session(unsigned slot, unsigned type, u64 out, u32 err) {
    MsiSession *s = msi_sessions + slot;
    MsiObject *o = err ? 0 : msi_create(type, slot);
    if (!o) {
        msi_drop(msi_books + s->index);
        memset(s, 0, sizeof(*s));
        return err ? err : 8;
    }
    s->token = o->token;
    save(out, 4, o->token);
    return 0;
}
static u32 msi_open_package(u64 path, u32 flags, u64 out, int wide) {
    if (!path || !out || flags > 1)
        return 87;
    unsigned slot;
    u32 status = msi_free_session(out, &slot);
    if (status)
        return status;
    unsigned index;
    if (load(path, wide ? 2 : 1) == '#') {
        unsigned n;
        u32 handle;
        u32 err = msi_read_text(path + (wide ? 2 : 1), wide, &n);
        if (err || !msi_decimal((MsiText){msi.scratch, n}, &handle))
            return 87;
        MsiObject *db = msi_lookup(handle);
        if (!db || db->kind != MsiDatabase)
            return 6;
        index = db->count;
        msi_books[index].refs++;
    } else {
        u32 err = msi_acquire_book(path, wide, &index);
        if (err)
            return err;
    }
    MsiSession *s = msi_sessions + slot;
    s->index = index;
    s->restricted = flags;
    MsiData *db = msi_books + index;
    u32 err = 0;
    if (index == MsiBooks)
        err = (flags || msi_installer_thread() || query_media)
                  ? msi_catalog_load(msi_external, db, msi_table(db, MSI_LITERAL("Property")))
                  : 50;
    if (!err)
        err = msi_defaults(s, db, index == MsiBooks ? 0 : msi_paths + index);
    return msi_publish_session(slot, MsiPackage, out, err);
}
static void msi_close_package(unsigned slot) {
    MsiSession *s = msi_sessions + slot;
    msi_drop(msi_books + s->index);
    memset(s, 0, sizeof(*s));
}
#include "msiproductopen.h"
static u32 msi_property_api(MsiSession *s, unsigned id, const u64 *a) {
    int wide = id == ApiMsiGetPropertyW || id == ApiMsiSetPropertyW;
    unsigned n;
    u32 err = msi_read_text(a[1], wide, &n);
    if (err || !a[1] || n > MsiPropertyName)
        return err ? err : 87;
    MsiText key = {msi.scratch, n};
    if (id == ApiMsiGetPropertyW || id == ApiMsiGetPropertyA) {
        MsiText value = msi_visible_property(s, key);
        return msi_copy_text(value.s, value.n, wide, a[2], a[3]);
    }
    u16 name[MsiPropertyName];
    memcpy(name, key.s, key.n * 2);
    key.s = name;
    err = msi_read_text(a[2], wide, &n);
    return err ? err : msi_assign(s, key, (MsiText){msi.scratch, n});
}
// The package owns all strings until the handle is closed. Expose only
// the existence of the name until the entire selection is complete.
static int cost_state(MsiSession *s, MsiText key, int feature, int *installed, int *action) {
    if (!s->cost_step)
        return 0;
    MsiData *db = msi_books + s->index;
    MsiTable *t = msi_table(db, feature ? MSI_LITERAL("Feature") : MSI_LITERAL("Component"));
    if (!t || !t->data || t->rows > 64)
        return 0;
    u64 choices = feature ? s->cost_features : s->cost_enabled;
    for (unsigned i = 0; i < t->rows; i++)
        if (msi_same(key, db->strings[msi_raw(t, i, 0)])) {
            if (s->cost_step != CostDone) {
                *installed = *action = -1; // INSTALLSTATE_UNKNOWN
                return 1;
            }
            *installed = 2; // fresh package, INSTALLSTATE_ABSENT
            // A request to remove an absent component schedules no
            // operation. Keep the request for resource ownership checks.
            u64 removed = feature ? s->choices.removed : 0;
            *action = (choices & (1ull << i)) ? 3 : (removed & (1ull << i)) ? 2 : -1;
            return 1;
        }
    return 0;
}
