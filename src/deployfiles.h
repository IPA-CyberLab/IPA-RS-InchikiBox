// This is a volume operation, not an MSI parser. Only create fresh files
// from existing session files or a bounded inline payload. A transaction is handled synchronously
// by one broker, with no guest callback, disk I/O, or wake-up during validation.
static u32 deploy_volume(const Message *m) {
    if (!m->b || m->b > FileCount || m->n > FileBytes || m->c > 1)
        return 87;
    const MemoryFile *source[FileCount] = {0};
    const u8 *payload[FileCount] = {0};
    unsigned old = file_count, pos = 0, wanted = 0, copies = 0;
    unsigned room = volume_capacity - committed_except(0);
    u32 status = 0;
    for (unsigned i = 0; i < m->b; i++) {
        status = 87;
        if (m->n - pos < 8)
            break;
        const u8 *entry = m->data + pos;
        unsigned from = decode(entry, 2), to = decode(entry + 2, 2), bytes = decode(entry + 4, 4);
        pos += 8;
        int embedded = from == DeployInline;
        unsigned names = (embedded ? 0 : from) + to;
        if (names > m->n - pos || (!from && bytes) || (embedded && bytes > m->n - pos - names))
            break;
        Name dest = {0}, src = {0};
        status = 123;
        if (!disk_name(&dest, entry + 8 + (embedded ? 0 : from), to, 0) ||
            (!embedded && from && !disk_name(&src, entry + 8, from, 0)))
            break;
        pos += names;
        const u8 *body = m->data + pos;
        if (embedded)
            pos += bytes;
        status = 3;
        if (!disk_parent_exists(&dest))
            break;
        MemoryFile *exists = find_disk(&dest);
        if (exists) {
            status = 80;
            if (from || !exists->directory || exists->pending)
                break;
            status = 0;
            continue;
        }
        status = 112;
        if (file_count == FileCount || last_file_index >= ~1ul - (file_count - old) ||
            bytes > room - wanted)
            break;
        if (embedded) {
            payload[file_count] = body;
            copies++;
            wanted += bytes;
        } else if (from) {
            MemoryFile *item = find_disk(&src);
            status = 2;
            if (!item || item >= files + old)
                break;
            status = 5;
            if (item->pending || item->directory)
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
        files[file_count++] = (MemoryFile){.name = dest, .directory = !from, .length = bytes};
        status = 0;
    }
    if (!status && (pos != m->n || !copies))
        status = 87;
    if (status || !m->c) {
        memset(files + old, 0, (file_count - old) * sizeof(*files));
        file_count = old;
        return status;
    }
    // Only appends remain. All space and identities were checked above.
    for (unsigned i = old; i < file_count; i++) {
        MemoryFile *dst = files + i;
        const MemoryFile *src = source[i];
        if (src || payload[i]) {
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
    state_dirty = 1;
    for (unsigned i = old; i < file_count; i++)
        watch_name(files + i, ActionAdded);
    return 0;
}
static void deploy_request(unsigned owner, Message *m) {
    u32 status = 5;
    if (system_services && owner == 1 && net_host.phase == NetServing &&
        net_host.active == InstallerPort + 1 && net_host.claimed && !net_host.installed &&
        net_host.number == m->a &&
        service_group.entries[InstallerPort].status[1] == ServiceRunning) {
        status = deploy_volume(m);
        if (!status && m->c)
            net_host.installed = 1;
    }
    m->n = 0;
    m->value = status;
}
