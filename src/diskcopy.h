// Progress copies stay entirely inside the private volume. Only the
// broker decides which stream, byte range and destination to touch next.
static u32 prepare_copy_target(const MemoryFile *src, Name *to, unsigned flags, unsigned keep_acl) {
    MemoryFile *dst = find_disk(to);
    if (!disk_parent_exists(to))
        return 3;
    if (!parent_permits(to, 0))
        return 5;
    if (dst) {
        if (flags & 2)
            return 1235; // Already cancelled: never truncate an existing file.
        if (dst->directory || dst->pending || dst->archive || file_flags(dst) & 3)
            return 5;
        if (flags)
            return 80;
        if (src == dst || disk_open(dst))
            return 32;
        // The user may request deletion from inside a later callback.
        if (!file_permits(dst,
                          FileWrite | (keep_acl ? 0 : FileWriteDac) | FileDelete | ReadMetadata))
            return 5;
    }
    unsigned committed = committed_except(dst);
    if (committed > volume_capacity || src->length > volume_capacity - committed ||
        (!keep_acl && !acl_room(dst, src->acl.size)))
        return 112;
    return 0;
}
static u32 start_disk_copy(unsigned owner, Message *m) {
    Name from = {0}, to = {0};
    // CopyFile2 retains the destination security descriptor. Record this
    // at open time so no later step can change which rights are needed.
    u32 keep_acl = m->c, flags = m->b;
    // Until both handles exist, a failure identifies which name was
    // being prepared. Do not expose the source length on a denied open.
    m->c = 1;
    if (m->value || m->b > 3 || keep_acl > 1 || m->inherit)
        return 87;
    if (m->a >= m->n || m->n > sizeof m->data || !disk_name(&from, m->data, m->a, 0) ||
        !disk_name(&to, m->data + m->a, m->n - m->a, 0))
        return 123;
    if (!disk_parent_exists(&from))
        return 3;
    MemoryFile *src = find_disk(&from);
    if (!src)
        return 2;
    if (src->directory || src->pending || src->archive || !file_permits(src, FileRead))
        return 5;
    unsigned i = free_slot(owner, OpenCount), j = free_slot(owner, i);
    if (i == OpenCount || j == OpenCount)
        return 4;
    CopyTrack *job = 0;
    for (unsigned k = 0; k < CopyDepth; ++k)
        if (!copy_tracks[owner][k].source) {
            job = &copy_tracks[owner][k];
            break;
        }
    if (!job)
        return 4;
    Handle *input = &handles[owner][i], *output = &handles[owner][j];
    FileCursor *cursor = free_cursor();
    if (!cursor)
        return 4;
    m->a = FileRead;
    m->b = 1;
    m->c = 3;
    u32 status = open_disk(input, &from, m, cursor, 0);
    if (status) {
        m->c = 1;
        return status;
    }
    if (used_ranges && src->length && !range_permits(owner, input, 0, src->length, 0)) {
        m->c = 3;
        release(input);
        return 33;
    }
    status = prepare_copy_target(src, &to, flags, keep_acl);
    cursor = free_cursor();
    if (!status && !cursor)
        status = 4;
    if (!status) {
        m->a = FileWrite | ReadMetadata;
        m->b = 0;
        m->c = 2;
        status = open_disk(output, &to, m, cursor, 0);
    }
    if (status) {
        // Only after opening the source and checking its byte range may
        // a failed destination report the first stream and its length.
        m->c = 2;
        m->a = src->length;
        release(input);
        return status;
    }
    m->a = issue_handle(owner, i);
    m->b = issue_handle(owner, j);
    m->c = src->length;
    *job = (CopyTrack){m->a, m->b, src->length, 0, src->revision, output->file->revision, keep_acl};
    return 0;
}
static u32 step_disk_copy(unsigned owner, Message *m) {
    u32 action = m->b;
    m->b = 0; // Only the broker may request a state save on a terminal step.
    if (m->n || m->c || m->inherit || action < CopyNext || action > CopyFinish)
        return 87;
    CopyTrack *job = 0;
    for (unsigned k = 0; k < CopyDepth; ++k) {
        CopyTrack *c = &copy_tracks[owner][k];
        if (c->source && c->source == m->value && c->target == m->a) {
            job = c;
            break;
        }
    }
    if (!job)
        return 6;
    Handle *input = lookup(owner, job->source), *output = lookup(owner, job->target);
    MemoryFile *src = input ? input->file : 0, *dst = output ? output->file : 0;
    u32 status = 0;
    if (!src || !dst)
        status = 6;
    else if (src->pending || dst->pending || src->revision != job->read_revision ||
             dst->revision != job->write_revision || src->length != job->total ||
             dst->length != job->done)
        status = 32;
    else if (action == CopyNext) {
        unsigned size = job->total - job->done;
        if (size > FileBytes)
            size = FileBytes;
        if (!size)
            status = 87;
        else if (used_ranges && (!range_permits(owner, input, job->done, size, 0) ||
                                 !range_permits(owner, output, job->done, size, 1)))
            status = 33;
        else if (!resize_contents(dst, job->done + size))
            status = 112;
        else {
            // Resizing can move both byte arrays.
            memcpy(dst->bytes + job->done, src->bytes + job->done, size);
            job->done += size;
            job->write_revision = ++dst->revision;
            dst->written = dst->changed = disk_now;
            input->cursor->offset = output->cursor->offset = job->done;
            state_dirty = 1;
            watch_modified(dst, WatchSize | WatchWrite);
            m->c = job->done;
            return 0;
        }
    } else if (action == CopyFinish) {
        if (job->done != job->total)
            status = 87;
        else if (!job->keep_acl && !acl_room(dst, src->acl.size))
            status = 112;
        else {
            dst->written = src->written;
            dst->changed = disk_now;
            dst->attributes = src->attributes;
            if (!job->keep_acl)
                dst->acl = src->acl;
            state_dirty = 1;
            watch_modified(dst, WatchWrite | WatchAttrs);
        }
    } else if (action == CopyCancel)
        unlink_entry(dst);
    // STOP keeps the data already committed, CANCEL removes the file.
    if (input)
        release(input);
    if (output)
        release(output);
    *job = (CopyTrack){0};
    m->b = 1;
    return status;
}
static void copy_disk_request(unsigned owner, Message *m) {
    u32 status = m->op == StartCopyDisk ? start_disk_copy(owner, m) : step_disk_copy(owner, m);
    m->value = !status;
    if (status && m->op == StartCopyDisk) {
        if (m->c != 2)
            m->a = 0;
        m->b = 0;
    }
    m->n = 0;
    if (status)
        m->error = status;
}
