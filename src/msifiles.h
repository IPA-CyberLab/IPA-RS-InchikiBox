// Narrow per-user installation profile: small loose files or an embedded CAB,
// create-only copies, local features, no scripts or arbitrary actions.
typedef struct {
    Name target, source;
    unsigned resolving, resolved, include;
} MsiFolder;
// Attachments are serialized links, checked Icon streams, or copies of
// selected cabinet members. The latter share one private source buffer.
#include "cabselect.h"
_Static_assert((int)FileCount == (int)CabSelectedFiles, "selection covers all installation files");
enum { MsiCopyLimit = 1024 * 1024 };
static u8 *install_copies;
static unsigned install_copy_capacity;
typedef struct {
    Name name;
    unsigned start, size, stream, key, copy;
} MsiAttachment;
typedef struct {
    MsiSession *session;
    MsiData *db;
    MsiTable *dirs, *components, *features, *links, *files, *media, *sequence;
    MsiFolder folders[FileCount];
    u16 order[MsiRows];
    unsigned leading, ordered, source_only, costed;
    const char *action_stop; // local diagnostic literals only, never MSI input
    unsigned chosen_features, clients, publish_features, program, panel;
    Name panel_icon;
    struct {
        MsiText source, target, name;
        unsigned units, number, completed, skipped;
        u16 data[MsiStringMax];
    } scheduled;
    unsigned removal_steps, duplicate_files;
    CabCopies copies; // indexed by File.Sequence - 1
    unsigned remove_files, remove_registry, create_folders, write_registry, write_environment;
    RegBatch reg_batch;
    u16 reg_client[64]; // offset plus one, indexed by costed component
    unsigned shortcuts, cache_folder, additions, added_bytes, content_bytes;
    MsiAttachment extra[FileCount];
    unsigned selected, bytes, compressed, archive, registration, cache_bytes, write_mask;
    u64 enabled;
    MsiChoices choices;
    u8 content[FileBytes];
    Message batch;
} MsiPlan;
static u32 msi_run_scheduled(MsiPlan *p);
static int msi_columns_limit(MsiTable *t, const char *names, unsigned numeric, unsigned keys,
                             unsigned limit) {
    if (!t || !t->rows || t->rows > limit)
        return 0;
    for (unsigned i = 0; i < t->count; i++) {
        MsiText name = t->columns[i].name;
        unsigned type = t->columns[i].type;
        if (!!(numeric & (1u << i)) == !!(type & MsiStringType) ||
            !!(keys & (1u << i)) != !!(type & MsiKey))
            return 0;
        for (unsigned j = 0; j < name.n; j++)
            if (!*names || name.s[j] != (unsigned)*names++)
                return 0;
        if (i + 1 < t->count && *names++ != ' ')
            return 0;
    }
    return !*names;
}
static int msi_columns(MsiTable *t, const char *names, unsigned numeric, unsigned keys) {
    return msi_columns_limit(t, names, numeric, keys, FileCount);
}
static int msi_feature_columns(MsiTable *table, unsigned limit) {
    return msi_columns_limit(
        table, "Feature Feature_Parent Title Description Display Level Directory_ Attributes", 0xb0,
        1, limit);
}
static MsiText msi_field(MsiPlan *p, const MsiTable *t, unsigned r, unsigned col) {
    return p->db->strings[msi_raw(t, r, col)];
}
static int msi_int(const MsiTable *t, unsigned r, unsigned col) {
    return (int)msi_number(msi_raw(t, r, col), t->columns[col].width);
}
static unsigned msi_row_key(const MsiTable *t, unsigned key) {
    for (unsigned i = 0; i < t->rows; i++)
        if (msi_raw(t, i, 0) == key)
            return i;
    return t->rows;
}
static int msi_table_set(MsiPlan *plan);
static int msi_layout(MsiPlan *p) {
    MsiData *db = p->db;
    p->dirs = msi_table(db, MSI_LITERAL("Directory"));
    p->components = msi_table(db, MSI_LITERAL("Component"));
    p->features = msi_table(db, MSI_LITERAL("Feature"));
    p->links = msi_table(db, MSI_LITERAL("FeatureComponents"));
    p->files = msi_table(db, MSI_LITERAL("File"));
    p->media = msi_table(db, MSI_LITERAL("Media"));
    p->sequence = msi_table(db, MSI_LITERAL("InstallExecuteSequence"));
    // Reject packages with declarative actions we cannot perform. Do not
    // silently install only their files (e.g. if a service is also required).
    return msi_table_set(p) &&
           msi_columns(p->dirs, "Directory Directory_Parent DefaultDir", 0, 1) &&
           msi_columns_limit(p->components,
                             "Component ComponentId Directory_ Attributes Condition KeyPath", 8, 1,
                             p->costed ? 64 : FileCount) &&
           msi_feature_columns(p->features, FileCount) &&
           msi_columns_limit(p->links, "Feature_ Component_", 0, 3,
                             p->costed ? MsiRows : FileCount) &&
           msi_columns(p->files,
                       "File Component_ FileName FileSize Version Language Attributes Sequence",
                       0xc8, 1) &&
           msi_columns(p->media, "DiskId LastSequence DiskPrompt Cabinet VolumeLabel Source", 3,
                       1) &&
           msi_columns_limit(p->sequence, "Action Condition Sequence", 4, 1, MsiRows);
}
static int msi_leaf(Name *base, MsiText value, int folder) {
    // SQL NULL and empty names must not resolve to a directory.
    if (!value.n)
        return 0;
    if (folder && msi_same(value, MSI_LITERAL(".")))
        return 1;
    for (unsigned i = 0; i < value.n; i++)
        if (value.s[i] == '|') {
            if (!disk_component(value.s, i, 0))
                return 0;
            value.s += i + 1;
            value.n -= i + 1;
            break;
        }
    unsigned n = units(base);
    if (n + !!n + value.n >= NameUnits || !disk_component(value.s, value.n, 0))
        return 0;
    if (n)
        base->ch[n++] = '\\';
    memcpy(base->ch + n, value.s, value.n * 2);
    base->ch[n + value.n] = 0;
    return 1;
}
// CostFinalize pins both tables for fresh local installs. No lookups on
// the real filesystem, file opens, or extraction during formatting.
static u32 msi_formatted_path(MsiSession *s, MsiText key, int file, u16 *dest, unsigned capacity,
                              unsigned *n) {
    if (s->cost_step != CostDone)
        return 0;
    MsiData *db = msi_books + s->index;
    MsiTable *components = msi_table(db, MSI_LITERAL("Component"));
    MsiTable *t = file ? msi_table(db, MSI_LITERAL("File")) : components;
    if (!t || !t->data || !components || !components->data || components->rows > 64)
        return MsiInvalid;
    unsigned row = 0;
    while (row < t->rows && !msi_same(key, db->strings[msi_raw(t, row, 0)]))
        row++;
    if (row == t->rows)
        return 0;
    unsigned component = file ? msi_row_key(components, msi_raw(t, row, 1)) : row;
    if (component == components->rows)
        return MsiInvalid;
    if (!(s->cost_enabled & (1ull << component)))
        return 0;
    MsiText folder = msi_cost_path(s, db->strings[msi_raw(components, component, 2)], 0);
    if (!folder.n)
        return MsiInvalid;
    u16 buffer[PathUnits];
    MsiText value = folder;
    if (file) {
        ResolvedPath path;
        if (!resolve_counted((const u8 *)folder.s, folder.n * 2, 0, &path) ||
            !msi_leaf(&path.relative, db->strings[msi_raw(t, row, 2)], 0))
            return 50;
        value.s = buffer;
        value.n = full_path(&path.relative, 0, (u8 *)buffer);
    }
    if (value.n > capacity - *n)
        return 8;
    memcpy(dest + *n, value.s, value.n * 2);
    *n += value.n;
    return 0;
}
static int msi_folder(MsiPlan *p, unsigned row) {
    if (row >= p->dirs->rows)
        return 0;
    MsiFolder *d = p->folders + row;
    if (d->resolved)
        return 1;
    if (d->resolving)
        return 0;
    d->resolving = 1;
    MsiText id = msi_field(p, p->dirs, row, 0);
    unsigned parent = msi_raw(p->dirs, row, 1);
    MsiText name = msi_field(p, p->dirs, row, 2);
    if (!parent) {
        if (!msi_same(id, MSI_LITERAL("TARGETDIR")) || !msi_same(name, MSI_LITERAL("SourceDir")))
            return 0;
        if (!p->source_only) {
            MsiText root = msi_get(p->session, id);
            ResolvedPath path;
            if (!root.n || !resolve_counted((const u8 *)root.s, 2 * root.n, 0, &path))
                return 0;
            d->target = path.relative;
        }
        if (p->session->index < MsiBooks)
            d->source = parent_name(msi_paths + p->session->index);
        else if (!p->compressed)
            return 0;
    } else {
        unsigned index = msi_row_key(p->dirs, parent);
        if (!msi_folder(p, index) || msi_same(id, MSI_LITERAL("TARGETDIR")) ||
            (!p->source_only && msi_get(p->session, id).n))
            return 0;
        d->target = p->folders[index].target;
        d->source = p->folders[index].source;
        MsiText dest = name, source = name;
        for (unsigned i = 0; i < name.n; i++)
            if (name.s[i] == ':') {
                dest.n = i;
                source = (MsiText){name.s + i + 1, name.n - i - 1};
                break;
            }
        if ((!p->source_only && !msi_leaf(&d->target, dest, 1)) || !msi_leaf(&d->source, source, 1))
            return 0;
    }
    d->resolved = 1;
    return 1;
}
static int msi_stage(MsiPlan *p, const Name *source, const Name *target, u32 bytes) {
    unsigned from = source ? units(source) * 2 : 0, to = units(target) * 2;
    Message *m = &p->batch;
    if (!to || (source && !from) || m->b >= entry_limit() ||
        m->n > FileBytes || 8 + from + to > FileBytes - m->n)
        return 0;
    u8 *entry = m->data + m->n;
    encode(entry, 2, from);
    encode(entry + 2, 2, to);
    encode(entry + 4, 4, bytes);
    if (source)
        memcpy(entry + 8, source->ch, from);
    memcpy(entry + 8 + from, target->ch, to);
    m->n += 8 + from + to;
    m->b++;
    return 1;
}
// Several Directory rows can denote the same final folder. Keep the
// distinct source mappings. Send only one create per physical target.
static int msi_folder_alias(MsiPlan *p, unsigned row) {
    MsiFolder *d = p->folders + row;
    for (unsigned i = 0; i < p->dirs->rows; ++i)
        if (p->folders[i].include && same_disk_name(&p->folders[i].target, &d->target)) {
            d->include = 1;
            return 1;
        }
    return 0;
}
static int msi_add_target(MsiPlan *p, unsigned row) {
    if (row >= p->dirs->rows || row >= FileCount)
        return 0;
    MsiFolder *d = p->folders + row;
    if (d->include)
        return 1;
    unsigned parent = msi_raw(p->dirs, row, 1);
    if (parent && !msi_add_target(p, msi_row_key(p->dirs, parent)))
        return 0;
    if (msi_folder_alias(p, row))
        return 1;
    d->include = 1;
    return !d->target.ch[0] || msi_stage(p, 0, &d->target, 0);
}
// The service must use the selection already visible to custom actions.
// Only an immutable, fully costed media catalog can enter this path.
// Feature and component rows can outnumber the files they select.
static int msi_costed_components(MsiPlan *p) {
    p->action_stop = "files-cost-snapshot";
    MsiSession *s = p->session;
    if (!machine_install() || s->restricted || s->index != MsiBooks || s->cost_step != CostDone ||
        p->components->rows > 64 || p->features->rows > 16 || p->bytes != s->cost_size ||
        p->dirs->rows != s->cost_folders)
        return 0;
    for (unsigned i = 0; i < p->dirs->rows; i++) {
        const MsiDirectoryCost *cost = s->cost_paths + i;
        u16 path[PathUnits];
        if (cost->key != msi_raw(p->dirs, i, 0) || !p->folders[i].resolved ||
            full_path(&p->folders[i].target, 1, (u8 *)path) != cost->target_units ||
            !msi_same((MsiText){path, cost->target_units},
                      (MsiText){cost->target, cost->target_units}))
            return 0;
    }
    p->action_stop = "files-components";
    p->chosen_features = s->cost_features;
    p->enabled = s->cost_enabled;
    for (unsigned i = 0; i < p->components->rows; i++) {
        const MsiTable *t = p->components;
        MsiText guid = msi_field(p, t, i, 1);
        unsigned key = msi_raw(t, i, 5), flags = msi_int(t, i, 3);
        if ((flags & ~260u) || (guid.n && !msi_guid(guid)))
            return 0;
        if (!(p->enabled & (1ull << i)))
            continue;
        if (flags & 4) {
            if (!key || !p->write_registry || !p->reg_client[i]) {
                p->action_stop = "files-registry-key";
                return 0;
            }
            continue;
        }
        if (!key) {
            unsigned folder = msi_row_key(p->dirs, msi_raw(t, i, 2));
            // Delay existence checks until InstallFiles has added all
            // nonempty target directories as well as CreateFolders.
            if (folder >= p->dirs->rows)
                return 0;
            continue;
        }
        unsigned file = msi_row_key(p->files, key);
        if (file == p->files->rows || msi_raw(p->files, file, 1) != msi_raw(t, i, 0))
            return 0;
    }
    return !!p->enabled;
}
// Translate the supported runtime defaults back to the Feature table
// layout. UIDisallowAbsent has no public setter and must be preserved.
static unsigned msi_feature_flags(MsiSession *s, MsiTable *t, unsigned row) {
    unsigned flags = msi_int(t, row, 7);
    if (row < ChoiceFeatures && s->feature_attributes[row]) {
        unsigned value = s->feature_attributes[row];
        return (flags & 16) | ((value & 16) >> 1) | (value & 32);
    }
    return flags;
}
static int msi_select_components(MsiPlan *p) {
    if (p->costed)
        return msi_costed_components(p);
    unsigned level = 1;
    MsiText requested = msi_get(p->session, MSI_LITERAL("INSTALLLEVEL"));
    if (requested.n && !msi_decimal(requested, &level))
        return 0;
    if (p->features->rows > ChoiceFeatures || level > 32767)
        return 0;
    p->choices.threshold = level;
    unsigned selected = 0, attached = 0;
    for (unsigned i = 0; i < p->features->rows; i++) {
        int needed = msi_int(p->features, i, 5);
        unsigned folder = msi_raw(p->features, i, 6);
        if (msi_raw(p->features, i, 1) || needed < 0 ||
            (msi_feature_flags(p->session, p->features, i) & ~56u) ||
            (folder && msi_row_key(p->dirs, folder) == p->dirs->rows))
            return 0;
        p->choices.levels[i] = needed;
        p->choices.path[i] = 1u << i;
        if (needed && (unsigned)needed <= level)
            selected |= 1u << i;
    }
    p->chosen_features = selected;
    for (unsigned i = 0; i < p->links->rows; i++) {
        unsigned feature = msi_row_key(p->features, msi_raw(p->links, i, 0));
        unsigned component = msi_row_key(p->components, msi_raw(p->links, i, 1));
        if (feature == p->features->rows || component == p->components->rows)
            return 0;
        attached |= 1u << component;
        if (selected & (1u << feature))
            p->selected |= 1u << component;
    }
    for (unsigned i = 0; i < p->components->rows; i++) {
        unsigned key = msi_row_key(p->files, msi_raw(p->components, i, 5));
        int attr = msi_int(p->components, i, 3);
        if (!(attached & (1u << i)) || key == p->files->rows ||
            msi_raw(p->files, key, 1) != msi_raw(p->components, i, 0) ||
            !msi_guid(msi_field(p, p->components, i, 1)) || (attr != 0 && attr != 256) ||
            msi_row_key(p->dirs, msi_raw(p->components, i, 2)) == p->dirs->rows)
            return 0;
        unsigned ok = msi_condition(p->session, msi_field(p, p->components, i, 4));
        if (ok == ConditionError)
            return 0;
        if (ok)
            p->choices.eligible |= 1ull << i;
        if (ok && (p->selected & (1u << i)))
            p->enabled |= 1u << i;
    }
    return p->enabled != 0;
}
// Initial, create-only deployment. Validate numeric version/language
// metadata even for skipped members. Replacements and companion files
// require the separate Windows file-versioning rules.
static int msi_file_numbers(MsiText text, u16 separator, unsigned limit) {
    if (!text.n)
        return 1;
    unsigned value = 0, digits = 0, fields = 0;
    for (unsigned i = 0; i <= text.n; i++) {
        unsigned c = i < text.n ? text.s[i] : separator;
        if (c == separator) {
            if (!digits || ++fields > limit)
                return 0;
            value = digits = 0;
        } else {
            if (c < '0' || c > '9' || ++digits > 5)
                return 0;
            value = 10 * value + c - '0';
            if (value > 65535)
                return 0;
        }
    }
    return 1;
}
static int msi_fresh_file_metadata(MsiPlan *p, unsigned r) {
    const MsiTable *t = p->files;
    unsigned flags = msi_int(t, r, 6);
    if (flags == MsiNull)
        flags = 0;
    if (p->costed && p->compressed) {
        if (flags & ~(512u | 16384u))
            return 0;
        return msi_file_numbers(msi_field(p, t, r, 4), '.', 4) &&
               msi_file_numbers(msi_field(p, t, r, 5), ',', 32);
    }
    return (!flags || flags == (p->compressed ? 16384u : 8192u)) &&
           !msi_raw(t, r, 4) && !msi_raw(t, r, 5);
}
static int msi_fresh_hash_rows(MsiPlan *p) {
    MsiTable *hash = msi_table(p->db, MSI_LITERAL("MsiFileHash"));
    if (!hash)
        return 1;
    if (!p->costed || !msi_columns(hash, "File_ Options HashPart1 HashPart2 HashPart3 HashPart4",
                                   0x3e, 1))
        return 0;
    for (unsigned i = 2; i < 6; i++)
        if (hash->columns[i].width != 4)
            return 0;
    for (unsigned i = 0; i < hash->rows; i++) {
        unsigned row = msi_row_key(p->files, msi_raw(hash, i, 0));
        if (row == p->files->rows || msi_raw(p->files, row, 4) || msi_int(hash, i, 1))
            return 0;
    }
    // An existing destination is always rejected by the broker. No
    // destination hash comparison or reuse of an old file is performed.
    return 1;
}
static int msi_file_cost(MsiPlan *p) {
    if (!msi_fresh_hash_rows(p))
        return 0;
    MsiTable *files = p->files, *media = p->media;
    if (media->rows != 1 || msi_int(media, 0, 0) != 1 || msi_int(media, 0, 1) != (int)files->rows ||
        !!msi_raw(media, 0, 3) != !!p->compressed || msi_raw(media, 0, 4) || msi_raw(media, 0, 5))
        return 0;
    unsigned seen = 0;
    for (unsigned r = 0; r < files->rows; r++) {
        int size = msi_int(files, r, 3), seq = msi_int(files, r, 7);
        if (size < 0 || seq < 1 || seq > (int)files->rows || (seen & (1u << seq)) ||
            !msi_fresh_file_metadata(p, r) ||
            msi_row_key(p->components, msi_raw(files, r, 1)) == p->components->rows ||
            (unsigned)size > 256u * 1024 * 1024 - p->bytes)
            return 0;
        seen |= 1u << seq;
        p->bytes += size;
    }
    return 1;
}
#include "msicabinet.h"
#include "msiduplicate.h"
static int msi_plan_files(MsiPlan *p) {
    p->action_stop = "files-directories";
    for (unsigned d = 0; d < p->dirs->rows; d++)
        if (!msi_folder(p, d))
            return 0;
    if (!msi_select_components(p))
        return 0;
    MsiTable *files = p->files;
    p->action_stop = "files-members";
    unsigned mask = 0, retained = 0;
    for (unsigned seq = 1; seq <= files->rows; seq++) {
        unsigned row = 0;
        while (row < files->rows && msi_int(files, row, 7) != (int)seq)
            row++;
        if (row == files->rows)
            return 0;
        unsigned component = msi_row_key(p->components, msi_raw(files, row, 1));
        if (component == p->components->rows || component >= 64)
            return 0;
        if (!(p->enabled & (1ull << component))) {
            if (p->archive && !p->costed)
                return 0;
            continue;
        }
        mask |= 1u << (seq - 1);
        retained += msi_int(files, row, 3);
        unsigned folder = msi_row_key(p->dirs, msi_raw(p->components, component, 2));
        if (!msi_add_target(p, folder))
            return 0;
        Name source = p->folders[folder].source, target = p->folders[folder].target;
        MsiText name = msi_field(p, files, row, 2);
        if (!msi_leaf(&target, name, 0))
            return 0;
        if (p->compressed) {
            if (!msi_stage_member(p, &target, seq))
                return 0;
        } else if (!msi_leaf(&source, name, 0) ||
                   !msi_stage(p, &source, &target, msi_int(files, row, 3)))
            return 0;
    }
    if (p->archive && p->costed) {
        p->action_stop = "files-folder-key";
        for (unsigned i = 0; i < p->components->rows; ++i) {
            if (!(p->enabled & (1ull << i)) || msi_raw(p->components, i, 5))
                continue;
            unsigned row = msi_row_key(p->dirs, msi_raw(p->components, i, 2));
            if (row >= p->dirs->rows || !p->folders[row].target.ch[0] ||
                !msi_folder_alias(p, row))
                return 0;
        }
        if (!retained || retained > p->bytes)
            return 0;
        p->write_mask = mask == (1u << files->rows) - 1 ? 0 : mask;
        p->bytes = retained;
    }
    if (p->duplicate_files && !msi_plan_duplicates(p, mask))
        return 0;
    p->action_stop = "files-attachments";
    if (p->additions && (!p->archive || !p->costed || !p->registration))
        return 0;
    for (unsigned i = 0; i < p->additions; i++) {
        MsiAttachment *file = p->extra + i;
        u8 *entry = p->batch.data + p->batch.n;
        if (!file->size || !msi_stage(p, 0, &file->name, file->size))
            return 0;
        encode(entry, 2, DeployArchive);
    }
    p->action_stop = 0;
    return mask && p->batch.b;
}
