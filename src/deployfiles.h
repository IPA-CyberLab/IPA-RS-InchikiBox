// This is a volume operation, not an MSI parser. Only create fresh files
// from existing session files or a bounded inline payload. A transaction is handled synchronously
// by one broker, with no guest callback, disk I/O, or wake-up during validation.
#include "deployservice.h"
static MemoryFile program_candidate;
static u32 program_member(unsigned old, int commit) {
    MemoryFile *found = find_disk(&deferred.file);
    if (!found || found < files + old || found->directory || found->pending ||
        !found->archive || found->length != deferred.bytes)
        return 193;
    if (commit) {
        if (program_phase != ProgramComplete || program_candidate.archive != found->archive ||
            program_candidate.length != found->length ||
            !same_name(&program_candidate.name, &found->name))
            return 5;
    } else
        program_candidate = *found;
    return 0;
}
static u32 validate_start_volume(const Message *m, unsigned *cache_bytes, ScArgView *launch) {
    if (!m->b || m->b > entry_limit() || m->c > 1 ||
        (m->n > FileBytes && !separate_manifest(m)))
        return 87;
    int archive = m->op == PrepareArchive;
    if (archive && (!archive_capacity || state_fd < 0 || archive_used || !m->value ||
                    m->value > archive_capacity))
        return 112;
    if (!!m->service_bytes != machine_install() || m->service_bytes > m->n)
        return 5;
    // Only the broker needs a draft, for this synchronous transaction.
    // Do not reserve these pages in every guest image or retain pointers
    // to a previous request. The commit copies all durable values.
    RegDraft draft = {0};
    ScRecord registration = {0};
    ProductRecord product = {0};
    unsigned bytes_used = m->n - m->service_bytes;
    unsigned stored = 0;
    const MemoryFile *source[PackageEntries] = {0};
    const u8 *payload[PackageEntries] = {0};
    unsigned old = file_count, pos = 0, wanted = 0, copies = 0;
    unsigned room = volume_capacity - committed_except(0);
    u32 status = 0;
    for (unsigned i = 0; i < m->b; i++) {
        status = 87;
        if (bytes_used - pos < 8)
            break;
        const u8 *entry = m->data + pos;
        unsigned from = decode(entry, 2), to = decode(entry + 2, 2), bytes = decode(entry + 4, 4);
        pos += 8;
        // A fresh installation may depend on an absent legacy file.
        // Repeat the check in the broker at validation and at commit.
        // This packet has no authority to delete or replace anything.
        if (from == DeployAbsent) {
            if (!archive || !machine_install() || bytes || to > bytes_used - pos)
                break;
            Name legacy = {0};
            status = 123;
            if (!disk_name(&legacy, m->data + pos, to, 0))
                break;
            status = 80;
            if (find_disk(&legacy))
                break;
            pos += to;
            status = 0;
            continue;
        }
        int embedded = from == DeployInline, backed = from == DeployArchive;
        if (backed ? (!archive || !bytes) : (archive && from))
            break;
        unsigned source_bytes = embedded || backed ? 0 : from;
        unsigned names = source_bytes + to;
        if (names > bytes_used - pos || (!from && bytes) ||
            (embedded && bytes > bytes_used - pos - names))
            break;
        Name dest = {0}, src = {0};
        status = 123;
        if (!disk_name(&dest, entry + 8 + source_bytes, to, 0) ||
            (source_bytes && !disk_name(&src, entry + 8, from, 0)))
            break;
        pos += names;
        const u8 *body = m->data + pos;
        if (embedded)
            pos += bytes;
        status = 3;
        if (!disk_parent_exists(&dest))
            break;
        if (!parent_permits(&dest, !from)) {
            status = 5;
            break;
        }
        MemoryFile *exists = find_disk(&dest);
        if (exists) {
            status = 80;
            if (from || !exists->directory || exists->pending)
                break;
            status = 0;
            continue;
        }
        status = 112;
        if (file_count >= entry_limit() || last_file_index >= ~1ul - (file_count - old) ||
            (!backed && bytes > room - wanted))
            break;
        unsigned archive_offset = 0;
        if (backed) {
            if (bytes > archive_capacity - stored)
                break;
            archive_offset = stored + 1;
            stored += bytes;
            copies++;
        } else if (embedded) {
            payload[file_count] = body;
            copies++;
            wanted += bytes;
        } else if (from) {
            MemoryFile *item = find_disk(&src);
            status = 2;
            if (!item || item >= files + old)
                break;
            status = 5;
            if (item->archive || item->pending || item->directory || !file_permits(item, FileRead))
                break;
            status = 32;
            if (disk_denies(item, 1))
                break;
            status = 13;
            if (item->length != bytes)
                break;
            source[file_count] = item;
            copies++;
            wanted += bytes;
        }
        // Temporary metadata permits validation of nested parent directories
        // and duplicate names. None of the live data or IDs have changed.
        MemoryFile *created = files + file_count++;
        *created = (MemoryFile){
            .name = dest, .directory = !from, .length = bytes, .archive = archive_offset};
        status = inherit_acl(&created->acl, &dest, !from, archive && machine_install());
        if (status)
            break;
    }
    if (!status && (pos != bytes_used || !copies || (archive && stored != m->value)))
        status = 87;
    if (!status && machine_install())
        status = deploy_registration(&registration, &product, &draft, m, old, launch);
    // Only the last extent of a validated registration can be a
    // broker-produced cache. A larger volume does not grant the worker
    // permission to upload more than the original 256 MiB payload limit.
    if (!status && archive) {
        unsigned cache = product.fields[ProductId].ch[0] ? media_length : 0;
        if (cache >= stored || stored - cache > 256u * 1024 * 1024)
            status = 112;
        else if (cache_bytes)
            *cache_bytes = cache;
    }
    if (!status && !acl_room(0, 0))
        status = 112;
    if (!status && deferred.slot)
        status = archive ? program_member(old, m->c) : 5;
    if (status || !m->c) {
        memset(files + old, 0, (file_count - old) * sizeof(*files));
        file_count = old;
        return status;
    }
    if (machine_install()) {
        if (install_service)
            saved_service = registration;
        if (install_application) {
            const u8 *manifest = m->n > FileBytes ? service_manifest : m->data + bytes_used;
            if (decode(manifest, 4) == AppRemovable) {
                application_files =
                    (ApplicationFiles){.first = last_file_index + 1, .count = file_count - old};
                for (unsigned i = old; i < file_count; ++i)
                    if (files[i].directory)
                        application_files.folders |= 1u << (i - old);
            }
        }
        saved_product = product;
        deploy_reg_commit(&draft);
    }
    // Only appends remain. All space and identities were checked above.
    for (unsigned i = old; i < file_count; i++) {
        MemoryFile *dst = files + i;
        const MemoryFile *src = source[i];
        if (dst->archive) {
            dst->nonresident = 1;
            dst->written = disk_now;
            dst->attributes = 0x21;
        } else if (src || payload[i]) {
            if (dst->length) {
                dst->bytes = volume + volume_used;
                memcpy(dst->bytes, src ? src->bytes : payload[i], dst->length);
                volume_used += dst->length;
            }
            dst->nonresident = dst->length > resident_limit(&dst->name);
            dst->written = src ? src->written : disk_now;
            dst->attributes = src ? src->attributes : 0x20;
        } else
            dst->written = disk_now;
        dst->identity = ++last_file_index;
        dst->created = dst->accessed = dst->changed = disk_now;
    }
    if (archive)
        archive_used = stored;
    state_dirty = 1;
    for (unsigned i = old; i < file_count; i++)
        watch_name(files + i, ActionAdded);
    if (install_service)
        sc_catalog_event(0, ScCreated);
    return 0;
}
static u32 validate_volume(const Message *m, unsigned *cache_bytes) {
    return validate_start_volume(m, cache_bytes, 0);
}
static u32 deploy_volume(const Message *m) {
    return validate_volume(m, 0);
}
static int installer_in_progress(unsigned owner) {
    return system_services && owner == 1 && net_host.phase == NetServing &&
           net_host.active == InstallerPort + 1 && net_host.claimed && !net_host.installed &&
           service_group.entries[InstallerPort].status[1] == ServiceRunning;
}
static int installer_owner(unsigned owner, unsigned request) {
    return request && net_host.number == request && installer_in_progress(owner);
}
static int service_read_allowed(unsigned owner, u32 request) {
    return archive_capacity && state_fd >= 0 && !archive_used && installer_owner(owner, request);
}
#include "installstore.h"
static void deploy_request(unsigned owner, Message *m) {
    u32 status = 5;
    if (installer_owner(owner, m->a)) {
        if (m->op == DeployFiles) {
            status = (channels[0].pending.c & StagePackageFiles) ? 5
                     : prepared.a                                ? 87
                                                                 : deploy_volume(m);
            if (!status && m->c)
                net_host.installed = 1;
        } else
            status = archive_request(m);
    }
    m->n = 0;
    m->value = status;
}
