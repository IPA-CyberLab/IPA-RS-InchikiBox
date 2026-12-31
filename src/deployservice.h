// The operator-approved application and service profiles have distinct
// manifest headers. Both register a product in the file transaction.
// Only a service profile can include a service, permissions or arguments.
// A validated offset into the unpublished archive. This is never linked
// into the session volume or available through the ordinary disk API.
static MemoryFile install_candidate;
#include "deployregistry.h"
#include "deployrights.h"
static u32 deploy_product(ProductRecord *product, RegDraft *draft, const Message *m, unsigned old,
                          MemoryFile *f, const u8 *p, unsigned n, unsigned base, unsigned panel) {
    if (base + ProductBytes + panel > n)
        return 123;
    MemoryFile *cache = find_disk(&product_cache);
    if (!product_valid_cache(cache) || cache < files + old || cache == f ||
        cache->length != media_length || cache->archive - 1 + cache->length != m->value ||
        saved_product.fields[ProductId].ch[0] || !product_decode(product, p + base, ProductBytes))
        return 13;
    if (install_application)
        for (unsigned i = 0; i < 38; i++)
            if (assigned_package[i] != product->fields[ProductPackage].ch[i])
                return 1625;
    if (panel && !panel_decode(product, p + base + ProductBytes, cache, old, disk_now))
        return 13;
    unsigned rest = n - base - ProductBytes - panel;
    u32 status = deploy_reg_prepare(draft, product, p + base + ProductBytes + panel, &rest);
    if (status)
        return status;
    if (rest && (!product_link_decode(&product->links, p + n - rest, rest) ||
                 !product_link_targets(&product->links, old) ||
                 !deploy_reg_targets(draft, &product->links)))
        return 13;
    return 0;
}
enum { AppManifest = 0x31505041, AppRemovable = 0x32505041 }; // APP1 and APP2, private IPC
static u32 deploy_registration(ScRecord *r, ProductRecord *product, RegDraft *draft,
                               const Message *m, unsigned old, ScArgView *launch) {
    unsigned n = m->service_bytes;
    if (!machine_install() || m->op != PrepareArchive || !archive_capacity || !state_scope[0] ||
        !media_path || state_fd < 0)
        return 5;
    if (n < 8 || n > m->n || (m->n > FileBytes && !separate_manifest(m)))
        return 87;
    const u8 *p = m->n > FileBytes ? service_manifest : m->data + (m->n - n);
    if (install_application) {
        unsigned kind = decode(p, 4), flags = decode(p + 6, 2);
        if (install_service || start_installed || !assigned_package[0] ||
            (kind != AppManifest && kind != AppRemovable) || decode(p + 4, 2) || (flags & ~ScPanel))
            return 5;
        u32 status = deploy_product(product, draft, m, old, 0, p, n, 8, flags ? ArpRecordBytes : 0);
        if (status || kind != AppRemovable)
            return status;
        if (draft->bytes || saved_service.bound || !product->links.n || old >= file_count ||
            find_disk(&product_cache) != files + file_count - 1)
            return 50;
        for (unsigned i = old; i < file_count; ++i)
            if (!files[i].directory && !files[i].archive)
                return 50;
        return 0;
    }
    unsigned a = decode(p, 2), b = decode(p + 2, 2), c = decode(p + 4, 2);
    unsigned base = a + b + c + 8;
    unsigned options = decode(p + 6, 2);
    if (base > n || (options & ~(ScExtra | ScRights | ScPanel | ScStartArgs | ScImageArgs)) != 2 ||
        !parse_units(&r->name, p + 8, a, 0) || !sc_display_name(&r->display, p + 8 + a, b) ||
        !disk_name(&r->image, p + 8 + a + b, c, 0))
        return 123;
    if (options & ScExtra) {
        if (n - base < 4)
            return 13;
        unsigned text = decode(p + base, 2), deps = decode(p + base + 2, 2);
        base += 4;
        if (!(text + deps) || text + deps > n - base ||
            (text && !sc_display_name(&r->description, p + base, text)))
            return 13;
        if (deps) {
            unsigned err = decode_dependencies(r, p + base + text, deps);
            if (!err && start_installed)
                err = sc_requirements(r);
            if (err)
                return err;
        }
        base += text + deps;
    }
    ScArgView args = {0};
    if (options & ScStartArgs) {
        if (!start_installed || n - base < 4)
            return 13;
        unsigned count = decode(p + base, 2), bytes = decode(p + base + 2, 2);
        base += 4;
        if (!count || count > ScArgCount || bytes > ScArgBytes || bytes > n - base ||
            !sc_valid_vector(p + base, bytes, count))
            return 13;
        args = (ScArgView){p + base, bytes, count};
        base += bytes;
    }
    if (options & ScImageArgs) {
        if (n - base < 2)
            return 13;
        unsigned bytes = decode(p + base, 2);
        base += 2;
        if (bytes > n - base || !sc_display_name(&r->command, p + base, bytes))
            return 13;
        base += bytes;
    }
    if (options & ScRights) {
        unsigned used;
        u32 status = deploy_rights(r, old, p + base, n - base, &used);
        if (status)
            return status;
        base += used;
    }
    unsigned panel = (options & ScPanel) ? ArpRecordBytes : 0;
    if ((base != n || panel) && base + ProductBytes + panel > n)
        return 123;
    if (saved_service.name.ch[0] || group_index(&r->name) != SharedServices)
        return 1073;
    MemoryFile *f = find_disk(&r->image);
    if (!f || f < files + old || !f->archive || f->directory || !f->length)
        return 2;
    if (base != n) {
        u32 status = deploy_product(product, draft, m, old, f, p, n, base, panel);
        if (status)
            return status;
    }
    if (start_installed) {
        const Approval *a = &approved[2];
        if (!same_name(&r->command, &approved_service_args) || !a->reference ||
            approved_library_count[2] || a->bytes != f->length || f->length > LargeExeLimit ||
            !same_name(&a->name, &r->image))
            return 193;
        // Only install_begin asks for the view, on its recheck of
        // the private staged manifest. Validation and publication do not.
        if (launch)
            *launch = args;
        install_candidate = *f;
        installing.name = r->name;
    }
    r->start = 2;
    r->error = 1;
    r->bound = 1;
    return 0;
}
