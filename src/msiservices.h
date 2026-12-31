static int msi_cache_parent(MsiPlan *p) {
    static const Name directory = {u"Installer"};
    if (!p->cache_folder)
        p->cache_folder = msi_stage(p, 0, &directory, 0);
    return p->cache_folder;
}
// Keep the original database as a read-only local source in the same
// volume generation as its files, service and optional application entry.
static u32 msi_cache_product(MsiPlan *p, ProductRecord *record) {
    if (!p->archive || p->session->index != MsiBooks ||
        (!p->panel && !msi_same(msi_get(p->session, MSI_LITERAL("ARPSYSTEMCOMPONENT")),
                               MSI_LITERAL("1"))))
        return 50;
    unsigned n = msi_external->cf.size;
    if (n > ProductCacheLimit || n < 1536 || n % 512)
        return 50;
    for (unsigned i = 0; i < ProductFields; i++) {
        MsiText field = msi_product_value(p->session, p->db, i);
        if (!field.n || field.n >= NameUnits || (i <= ProductPackage && !msi_guid(field)))
            return 50;
        memcpy(record->fields[i].ch, field.s, 2 * field.n);
    }
    if (!msi_cache_parent(p))
        return 1603;
    u8 *row = p->batch.data + p->batch.n;
    if (!msi_stage(p, 0, &product_cache, 0))
        return 1603;
    encode(row, 2, DeployArchive);
    encode(row + 4, 4, n);
    p->cache_bytes = n;
    return 0;
}
// Parse separators before field expansion. An expanded value cannot
// introduce a second property reference or splice in another service.
static unsigned msi_service_segment(MsiText field, unsigned first) {
    for (unsigned i = first; i + 2 < field.n; i++)
        if (field.s[i] == '[' && field.s[i + 1] == '~' && field.s[i + 2] == ']')
            return i;
    return field.n;
}
static int msi_service_text(MsiSession *session, MsiText field, Name *out) {
    unsigned used;
    if (!session || msi_expand_property(session, field, out->ch, NameUnits - 1, &used) || !used)
        return 0;
    for (unsigned i = 0; i < used; i++) {
        u16 c = out->ch[i];
        if (c < 32 || c == 127 || c == '[' || c == ']' || c == '{' || c == '}')
            return 0;
    }
    out->ch[used] = 0;
    return 1;
}
// ServiceControl.Arguments is a list of formatted strings, separate from
// ServiceInstall.Arguments (the persisted command line). Only separators
// in the original field split items. Expanded values remain literal.
typedef struct {
    unsigned count, used;
    u16 text[ScArgBytes / 2];
} MsiStartArgs;
static u32 msi_start_args(MsiSession *session, MsiText field, MsiStartArgs *args) {
    if (!field.n)
        return 0;
    unsigned first = 0;
    while (first <= field.n) {
        unsigned last = msi_service_segment(field, first);
        // Empty list elements have no verified ServiceControl semantics.
        if (first == last || args->count == ScArgCount || args->used >= ScArgBytes / 2)
            return 50;
        unsigned n;
        MsiText part = {field.s + first, last - first};
        u32 err = msi_expand_property(session, part, args->text + args->used,
                                      ScArgBytes / 2 - args->used - 1, &n);
        if (err)
            return err;
        if (!n)
            return 50;
        for (unsigned j = 0; j < n; j++)
            if (!args->text[args->used + j])
                return 50;
        args->used += n;
        args->text[args->used++] = 0;
        args->count++;
        if (last == field.n)
            break;
        first = last + 3;
    }
    return 0;
}
// One declarative InstallServices row, using a component's installed
// KeyPath. Only the explicit startup profile permits a ServiceControl row.
// Create-only: the broker checks the service is absent before accepting
// any file data. StopServices has no existing process to stop. Delete
// during install and non-waiting startup are unsupported.
static u32 msi_start_row(MsiPlan *p, const Name *key, unsigned component, MsiStartArgs *args) {
    MsiTable *t = msi_table(p->db, MSI_LITERAL("ServiceControl"));
    if (!start_installed)
        return t ? 50 : 0;
    Name control = {0};
    if (!msi_columns(t, "ServiceControl Name Event Arguments Wait Component_", 20, 1) ||
        t->rows != 1 || t->columns[2].width != 2 || t->columns[4].width != 2 || !msi_raw(t, 0, 0) ||
        !msi_service_text(p->session, msi_field(p, t, 0, 1), &control) ||
        !name_equal_folded(&control, key) || msi_raw(t, 0, 5) != component ||
        (msi_raw(t, 0, 4) && msi_int(t, 0, 4) != 1))
        return 50;
    unsigned events = msi_int(t, 0, 2);
    // Low nibble applies at installation. Bits 4, 5 and 7 apply only
    // at removal. This profile has no uninstall transaction.
    if (!(events & 1) || (events & ~0xb3u))
        return 50;
    if (!msi_raw(t, 0, 3))
        return 0;
    p->action_stop = "services-start-arguments";
    return msi_start_args(p->session, msi_field(p, t, 0, 3), args);
}
// Dependencies, unlike start arguments, include an explicit double
// terminator. Require each expanded element to fit the counted MULTI_SZ.
// The broker checks all names, duplicates and active prerequisites.
static int msi_service_dependencies(MsiSession *session, MsiText list, u16 *multi,
                                    unsigned *words) {
    unsigned used = 0;
    for (unsigned first = 0; first < list.n;) {
        unsigned last = msi_service_segment(list, first);
        if (last == list.n || used == NameUnits)
            return 0;
        if (last == first) {
            if (!used || last + 3 != list.n)
                return 0;
        } else {
            Name item = {0};
            if (!msi_service_text(session, (MsiText){list.s + first, last - first}, &item))
                return 0;
            unsigned n = units(&item);
            if (n >= NameUnits - used)
                return 0;
            memcpy(multi + used, item.ch, n * 2);
            used += n;
        }
        multi[used++] = 0;
        first = last + 3;
    }
    *words = used;
    return !used || (used > 1 && !multi[used - 2]);
}
// Construct the product's component-client list only after the file
// selections are final. It is committed with the local database and
// service, so an earlier failure can never publish a partial mapping.
static u32 msi_build_clients(MsiPlan *p, ProductLinks *links) {
    if (p->clients) {
        MsiTable *t = p->components;
        for (unsigned i = 0; i < t->rows; i++) {
            if (!(p->enabled & (1ull << i)))
                continue;
            MsiText guid = msi_field(p, t, i, 1);
            if (!guid.n)
                continue; // deliberately unregistered component
            if (!msi_guid(guid))
                return MsiInvalid;
            Name id = {0};
            memcpy(id.ch, guid.s, 2 * guid.n);
            ProductLink link = {.kind = LinkFile};
            if (!product_code(&id, link.code))
                return MsiInvalid;
            unsigned row = msi_row_key(p->dirs, msi_raw(t, i, 2));
            unsigned file = msi_row_key(p->files, msi_raw(t, i, 5));
            if (msi_int(t, i, 3) & 4) {
                RegEdit edit;
                unsigned pos = p->reg_client[i] - 1u;
                if (!product_reg_read(&edit, p->reg_batch.bytes, p->reg_batch.n, &pos))
                    return 50;
                link.kind = LinkRegistry;
                link.root = edit.root;
                link.name = edit.key;
                link.value = edit.value;
            } else {
                if (row >= p->dirs->rows || !p->folders[row].include)
                    return 50;
                link.name = p->folders[row].target;
                if (!msi_raw(t, i, 5))
                    link.kind = LinkFolder;
                else if (file >= p->files->rows || msi_raw(p->files, file, 1) != msi_raw(t, i, 0) ||
                         !msi_leaf(&link.name, msi_field(p, p->files, file, 2), 0))
                    return 50;
            }
            if (!product_link_add(links, &link))
                return 8;
        }
    }
    if (p->publish_features) {
        for (unsigned i = 0; i < p->features->rows; i++) {
            MsiText name = msi_field(p, p->features, i, 0);
            if (!name.n || name.n > 38)
                return MsiInvalid;
            ProductLink link = {.kind = p->chosen_features & (1u << i) ? LinkLocal : LinkAbsent};
            unsigned up = msi_raw(p->features, i, 1);
            if (up) {
                unsigned parent = msi_row_key(p->features, up);
                if (parent == p->features->rows || parent == i || parent >= LinkFeatures)
                    return MsiInvalid;
                link.parent = parent + 1;
            }
            memcpy(link.name.ch, name.s, 2 * name.n);
            if (!product_feature(&link.name))
                return MsiInvalid;
            if (!product_link_add(links, &link))
                return 8;
        }
    }
    return 0;
}
static u32 msi_permissions(MsiPlan *, u8 *, unsigned, unsigned *);
static u32 msi_plan_registration(MsiPlan *p, ProductRecord *product, unsigned *extra) {
    if (p->registration) {
        p->action_stop = "services-component-links";
        u32 error = msi_build_clients(p, &product->links);
        if (!error) {
            p->action_stop = "services-product-cache";
            error = msi_cache_product(p, product);
        }
        if (error)
            return error;
    }
    if ((p->write_registry || p->write_environment) && !p->registration)
        return 50;
    unsigned writes = product_reg_size(&p->reg_batch);
    unsigned panel = p->panel ? ArpRecordBytes : 0;
    *extra =
        p->registration ? ProductBytes + panel + writes + product_link_size(&product->links) : 0;
    return 0;
}
static u32 msi_finish_registration(MsiPlan *p, ProductRecord *product, unsigned extra) {
    Message *m = &p->batch;
    u8 *h = service_manifest;
    unsigned panel = p->panel ? ArpRecordBytes : 0;
    unsigned writes = product_reg_size(&p->reg_batch);
    if (extra) {
        product_encode(h + m->service_bytes, product);
        u8 *tail = h + m->service_bytes + ProductBytes;
        if (panel) {
            product->panel = p->panel;
            product->icon = p->panel_icon;
            encode(h + 6, 2, decode(h + 6, 2) | ScPanel);
            panel_encode(tail, product);
            tail += panel;
        }
        product_reg_encode(tail, &p->reg_batch);
        product_link_encode(tail + writes, &product->links);
        m->service_bytes += extra;
    }
    if (m->service_bytes <= FileBytes - m->n)
        memcpy(m->data + m->n, h, m->service_bytes);
    m->n += m->service_bytes;
    p->action_stop = 0;
    return 0;
}

static u32 msi_install_application(MsiPlan *p) {
    if (!p->registration || !p->archive || !p->costed || !assigned_package[0] || install_service ||
        start_installed)
        return 50;
    ProductRecord product = {0};
    unsigned extra;
    u32 status = msi_plan_registration(p, &product, &extra);
    if (status)
        return status;
    if (p->batch.n > FileBytes || extra > ServiceManifestBytes - 8)
        return 1603;
    // Retain the ordinary fresh-only format for partial or conditional
    // removal, registry changes, scripts and extra deletion instructions.
    unsigned removals = 6u | (p->shortcuts ? 1u : 0) | (p->duplicate_files ? 8u : 0);
    int reversible = p->removal_steps == removals && p->clients && p->publish_features &&
                     !p->write_registry && !p->write_environment && !p->scheduled.number &&
                     !p->program && !p->session->choices.absent &&
                     !msi_table(p->db, MSI_LITERAL("RemoveFile")) &&
                     !msi_table(p->db, MSI_LITERAL("RemoveRegistry"));
    encode(service_manifest, 8, reversible ? AppRemovable : AppManifest);
    p->batch.service_bytes = 8;
    return msi_finish_registration(p, &product, extra);
}
static u32 msi_install_services(MsiPlan *p) {
    p->action_stop = "services-schema";
    MsiTable *t = msi_table(p->db, MSI_LITERAL("ServiceInstall"));
    if (!msi_columns(
            t,
            "ServiceInstall Name DisplayName ServiceType StartType ErrorControl LoadOrderGroup "
            "Dependencies StartName Password Arguments Component_ Description",
            0x38, 1) ||
        t->rows != 1)
        return 50;
    for (unsigned i = 3; i <= 5; i++)
        if (t->columns[i].width != 4)
            return 50;
    for (unsigned i = 6; i <= 12; i++)
        if (i != 7 && i != 10 && i != 11 && i != 12 && msi_raw(t, 0, i))
            return 50;
    if (msi_int(t, 0, 3) != ServiceOwn || msi_int(t, 0, 4) != 2 || msi_int(t, 0, 5) != 1)
        return 50;
    p->action_stop = "services-dependencies";
    u16 multi[NameUnits];
    unsigned words;
    if (!msi_service_dependencies(p->session, msi_field(p, t, 0, 7), multi, &words))
        return 50;
    p->action_stop = "services-command";
    Name command = {0};
    MsiText line = msi_field(p, t, 0, 10);
    if (line.n && !msi_service_text(p->session, line, &command))
        return 50;
    unsigned image_args = line.n ? 2 + 2 * units(&command) : 0;
    p->action_stop = "services-description";
    Name description = {0}, key = {0}, display = {0};
    MsiText desc = msi_field(p, t, 0, 12);
    if (desc.n && !msi_service_text(p->session, desc, &description))
        return 50;
    unsigned description_units = units(&description);
    p->action_stop = "services-name";
    MsiText label = msi_field(p, t, 0, 2);
    if (!msi_service_text(p->session, msi_field(p, t, 0, 1), &key) ||
        (label.n && !msi_service_text(p->session, label, &display)))
        return 50;
    if (!label.n)
        display = key;
    unsigned owner = msi_raw(t, 0, 11);
    p->action_stop = "services-control";
    MsiStartArgs args = {0};
    u32 arg_status = msi_start_row(p, &key, owner, &args);
    if (arg_status)
        return arg_status;
    p->action_stop = "services-owner";
    unsigned component = msi_row_key(p->components, owner);
    if (component == p->components->rows || !(p->enabled & (1ull << component)))
        return 1603;
    unsigned file = msi_row_key(p->files, msi_raw(p->components, component, 5));
    unsigned folder = msi_row_key(p->dirs, msi_raw(p->components, component, 2));
    if (folder == p->dirs->rows || !p->folders[folder].include || file == p->files->rows ||
        msi_raw(p->files, file, 1) != owner)
        return 1603;
    Name image = p->folders[folder].target;
    if (!msi_leaf(&image, msi_field(p, p->files, file, 2), 0))
        return 1603;
    ProductRecord product = {0};
    unsigned extra;
    u32 product_status = msi_plan_registration(p, &product, &extra);
    if (product_status)
        return product_status;
    // Revalidate all three names and the referenced file in the broker.
    Message *m = &p->batch;
    unsigned a = 2 * units(&key), b = 2 * units(&display), c = 2 * units(&image);
    unsigned metadata = words || description_units ? 4 + 2 * (words + description_units) : 0;
    p->action_stop = "services-record-size";
    unsigned startup = args.count ? 4 + args.used * 2 : 0;
    if (m->n > FileBytes ||
        extra + metadata + startup + image_args + 8 + a + b + c > ServiceManifestBytes)
        return 1603;
    u8 *h = service_manifest;
    encode(h, 2, a);
    encode(h + 2, 2, b);
    encode(h + 4, 2, c);
    encode(h + 6, 2,
           msi_int(t, 0, 4) | (metadata ? ScExtra : 0) | (startup ? ScStartArgs : 0) |
               (image_args ? ScImageArgs : 0));
    memcpy(h + 8, key.ch, a);
    memcpy(h + 8 + a, display.ch, b);
    memcpy(h + 8 + a + b, image.ch, c);
    m->service_bytes = 8 + a + b + c;
    if (metadata) {
        u8 *info = h + m->service_bytes;
        encode(info, 2, description_units * 2);
        encode(info + 2, 2, words * 2);
        if (description_units)
            memcpy(info + 4, description.ch, description_units * 2);
        if (words)
            memcpy(info + 4 + description_units * 2, multi, words * 2);
        m->service_bytes += metadata;
    }
    if (startup) {
        u8 *info = h + m->service_bytes;
        encode(info, 2, args.count);
        encode(info + 2, 2, args.used * 2);
        memcpy(info + 4, args.text, args.used * 2);
        m->service_bytes += startup;
    }
    if (image_args) {
        u8 *info = h + m->service_bytes;
        encode(info, 2, image_args - 2);
        memcpy(info + 2, command.ch, image_args - 2);
        m->service_bytes += image_args;
    }
    p->action_stop = "services-permissions";
    unsigned permissions = 0;
    u32 permission_status = msi_permissions(p, h + m->service_bytes,
        ServiceManifestBytes - m->service_bytes - extra, &permissions);
    if (permission_status)
        return permission_status;
    if (permissions) {
        encode(h + 6, 2, decode(h + 6, 2) | ScRights);
        m->service_bytes += permissions;
    }
    return msi_finish_registration(p, &product, extra);
}
