#include "msifiles.h"
#include "msirelated.h"
#include "msireglocator.h"
#include "msiservices.h"
#include "msisequence.h"
// Require the complete supported sequence, in increasing Sequence order.
// The physical order of database rows is immaterial. There is no dispatch
// by PackageCode, ProductCode, filename or the contents of a payload.
static int msi_file_sequence(MsiPlan *plan) {
    const MsiTable *t = plan->sequence;
    unsigned count = plan->ordered - plan->leading;
    for (unsigned i = plan->leading; i < plan->ordered; i++)
        if (msi_same(msi_field(plan, t, plan->order[i], 0), MSI_LITERAL("RegisterProduct")))
            plan->registration = 1;
    if ((plan->clients || plan->publish_features) && !plan->registration)
        return 0;
    if ((plan->registration && !machine_install()) || (install_application && !plan->registration))
        return 0;
    MsiText steps[12] = {MSI_LITERAL("CostInitialize"), MSI_LITERAL("FileCost"),
                         MSI_LITERAL("CostFinalize"), MSI_LITERAL("InstallValidate"),
                         MSI_LITERAL("InstallInitialize")};
    unsigned used = 5;
    if (start_installed) {
        steps[used++] = MSI_LITERAL("StopServices");
        steps[used++] = MSI_LITERAL("DeleteServices");
    }
    steps[used++] = MSI_LITERAL("InstallFiles");
    if (install_service)
        steps[used++] = MSI_LITERAL("InstallServices");
    if (start_installed)
        steps[used++] = MSI_LITERAL("StartServices");
    if (plan->registration)
        steps[used++] = MSI_LITERAL("RegisterProduct");
    steps[used++] = MSI_LITERAL("InstallFinalize");
    unsigned first = plan->costed ? 3 : 0;
    if (count != used - first)
        return 0;
    int previous = 0;
    for (unsigned i = 0; i < count; i++) {
        unsigned r = plan->order[plan->leading + i];
        if (!msi_same(msi_field(plan, t, r, 0), steps[first + i]))
            return 0;
        int seq = msi_int(t, r, 2);
        // The service evaluated this condition in sequence. A later
        // property setter may already have changed its operands.
        unsigned condition = plan->costed ? 1 :
            msi_condition(plan->session, msi_field(plan, t, r, 1));
        if (seq <= previous || (condition != 1 && condition != ConditionNone))
            return 0;
        previous = seq;
    }
    return 1;
}
static u32 msi_plan_platform(MsiPlan *p) {
    MsiSession *session = p->session;
    if (session->restricted)
        return 5;
    if (!msi_installer_thread())
        return 1601;
    const MsiInfoField *info = p->db->summary.field;
    MsiText platform = (package_machine & ~(StagePackageFiles | SelectPackageFiles)) == 0xaa64 ? MSI_LITERAL("Arm64")
                                                                        : MSI_LITERAL("x64");
    MsiText value = info[7].text;
    if (value.n <= platform.n || value.s[platform.n] != ';' ||
        !msi_same((MsiText){value.s, platform.n}, platform))
        return 1633;
    MsiText language = {value.s + platform.n + 1, value.n - platform.n - 1};
    if (!msi_same(language, msi_get(session, MSI_LITERAL("ProductLanguage"))) ||
        (!msi_same(language, MSI_LITERAL("1041")) && !msi_same(language, MSI_LITERAL("1033"))))
        return 1623;
    return 0;
}
#include "msistage.h"
#include "msicost.h"
static u32 msi_plan_error(const char *stage, u32 error) {
    if (install_usage || install_application) {
        say("inchiki: MSI transaction stage=");
        say(stage);
        say("\n");
    }
    return error;
}
// Run the read-only costing phase of a fresh per-machine installation.
// The file transaction still requires an exact, supported table set,
// component mapping and suffix. No cost result can authorize publication.
static u32 msi_cost_sequence(MsiPlan *plan) {
    MsiTable *t = plan->sequence;
    const MsiText names[] = {MSI_LITERAL("CostInitialize"), MSI_LITERAL("FileCost"),
                             MSI_LITERAL("CostFinalize")};
    for (unsigned i = 0; i < 3; i++, plan->leading++) {
        if (plan->leading == plan->ordered)
            return msi_plan_error("file-sequence", 50);
        unsigned row = plan->order[plan->leading];
        MsiText key = msi_field(plan, t, row, 0);
        if (!msi_same(key, names[i]))
            return msi_plan_error("file-sequence", 50);
        unsigned condition = msi_condition(plan->session, msi_field(plan, t, row, 1));
        if (condition != 1 && condition != ConditionNone)
            return msi_plan_error("cost-condition", condition == ConditionError ? 13 : 50);
        MsiPlan temp = {.session = plan->session, .db = plan->db};
        u32 result = cost_action(&temp, CostStart + i);
        if (result)
            return msi_sequence_error(key, msi_int(t, row, 2), 0, result, i, 0, 0);
        if (i == 2) {
            memcpy(plan->folders, temp.folders, sizeof(plan->folders));
            plan->dirs = temp.dirs;
            plan->components = temp.components;
            plan->costed = 1;
        }
    }
    unsigned completed = 3, skipped = 0, migrated = 0;
    for (; plan->leading < plan->ordered; plan->leading++) {
        unsigned row = plan->order[plan->leading];
        MsiText key = msi_field(plan, t, row, 0);
        if (msi_same(key, MSI_LITERAL("InstallValidate")))
            return msi_bind_targets(plan);
        unsigned match = msi_condition(plan->session, msi_field(plan, t, row, 1));
        if (!match) {
            skipped++;
            continue;
        }
        unsigned kind = 0;
        plan->action_stop = 0;
        u32 status;
        if (match == ConditionError)
            status = 13;
        else if (msi_same(key, MSI_LITERAL("MigrateFeatureStates")))
            status = migrated++ ? MsiInvalid : msi_related_products(plan->session, 1);
        else
            status = msi_custom_action(plan, key, &kind);
        if (!status && (plan->session->restart_flags || plan->session->cost_step != CostDone))
            status = 50;
        if (status)
            return msi_sequence_error(key, msi_int(t, row, 2), kind, status, completed, skipped,
                                      plan->action_stop);
        completed++;
    }
    return msi_plan_error("file-sequence", 50);
}
#include "msifresh.h"
#include "msipermissions.h"
#include "msiregistry.h"
#include "msienvironment.h"
#include "msishortcuts.h"
#include "msiprogram.h"
#include "msischeduled.h"
#include "msipublish.h"
// Form the service transaction from the active suffix. Preserve the
// original order of required actions. A condition may suppress a row,
// never the checks on required actions or the tables that support them.
// Stop on the first unsupported active action before changing the volume.
static u32 msi_service_script(MsiPlan *p) {
    static const MsiText standard[] = {
        MSI_LITERAL("InstallValidate"), MSI_LITERAL("InstallInitialize"),
        MSI_LITERAL("StopServices"), MSI_LITERAL("DeleteServices"),
        MSI_LITERAL("InstallFiles"), MSI_LITERAL("InstallServices"),
        MSI_LITERAL("StartServices"), MSI_LITERAL("RegisterProduct"),
        MSI_LITERAL("InstallFinalize")};
    MsiTable *t = p->sequence;
    unsigned output = p->leading, completed = 0, skipped = 0;
    unsigned initialized = 0, files_planned = 0, registered = 0, fresh = 0;
    unsigned services_planned = 0, services_started = 0;
    unsigned published = 0, executing = 0, removed = 0;
    for (unsigned i = p->leading; i < p->ordered; i++) {
        unsigned row = p->order[i];
        MsiText name = msi_field(p, t, row, 0);
        unsigned match = msi_condition(p->session, msi_field(p, t, row, 1));
        unsigned kind = 0;
        u32 status = 0;
        p->action_stop = 0;
        int core = msi_table_named(name, standard, sizeof standard / sizeof(*standard));
        if (match == ConditionError)
            status = 13;
        else if (i - p->leading < 2 && !msi_same(name, standard[i - p->leading]))
            status = 50;
        else if (!match) {
            if (!core) {
                skipped++;
                continue;
            }
            status = 50;
        } else if (executing && !msi_same(name, MSI_LITERAL("InstallFinalize")) &&
                   !msi_same(name, MSI_LITERAL("RemoveExistingProducts"))) {
            // No later observer of the uncommitted script is implemented.
            // A true condition here must stop before any file is staged.
            status = 50;
        } else if (core) {
            if (msi_same(name, MSI_LITERAL("InstallFinalize")) && i + 1 != p->ordered)
                status = 50;
            else {
                initialized |= msi_same(name, MSI_LITERAL("InstallInitialize"));
                files_planned |= msi_same(name, MSI_LITERAL("InstallFiles"));
                services_planned |= msi_same(name, MSI_LITERAL("InstallServices"));
                services_started |= msi_same(name, MSI_LITERAL("StartServices"));
                registered |= msi_same(name, MSI_LITERAL("RegisterProduct"));
                p->order[output++] = row;
            }
        } else if (msi_same(name, MSI_LITERAL("RegisterUser"))) {
            // Windows Installer does not register an identity when there
            // is no validated ProductID. Never manufacture a user record.
            if (!initialized || !services_planned || !fresh || registered ||
                msi_get(p->session, MSI_LITERAL("ProductID")).n)
                status = 50;
        } else if (msi_same(name, MSI_LITERAL("PublishProduct"))) {
            if (!registered || !fresh || published)
                status = 50;
            else {
                status = msi_publish_product(p);
                published = !status;
            }
        } else if (msi_same(name, MSI_LITERAL("InstallExecute"))) {
            // The archive path already runs the single script immediately
            // before CommitArchive. Only an empty removal can intervene.
            if (!published || !fresh || !registered || !services_planned)
                status = 50;
            else
                executing = 1;
        } else if (msi_same(name, MSI_LITERAL("RemoveExistingProducts"))) {
            if (!executing || !fresh || removed)
                status = 50;
            else {
                status = msi_empty_removal(p);
                removed = !status;
            }
        } else if (msi_same(name, MSI_LITERAL("DuplicateFiles"))) {
            if (!initialized || !files_planned || registered || !fresh || p->duplicate_files ||
                !msi_table(p->db, MSI_LITERAL("DuplicateFile")))
                status = 50;
            else
                p->duplicate_files = 1;
        } else if (msi_same(name, MSI_LITERAL("WriteEnvironmentStrings"))) {
            if (!initialized || !files_planned || registered || !fresh || p->write_environment)
                status = 50;
            else
                status = msi_plan_environment(p);
        } else if (msi_same(name, MSI_LITERAL("WriteRegistryValues"))) {
            if (!initialized || !files_planned || registered || !fresh || p->write_registry)
                status = 50;
            else
                status = msi_plan_registry(p);
        } else if (msi_same(name, MSI_LITERAL("CreateShortcuts"))) {
            if (!initialized || !files_planned || registered || !fresh || p->shortcuts)
                status = 50;
            else
                status = msi_plan_shortcuts(p);
        } else if (msi_same(name, MSI_LITERAL("ProcessComponents")) ||
                   msi_same(name, MSI_LITERAL("UnpublishFeatures")) ||
                   msi_same(name, MSI_LITERAL("PublishFeatures")) || msi_fresh_step(name)) {
            // There are no prior component clients or features to
            // remove on a verified fresh volume. Reject maintenance.
            if (!fresh) {
                ProductRecord current;
                status = msi_registered(&current);
                if (status == 1605) {
                    status = 0;
                    fresh = 1;
                } else if (!status)
                    status = 50;
            }
            if (!status) {
                if (!initialized || msi_get(p->session, MSI_LITERAL("Installed")).n)
                    status = 50;
                else if (msi_same(name, MSI_LITERAL("PublishFeatures"))) {
                    if (!registered || p->publish_features)
                        status = 50;
                    else
                        p->publish_features = 1;
                } else if (files_planned)
                    status = 50;
                else if (msi_fresh_step(name)) {
                    status = msi_fresh_effects(p, name);
                    if (!status && install_application && !msi_raw(t, row, 1)) {
                        if (msi_same(name, MSI_LITERAL("RemoveShortcuts")))
                            p->removal_steps |= 1;
                        if (msi_same(name, MSI_LITERAL("RemoveDuplicateFiles")))
                            p->removal_steps |= 8;
                        if (msi_same(name, MSI_LITERAL("RemoveFiles")))
                            p->removal_steps |= 2;
                        if (msi_same(name, MSI_LITERAL("RemoveFolders")) && (p->removal_steps & 2))
                            p->removal_steps |= 4;
                    }
                } else if (msi_same(name, MSI_LITERAL("ProcessComponents"))) {
                    if (p->clients)
                        status = 50;
                    else
                        p->clients = 1;
                }
            }
        } else {
            // An immediate setter changes the context of later conditions.
            // Never dispatch a DLL or an executable while planning.
            MsiTable *custom;
            unsigned index;
            status = msi_custom_row(p, name, &kind, &custom, &index);
            if (status == 1626)
                status = 50;
            if (!status && (kind == 3106 || kind == 3170)) {
                if (!initialized || !files_planned || registered || services_planned)
                    status = 50;
                else
                    status = msi_plan_program(p, name, custom, index, kind);
            } else if (!status && kind == 3073) {
                if (!initialized || !files_planned || !services_planned || services_started ||
                    registered || p->scheduled.number)
                    status = 50;
                else
                    status = msi_plan_scheduled(p, name, custom, index, msi_int(t, row, 2),
                                                completed, skipped);
            } else if (!status)
                status = msi_custom_setter(p, custom, index, kind);
            if (!status && (p->session->cost_step != CostDone || p->session->restart_flags))
                status = 50;
        }
        if (status)
            return msi_sequence_error(name, msi_int(t, row, 2), kind, status, completed, skipped,
                                      p->action_stop);
        completed++;
    }
    if (deferred.slot && !p->program)
        return msi_plan_error("missing-deferred-program", 1625);
    p->ordered = output;
    return 0;
}
static u32 msi_run_install(MsiSession *session) {
    if (package_machine & StagePackageFiles)
        return 5;
    if (install_option_units) {
        // An old or incompatible service image must not silently drop
        // the requested property, even when its default value matches.
        for (unsigned start = 0; start < install_option_units;) {
            unsigned end = !start && second_option ? second_option - 1 : install_option_units;
            MsiText key = {install_option + start, end - start - 2};
            MsiText value = {install_option + end - 1, 1};
            if (!msi_same(msi_get(session, key), value))
                return 5;
            start = end + 1;
        }
        if (session->index != MsiBooks ||
            !msi_same(msi_get(session, MSI_LITERAL("TARGETDIR")), MSI_LITERAL("C:\\Inchiki")))
            return 5;
    }
    MsiPlan plan = {.session = session, .db = msi_books + session->index};
    u32 platform = msi_plan_platform(&plan);
    if (platform) {
        // Template validation precedes all custom actions. A package
        // mismatch is distinct from a later DLL/worker ISA mismatch.
        if (platform == 1633)
            say("MSI package status=1633 reason=package-machine\n");
        if (platform == 1623)
            say("MSI package status=1623 reason=package-language\n");
        return platform;
    }
    const MsiInfoField *info = plan.db->summary.field;
    // Never omit actions from an unsupported installation. Each per-machine
    // profile needs both explicit launcher permission and ALLUSERS.
    if (machine_install() &&
        (session->index != MsiBooks || info[15].number != 2 ||
         !msi_same(msi_get(session, MSI_LITERAL("ALLUSERS")), MSI_LITERAL("1"))))
        return 50;
    if (session->restart_flags)
        return 50;
    session->cost_step = 0;
    if (assigned_package[0]) {
        if (!machine_install() || !assigned_request || assigned_request != package_request ||
            !session->machine_source || !msi_same(info[9].text, (MsiText){assigned_package, 38}))
            return msi_plan_error("package-assignment", 1625);
        session->assignment = assigned_request;
    }
    if (install_application && (msi_table(plan.db, MSI_LITERAL("ServiceInstall")) ||
                                msi_table(plan.db, MSI_LITERAL("ServiceControl"))))
        return msi_plan_error("application-has-service-table", 50);
    u32 prefix = msi_execute_actions(&plan, MSI_LITERAL("InstallExecuteSequence"), 1);
    if (prefix)
        return prefix;
    if (session->restart_flags)
        return 50;
    if (machine_install()) {
        u32 status = msi_cost_sequence(&plan);
        // Once InstallValidate starts, the execute script must see the same
        // selection as the file planner, even from a later immediate action.
        session->choices.frozen = 1;
        if (!status)
            status = msi_service_script(&plan);
        if (status)
            return status;
    }
    plan.compressed = machine_install() || info[15].number == 10;
    if (session->index == MsiBooks) {
        // The external volume names exactly one MSI. It cannot contain
        // loose source files or any implicitly resolved sibling paths.
        if (!plan.compressed || !msi_table_set(&plan))
            return msi_plan_error(plan.compressed ? "table-set" : "compression", 50);
        for (unsigned i = 0; i < plan.db->count; i++) {
            if (msi_inactive_table(&plan, plan.db->tables[i].name))
                continue;
            u32 status = msi_catalog_load(msi_external, plan.db, plan.db->tables + i);
            if (status)
                return msi_plan_error("table-load", status);
        }
    }
    if ((!plan.compressed && info[15].number != 8) || !msi_layout(&plan))
        return msi_plan_error("layout", 50);
    if (!msi_file_sequence(&plan))
        return msi_plan_error("file-sequence", 50);
    if (plan.registration && msi_get(session, MSI_LITERAL("Installed")).n)
        return 50; // maintenance is a different transaction
    if (!msi_file_cost(&plan))
        return msi_plan_error("file-cost", 1603);
    if (plan.compressed && session->index == MsiBooks &&
        (machine_install() || plan.bytes > FileBytes)) {
        if (!archive_capacity)
            return 50;
        if (!plan.costed && plan.bytes > archive_capacity)
            return 112;
        plan.archive = 1;
    }
    if (plan.compressed) {
        u32 status = msi_open_cabinet(&plan);
        if (status)
            return msi_plan_error("cabinet", status);
    }
    u32 panel_error = msi_plan_panel(&plan);
    if (panel_error)
        return msi_plan_error("product-registration-properties", panel_error);
    if (!msi_plan_files(&plan))
        return msi_plan_error(plan.action_stop ? plan.action_stop : "files", 1603);
    if (machine_install()) {
        u32 status =
            install_application ? msi_install_application(&plan) : msi_install_services(&plan);
        if (status)
            return msi_plan_error(plan.action_stop ? plan.action_stop : "services", status);
    }
    if (plan.archive) {
        if (plan.bytes > archive_capacity)
            return 112;
        return msi_write_archive(&plan, plan.write_mask);
    }
    // Preflight has no side effects. At the commit point the broker repeats
    // the size, sharing, identity and capacity checks as one operation.
    Message check = plan.batch;
    check.op = DeployFiles;
    check.a = package_request;
    if (rpc(&check))
        return 1603;
    plan.batch.op = DeployFiles;
    plan.batch.a = package_request;
    plan.batch.c = 1;
    return rpc(&plan.batch) ? 1603 : 0;
}
static u32 msi_request_install(u64 name, u64 command, int wide, int stage) {
    if (!name)
        return 87;
    if (!system_services || process_id != 4)
        return 1601;
    ResolvedPath source;
    int external = msi_media_name(name, wide);
    if (stage && (!external || !archive_capacity || machine_install()))
        return 5;
    if (external
            ? !media_path
            : (!resolve_path(name, wide, 0, &source) || !source.relative.ch[0] || source.trailing))
        return 1619;
    Name target = {0};
    unsigned n;
    u32 status = msi_read_text(command, wide, &n);
    if (status)
        return status;
    if (install_option_units) {
        if (stage || !external)
            return 5;
        if (!approved_install_option((const u8 *)msi.scratch, n))
            return 1639;
    } else if (stage == 2) {
        if (!stage_option((const u8 *)msi.scratch, n))
            return 1639;
    } else if (n) {
        MsiText key = MSI_LITERAL("TARGETDIR=");
        if (n <= key.n || !msi_same(key, (MsiText){msi.scratch, key.n}))
            return 1639;
        MsiText path = {msi.scratch + key.n, n - key.n};
        int quoted = path.s[0] == '"';
        if (quoted) {
            if (path.n < 3 || path.s[path.n - 1] != '"')
                return 1639;
            path.s++;
            path.n -= 2;
        }
        for (unsigned i = 0; i < path.n; i++)
            if (path.s[i] == '"' || (!quoted && (path.s[i] == ' ' || path.s[i] == '\t')))
                return 1639;
        ResolvedPath folder;
        if (!resolve_counted((const u8 *)path.s, path.n * 2, 0, &folder))
            return 1603;
        target = folder.relative;
    }
    Message m = {.op = NetworkQuery, .a = InstallerPort, .c = arm ? 0xaa64 : 0x8664};
    if (stage)
        m.c |= StagePackageFiles;
    if (external) {
        const u16 path[] = u"D:\\Package.msi";
        m.b = sizeof(path) / sizeof(*path);
        memcpy(m.data, path, sizeof(path));
    } else {
        m.b = full_path(&source.relative, 0, m.data) + 1;
    }
    if (stage == 2 || install_option_units) {
        m.c |= stage == 2 ? SelectPackageFiles : ApplyInstallOption;
        m.n = 2 * (m.b + n + 1);
        if (m.n > ServiceRequestBytes - 16)
            return 206;
        memcpy(m.data + 2 * m.b, msi.scratch, n * 2);
    } else
        m.n = 2 * (m.b + full_path(&target, 0, m.data + 2 * m.b) + 1);
    if (m.n > ServiceRequestBytes - 16)
        return 206;
    return rpc(&m);
}
// A nested INSTALL already owns a full MsiPlan. Do not reserve a
// second one for the mutually exclusive single-action branch.
static __attribute__((noinline)) u32 msi_named_action(MsiSession *s, MsiText key) {
    MsiPlan plan = {.session = s, .db = msi_books + s->index};
    unsigned mode = 0;
    if (msi_same(key, MSI_LITERAL("CostInitialize")))
        return cost_action(&plan, CostStart);
    if (msi_same(key, MSI_LITERAL("FileCost")))
        return cost_action(&plan, CostFiles);
    if (msi_same(key, MSI_LITERAL("CostFinalize")))
        return cost_action(&plan, CostDone);
    if (msi_same(key, MSI_LITERAL("InstallValidate")))
        return msi_validate_space(s);
    return msi_session_action(&plan, key, &mode);
}
static u32 msi_action_api(unsigned id, const u64 *a) {
    if (id == ApiMsiInstallProductW || id == ApiMsiInstallProductA)
        return msi_request_install(a[0], a[1], id == ApiMsiInstallProductW, 0);
    if (id == ApiIbStagePackageFilesW || id == ApiIbSelectPackageFilesW)
        return msi_request_install(a[0], a[1], 1, id == ApiIbSelectPackageFilesW ? 2 : 1);
    MsiSession *s = msi_session(a[0]);
    if (!s)
        return 6;
    if (id == ApiIbStageSessionFiles || id == ApiIbStageSelectedFiles) {
        if (!!(package_machine & SelectPackageFiles) != (id == ApiIbStageSelectedFiles))
            return 5;
        return msi_stage_sources(s);
    }
    unsigned n;
    u32 err = msi_read_text(a[1], id == ApiMsiDoActionW, &n);
    if (err || !a[1])
        return err ? err : 87;
    MsiText key = {msi.scratch, n};
    if (msi_same(key, MSI_LITERAL("INSTALL"))) {
        u32 result = msi_run_install(s);
        s->assignment = 0;
        return result;
    }
    if (!msi_name(key))
        return 1626;
    return msi_named_action(s, key);
}
