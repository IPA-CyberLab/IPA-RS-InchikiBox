// CreateShortcuts for a freshly costed, local machine product. Resolve
// properties at this action, before any later setters can change them.
// The generated links and icons are data. They grant no launch rights.
#include "shelllink.h"
static int msi_link_suffix(Name *name, const u16 *suffix) {
    unsigned n = units(name);
    if (n > 4 && name->ch[n - 4] == '.' &&
        disk_fold(name->ch[n - 3]) == disk_fold(suffix[1]) &&
        disk_fold(name->ch[n - 2]) == disk_fold(suffix[2]) &&
        disk_fold(name->ch[n - 1]) == disk_fold(suffix[3]))
        return 1;
    if (n + 4 >= NameUnits)
        return 0;
    memcpy(name->ch + n, suffix, 10);
    return 1;
}
// Check the directory and every payload range without decoding images.
// A DOS/PE image or malformed resource is never relabeled as an ICO.
static u32 msi_icon_file(unsigned slot, unsigned size) {
    if (size < 22 || size > CfLinks * 512)
        return 50;
    u8 header[6], entries[16 * 64];
    u32 err = msi_stream_piece(msi_external, slot, 0, header, sizeof header);
    if (err)
        return err;
    if (decode(header, 4) != 0x10000)
        return 50;
    unsigned count = decode(header + 4, 2);
    if (!count || count > 64 || 16 * count > size - 6)
        return MsiInvalid;
    err = msi_stream_piece(msi_external, slot, 6, entries, 16 * count);
    if (err)
        return err;
    for (unsigned i = 0; i < count; i++) {
        u8 *entry = entries + i * 16;
        unsigned n = decode(entry + 8, 4), pos = decode(entry + 12, 4);
        if (entry[3] || !n || pos < 6 + 16 * count || pos > size || n > size - pos)
            return MsiInvalid;
    }
    return 0;
}
static u32 msi_shortcut_icon(MsiPlan *p, unsigned key, u16 *path, LinkString *result) {
    unsigned i = 0;
    while (i < p->additions && p->extra[i].key != key)
        i++;
    if (i == p->additions) {
        if (i == FileCount)
            return 8;
        MsiText name = p->db->strings[key];
        if (!msi_name(name) || !msi_cache_parent(p))
            return 50;
        unsigned source, size;
        u32 err = msi_object_source(p->db, name, 1, &source, &size);
        if (err)
            return err;
        unsigned slot = source - MsiLocalStreams - 1;
        err = msi_icon_file(slot, size);
        if (err)
            return err;
        MsiAttachment *file = p->extra + i;
        file->name = (Name){u"Installer"};
        if (!msi_leaf(&file->name, name, 0) || !msi_link_suffix(&file->name, u".ico"))
            return 50;
        file->stream = slot + 1;
        file->size = size;
        file->key = key;
        p->additions++;
        p->added_bytes += size;
    }
    *result = (LinkString){path, full_path(&p->extra[i].name, 0, (u8 *)path)};
    return 0;
}
// Plan registration before selecting archive extents. An icon that was
// already used by a shortcut is stored once and keeps the same name.
static u32 msi_plan_panel(MsiPlan *p) {
    if (!p->registration || !install_service)
        return 0;
    MsiText hidden = msi_get(p->session, MSI_LITERAL("ARPSYSTEMCOMPONENT"));
    if (msi_same(hidden, MSI_LITERAL("1")))
        return 0;
    if (hidden.n || !p->costed || !p->archive || !msi_same(
            msi_get(p->session, MSI_LITERAL("ALLUSERS")), MSI_LITERAL("1")))
        return 50;
    static const MsiText optional[] = {
        MSI_LITERAL("ARPHELPLINK"), MSI_LITERAL("ARPHELPTELEPHONE"), MSI_LITERAL("ARPCONTACT"),
        MSI_LITERAL("ARPCOMMENTS"), MSI_LITERAL("ARPINSTALLLOCATION"), MSI_LITERAL("ARPREADME"),
        MSI_LITERAL("ARPSIZE"), MSI_LITERAL("ARPURLINFOABOUT"), MSI_LITERAL("ARPURLUPDATEINFO")
    };
    for (unsigned i = 0; i < sizeof optional / sizeof *optional; ++i)
        if (msi_get(p->session, optional[i]).n)
            return 50;
    p->panel = ArpVisible;
    if (msi_get(p->session, MSI_LITERAL("ARPNOMODIFY")).n)
        p->panel |= ArpNoModify;
    if (msi_get(p->session, MSI_LITERAL("ARPNOREPAIR")).n)
        p->panel |= ArpNoRepair;
    if (msi_get(p->session, MSI_LITERAL("ARPNOREMOVE")).n)
        p->panel |= ArpNoRemove;
    MsiText icon = msi_get(p->session, MSI_LITERAL("ARPPRODUCTICON"));
    if (!icon.n)
        return 0;
    unsigned key = 1;
    while (key < p->db->ids && !msi_same(p->db->strings[key], icon))
        ++key;
    if (key == p->db->ids)
        return MsiInvalid;
    LinkString reference;
    u16 path[PathUnits];
    u32 error = msi_shortcut_icon(p, key, path, &reference);
    if (error)
        return error;
    for (unsigned i = 0; i < p->additions; ++i)
        if (p->extra[i].key == key && p->extra[i].stream) {
            p->panel_icon = p->extra[i].name;
            return 0;
        }
    return MsiInvalid;
}
static u32 msi_shortcut_target(MsiPlan *p, MsiText field, u16 *path, LocalShortcut *link) {
    unsigned n;
    u32 err = msi_expand_property(p->session, field, path, PathUnits, &n);
    if (err)
        return err;
    MsiTable *files = msi_table(p->db, MSI_LITERAL("File"));
    if (!n || !files || !files->data ||
        !msi_columns(files, "File Component_ FileName FileSize Version Language Attributes Sequence",
                     0xc8, 1))
        return 50;
    MsiText selected = {path, n};
    for (unsigned i = 0; i < files->rows; i++) {
        u16 candidate[PathUnits];
        unsigned used = 0;
        err = msi_formatted_path(p->session, msi_field(p, files, i, 0), 1, candidate, PathUnits,
                                 &used);
        if (err)
            return err;
        if (!msi_same(selected, (MsiText){candidate, used}))
            continue;
        int size = msi_int(files, i, 3);
        if (size <= 0)
            return MsiInvalid;
        link->target = (LinkString){path, n};
        link->size = size;
        return 0;
    }
    // This also rejects advertised shortcuts and targets outside the
    // selected files. Neither may be silently changed to a local target.
    return 50;
}
static u32 msi_shortcut_row(MsiPlan *p, MsiTable *t, unsigned r, u32 serial) {
    p->action_stop = "link-options";
    for (unsigned k = 12; k < t->count; k++)
        if (msi_raw(t, r, k))
            return 50;
    unsigned folder = msi_row_key(p->dirs, msi_raw(t, r, 1));
    if (folder >= p->dirs->rows || !p->folders[folder].resolved || !msi_add_target(p, folder))
        return 50;
    Name dest = p->folders[folder].target;
    if (!msi_leaf(&dest, msi_field(p, t, r, 2), 0) || !msi_link_suffix(&dest, u".lnk"))
        return 50;
    LocalShortcut link = {.serial = serial, .show = 1};
    if (msi_raw(t, r, 7))
        link.hotkey = msi_int(t, r, 7);
    if (msi_raw(t, r, 9) && msi_int(t, r, 9))
        return 50; // only standalone ICO files, one icon group
    if (msi_raw(t, r, 10))
        link.show = msi_int(t, r, 10);
    MsiText desc = msi_field(p, t, r, 6);
    link.description = (LinkString){desc.s, desc.n};
    if (msi_raw(t, r, 11)) {
        MsiText work = msi_cost_path(p->session, msi_field(p, t, r, 11), 0);
        if (work.n < 2 || work.s[work.n - 1] != '\\')
            return 50;
        link.working = (LinkString){work.s, work.n - 1};
    }
    p->action_stop = "link-target";
    u16 target[PathUnits], args[259], icon[PathUnits];
    u32 err = msi_shortcut_target(p, msi_field(p, t, r, 4), target, &link);
    if (err)
        return err;
    p->action_stop = "link-arguments";
    unsigned n;
    err = msi_expand_property(p->session, msi_field(p, t, r, 5), args, 259, &n);
    if (err)
        return err;
    link.arguments = (LinkString){args, n};
    if (msi_raw(t, r, 8)) {
        p->action_stop = "link-icon";
        err = msi_shortcut_icon(p, msi_raw(t, r, 8), icon, &link.icon);
        if (err)
            return err;
    }
    p->action_stop = "link-bytes";
    if (p->additions == FileCount)
        return 8;
    n = shortcut_write(p->content + p->content_bytes, FileBytes - p->content_bytes, &link);
    if (!n)
        return 50;
    p->extra[p->additions++] = (MsiAttachment){.name = dest, .size = n, .start = p->content_bytes};
    p->content_bytes += n;
    p->added_bytes += n;
    return 0;
}
static u32 msi_plan_shortcuts(MsiPlan *p) {
    p->action_stop = "link-table";
    MsiTable *t;
    u32 err = msi_action_table(p, MSI_LITERAL("Shortcut"), &t);
    if (err)
        return err;
    if (!msi_columns_limit(t, "Shortcut Directory_ Name Component_ Target Arguments Description "
                             "Hotkey Icon_ IconIndex ShowCmd WkDir", 0x680, 1, MsiRows) &&
        !msi_columns_limit(t, "Shortcut Directory_ Name Component_ Target Arguments Description "
                             "Hotkey Icon_ IconIndex ShowCmd WkDir DisplayResourceDLL "
                             "DisplayResourceId DescriptionResourceDLL DescriptionResourceId",
                           0xa680, 1, MsiRows))
        return 50;
    Message volume = {.op = VolumeInfo};
    if (!rpc(&volume) || volume.n != 16)
        return 5;
    for (unsigned r = 0; r < t->rows; r++) {
        p->action_stop = "link-component";
        int local;
        err = msi_selected_row(p, msi_raw(t, r, 3), &local);
        if (!err && local)
            err = msi_shortcut_row(p, t, r, decode(volume.data, 4));
        if (err)
            return err;
    }
    p->shortcuts = 1;
    p->action_stop = 0;
    return 0;
}
