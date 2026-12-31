// The sequencer has no loader or resource authority. Before CostInitialize
// only actions on the private property set are supported. The installer
// service validates and runs the file-producing suffix as one transaction.
static u32 msi_find_named(const MsiPlan *p, const MsiTable *t, MsiText name) {
    for (unsigned i = 0; i < t->rows; i++)
        if (msi_same(p->db->strings[msi_raw(t, i, 0)], name))
            return i;
    return t->rows;
}
static unsigned msi_diag_uint(char *buf, unsigned n, unsigned value);
static u32 msi_launch_conditions(MsiPlan *p) {
    MsiTable *t;
    u32 err = msi_action_table(p, MSI_LITERAL("LaunchCondition"), &t);
    if (err)
        return err;
    if (!msi_columns_limit(t, "Condition Description", 0, 1, MsiPropertyCount))
        return 50;
    for (unsigned i = 0; i < t->rows; i++) {
        unsigned outcome = msi_condition(p->session, msi_field(p, t, i, 0));
        if (outcome != 1) {
            if (install_usage) {
                static const char label[] = "inchiki: MSI launch condition row=";
                char buf[sizeof(label) + 12];
                memcpy(buf, label, sizeof label - 1);
                unsigned n = msi_diag_uint(buf, sizeof label - 1, i + 1);
                buf[n++] = '\n';
                buf[n] = 0;
                say(buf);
            }
            return outcome == 0 ? 1603 : 13;
        }
    }
    return 0;
}
#include "msiactiondll.h"
static u32 msi_custom_row(MsiPlan *p, MsiText name, unsigned *kind, MsiTable **out,
                          unsigned *index) {
    MsiTable *t = msi_table(p->db, MSI_LITERAL("CustomAction"));
    if (!t)
        return 1626;
    u32 err = msi_action_table(p, MSI_LITERAL("CustomAction"), &t);
    if (err)
        return err;
    if (!msi_columns_limit(t, "Action Type Source Target", 2, 1, MsiRows) &&
        !msi_columns_limit(t, "Action Type Source Target ExtendedType", 18, 1, MsiRows))
        return 50;
    unsigned i = msi_find_named(p, t, name);
    if (i == t->rows)
        return 1626;
    unsigned mode = msi_int(t, i, 1);
    *kind = mode;
    // This launcher executes no UI sequence. FirstSequence in the sole
    // execute sequence runs normally. DLL actions require an approved image.
    if (t->count == 5 && msi_raw(t, i, 4) && msi_int(t, i, 4))
        return 50;
    *out = t;
    *index = i;
    return 0;
}
static u32 msi_custom_setter(MsiPlan *p, const MsiTable *t, unsigned i, unsigned mode) {
    if (mode != 51 && mode != 307)
        return 50;
    MsiText key = msi_field(p, t, i, 2);
    if (!msi_name(key))
        return MsiInvalid;
    unsigned n;
    u32 err = msi_expand_property(p->session, msi_field(p, t, i, 3), msi.scratch, MsiStringMax, &n);
    return err ? err : msi_assign(p->session, key, (MsiText){msi.scratch, n});
}
static u32 msi_custom_action(MsiPlan *p, MsiText name, unsigned *kind) {
    MsiTable *t;
    unsigned i;
    u32 err = msi_custom_row(p, name, kind, &t, &i);
    if (err)
        return err;
    if (*kind == 1 || *kind == 257)
        return msi_call_dll(p, msi_field(p, t, i, 2), msi_field(p, t, i, 3));
    return msi_custom_setter(p, t, i, *kind);
}
#include "msipid.h"
static u32 msi_session_action(MsiPlan *p, MsiText name, unsigned *kind) {
    if (msi_same(name, MSI_LITERAL("ValidateProductID")))
        return msi_validate_product_id(p->session);
    if (p->session->restricted)
        return 5;
    if (msi_same(name, MSI_LITERAL("FindRelatedProducts")))
        return msi_related_products(p->session, 0);
    if (msi_same(name, MSI_LITERAL("MigrateFeatureStates")))
        return msi_related_products(p->session, 1);
    if (msi_same(name, MSI_LITERAL("AppSearch")))
        return msi_app_search(p->session);
    if (msi_same(name, MSI_LITERAL("LaunchConditions")))
        return msi_launch_conditions(p);
    return msi_custom_action(p, name, kind);
}
// Send a single bounded line with identifiers and numeric status only.
// CustomAction.Target, registry contents, and property values stay private.
static unsigned msi_diag_uint(char *buf, unsigned pos, unsigned number) {
    char digits[10];
    unsigned n = 0;
    do {
        digits[n++] = '0' + number % 10;
        number /= 10;
    } while (number);
    while (n)
        buf[pos++] = digits[--n];
    return pos;
}
static u32 msi_sequence_error(MsiText name, unsigned number, unsigned mode, unsigned status,
                              unsigned completed, unsigned skipped, const char *stop) {
    char buf[Chunk] = "MSI action=";
    unsigned n = sizeof("MSI action=") - 1;
    _Static_assert(Chunk >= MsiPropertyName + 150, "MSI diagnostic fits one packet");
    if (!msi_name(name))
        name = MSI_LITERAL("invalid");
    for (unsigned i = 0; i < name.n; i++)
        buf[n++] = (char)name.s[i];
    static const char *const tags[] = {" sequence=", " type=", " status=", " done=", " skipped="};
    const unsigned values[] = {number, mode, status, completed, skipped};
    for (unsigned i = 0; i < 5; i++) {
        for (const char *s = tags[i]; *s; s++)
            buf[n++] = *s;
        n = msi_diag_uint(buf, n, values[i]);
    }
    if (stop) {
        // Keep the existing one-packet limit. This value is a literal
        // supplied by the runtime, independent of Source and Target.
        static const char label[] = " reason=";
        unsigned len = 0;
        while (len < 25 && stop[len])
            len++;
        if (len > 24 || n + sizeof label + len + 1 > sizeof buf)
            fail("MSI diagnostic size", n);
        memcpy(buf + n, label, sizeof label - 1);
        n += sizeof label - 1;
        memcpy(buf + n, stop, len);
        n += len;
        if (stop == failed_attach && attach_issue.service && attach_issue.service <= ApiCount) {
            // A preceding API error need not be the cause of rejection.
            // Use only the runtime's own API name and status. Preserve
            // the single-packet bound, including the trailing newline.
            const char *api = services[attach_issue.service - 1].name;
            static const char tag[] = " last-error=";
            unsigned size = 0;
            while (api[size])
                size++;
            if (n + sizeof(tag) + size + 10 + 2 <= sizeof(buf)) {
                memcpy(buf + n, tag, sizeof(tag) - 1);
                n += sizeof(tag) - 1;
                memcpy(buf + n, api, size);
                n += size;
                buf[n++] = '/';
                n = msi_diag_uint(buf, n, attach_issue.code);
            }
        }
    }
    buf[n++] = '\n';
    buf[n] = 0;
    say(buf);
    return status;
}
static u32 msi_action_order(MsiPlan *p, MsiText table) {
    u32 err = msi_action_table(p, table, &p->sequence);
    if (err)
        return err;
    MsiTable *t = p->sequence;
    if (!msi_columns_limit(t, "Action Condition Sequence", 4, 1, MsiRows) ||
        t->columns[2].width != 2)
        return 50;
    for (unsigned i = 0; i < t->rows; i++) {
        MsiText key = msi_field(p, t, i, 0);
        if (!msi_name(key))
            return MsiInvalid;
        if (!msi_raw(t, i, 2))
            continue;
        int number = msi_int(t, i, 2);
        if (number < 0)
            return msi_sequence_error(key, 0, 0, 50, 0, 0, 0); // terminal dialogs
        if (!number)
            continue;
        unsigned j = p->ordered;
        while (j && msi_int(t, p->order[j - 1], 2) > number) {
            p->order[j] = p->order[j - 1];
            j--;
        }
        if (j && msi_int(t, p->order[j - 1], 2) == number)
            return msi_sequence_error(key, number, 0, MsiInvalid, 0, 0, 0);
        p->order[j] = i;
        p->ordered++;
    }
    return 0;
}
static u32 msi_execute_actions(MsiPlan *p, MsiText table, int install) {
    u32 err = msi_action_order(p, table);
    if (err)
        return err;
    MsiTable *t = p->sequence;
    unsigned completed = 0, skipped = 0;
    for (; p->leading < p->ordered; p->leading++) {
        unsigned row = p->order[p->leading];
        MsiText key = msi_field(p, t, row, 0);
        if (install && msi_same(key, MSI_LITERAL("CostInitialize")))
            return 0;
        unsigned condition = msi_condition(p->session, msi_field(p, t, row, 1));
        if (!condition) {
            skipped++;
            continue;
        }
        unsigned mode = 0;
        p->action_stop = 0;
        if (condition == ConditionError)
            err = 13;
        else if (msi_same(key, MSI_LITERAL("CostInitialize")) ||
                 msi_same(key, MSI_LITERAL("InstallFiles")) ||
                 msi_same(key, MSI_LITERAL("InstallServices")) ||
                 msi_same(key, MSI_LITERAL("WriteRegistryValues")) ||
                 msi_same(key, MSI_LITERAL("InstallInitialize")) ||
                 msi_same(key, MSI_LITERAL("InstallFinalize")))
            err = 50;
        else
            err = msi_session_action(p, key, &mode);
        if (err)
            return msi_sequence_error(key, msi_int(t, row, 2), mode, err, completed, skipped,
                                      p->action_stop);
        completed++;
    }
    return install ? 50 : 0;
}
// Only the INSTALL execute sequence is selected by our private service.
// Names and types still go through schema validation. There is no reason
// to allocate row storage for a separate administrative, advertisement
// or dialog sequence at UI level NONE or BASIC.
static int msi_table_named(MsiText name, const MsiText *names, unsigned count) {
    for (unsigned i = 0; i < count; i++)
        if (msi_same(name, names[i]))
            return 1;
    return 0;
}
static int msi_inactive_table(const MsiPlan *p, MsiText name) {
    if (!p->costed || !machine_install() || p->session->restricted ||
        p->session->index != MsiBooks || (msi_ui_level < 1 || msi_ui_level > 3))
        return 0;
    static const MsiText inactive[] = {
        MSI_LITERAL("AdminExecuteSequence"), MSI_LITERAL("AdminUISequence"),
        MSI_LITERAL("AdvtExecuteSequence"),  MSI_LITERAL("InstallUISequence"),
        MSI_LITERAL("Dialog"),        MSI_LITERAL("Control"),     MSI_LITERAL("ControlEvent"),
        MSI_LITERAL("ListBox"),       MSI_LITERAL("CheckBox"),    MSI_LITERAL("EventMapping"),
        MSI_LITERAL("TextStyle"),     MSI_LITERAL("RadioButton"), MSI_LITERAL("ControlCondition"),
        MSI_LITERAL("UIText"),        MSI_LITERAL("_Validation")};
    return msi_table_named(name, inactive, sizeof inactive / sizeof(*inactive));
}
static int msi_table_set(MsiPlan *plan) {
    static const MsiText required[] = {
        MSI_LITERAL("Property"), MSI_LITERAL("Directory"), MSI_LITERAL("Component"),
        MSI_LITERAL("Feature"),  MSI_LITERAL("FeatureComponents"), MSI_LITERAL("File"),
        MSI_LITERAL("Media"),    MSI_LITERAL("InstallExecuteSequence")};
    static const MsiText optional[] = {
        MSI_LITERAL("Upgrade"),  MSI_LITERAL("CustomAction"), MSI_LITERAL("Signature"),
        MSI_LITERAL("AppSearch"), MSI_LITERAL("DrLocator"), MSI_LITERAL("RegLocator"),
        MSI_LITERAL("LaunchCondition")};
    MsiData *db = plan->db;
    for (unsigned i = 0; i < sizeof required / sizeof(*required); i++)
        if (!msi_table(db, required[i]))
            return 0;
    if (!!msi_table(db, MSI_LITERAL("ServiceInstall")) != !!install_service ||
        !!msi_table(db, MSI_LITERAL("ServiceControl")) != !!start_installed ||
        !!msi_table(db, MSI_LITERAL("Binary")) != !!reserved_action_library)
        return 0;
    for (unsigned i = 0; i < db->count; i++) {
        MsiText name = db->tables[i].name;
        if (msi_table_named(name, required, sizeof required / sizeof(*required)) ||
            msi_table_named(name, optional, sizeof optional / sizeof(*optional)) ||
            msi_same(name, MSI_LITERAL("ServiceInstall")) ||
            msi_same(name, MSI_LITERAL("ServiceControl")) ||
            (install_service && plan->costed && msi_same(name, MSI_LITERAL("MsiLockPermissionsEx"))) ||
            (plan->costed && (msi_same(name, MSI_LITERAL("Condition")) ||
                              msi_same(name, MSI_LITERAL("MsiFileHash")))) ||
            (plan->duplicate_files && msi_same(name, MSI_LITERAL("DuplicateFile"))) ||
            (plan->remove_files && msi_same(name, MSI_LITERAL("RemoveFile"))) ||
            (plan->write_environment && msi_same(name, MSI_LITERAL("Environment"))) ||
            (plan->write_registry && msi_same(name, MSI_LITERAL("Registry"))) ||
            (plan->remove_registry && msi_same(name, MSI_LITERAL("RemoveRegistry"))) ||
            (plan->shortcuts && (msi_same(name, MSI_LITERAL("Shortcut")) ||
                                msi_same(name, MSI_LITERAL("Icon")))) ||
            (plan->create_folders && msi_same(name, MSI_LITERAL("CreateFolder"))) ||
            msi_same(name, MSI_LITERAL("Binary")) || msi_inactive_table(plan, name))
            continue;
        return 0;
    }
    return 1;
}
static u32 msi_sequence_api(unsigned id, const u64 *a) {
    MsiSession *s = msi_session(a[0]);
    if (!s)
        return 6;
    if (!a[1] || (u32)a[2])
        return 87;
    unsigned n;
    u32 err = msi_read_text(a[1], id == ApiMsiSequenceW, &n);
    if (err)
        return err;
    if (!msi_same((MsiText){msi.scratch, n}, MSI_LITERAL("InstallExecuteSequence")))
        return 50;
    MsiPlan plan = {.session = s, .db = msi_books + s->index};
    return msi_execute_actions(&plan, MSI_LITERAL("InstallExecuteSequence"), 0);
}
