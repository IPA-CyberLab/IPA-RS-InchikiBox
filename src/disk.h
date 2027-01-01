// Private session volume. The broker only manipulates these objects. Names
// arriving over IPC never become Linux pathnames.
static MemoryFile *find_disk(const Name *name) {
    for (unsigned i = 0; i < file_count; i++)
        if (files[i].pending != DetachedStream && same_disk_name(&files[i].name, name))
            return files + i;
    return 0;
}
static int disk_directory(const Name *name) {
    if (!name->ch[0])
        return 1;
    MemoryFile *item = find_disk(name);
    return item && item->directory && !item->pending;
}
static int disk_parent_exists(const Name *name) {
    Name parent = parent_name(name);
    return disk_directory(&parent);
}
#include "diskacl.h"
#include "inheritacl.h"
static int disk_denies(MemoryFile *file, unsigned right) {
    if ((!right || (right & 4)) && mapped_file(file, 0))
        return 1;
    if (file->image_owners && (!right || (right & 6)))
        return 1;
    for (unsigned p = 0; p < Clients; p++)
        for (unsigned j = 0; j < opens[p]; j++) {
            Handle *h = &handles[p][j];
            if (h->file == file && (!right || (right & ~h->share)))
                return 1;
        }
    return 0;
}
static int open_file_handles(const MemoryFile *file) {
    for (unsigned p = 0; p < Clients; p++)
        for (unsigned j = 0; j < opens[p]; j++)
            if (handles[p][j].file == file)
                return 1;
    return 0;
}
static int disk_open(MemoryFile *file) {
    return disk_denies(file, 0);
}
#include "imagecount.h"
// Each operator-selected PE authorizes one file for one worker. A valid
// state checksum alone is insufficient to authorize execution.
typedef struct {
    unsigned bytes, consumed, cursor;
    const u8 *reference;
    Name name;
} Approval;
static Approval approved[Clients];
static Approval approved_libraries[Clients][LibraryLimit];
static unsigned approved_library_count[Clients];
static Approval *image_approval(unsigned owner, unsigned index) {
    if (owner >= Clients || index > approved_library_count[owner] || index > LibraryLimit)
        return 0;
    return index ? &approved_libraries[owner][index - 1] : approved + owner;
}
// The fixed panes and child launchers require distinct installed files.
// Only independently configured groups can share a read-only image.
static int share_installed, boot_from_volume, boot_network, application_child;
// Exact operator-supplied PackageCode for two executables in the same
// registered product. Empty in every ordinary service and child mode.
static u16 service_client_package[38];
// A regular volume image still fits in one packet. Only an immutable
// archive service with its own operator-supplied reference can be larger.
typedef u32 (*ImageRead)(const MemoryFile *, unsigned, u8 *, unsigned);
static unsigned image_offer(unsigned length, unsigned cursor) {
    if (cursor >= length)
        return 0;
    unsigned left = length - cursor;
    return left < VolumeBytes ? left : VolumeBytes;
}
// Single transfer for small images. For larger ones stop at an archive
// page boundary so that an unaligned image does not double the read cost.
static u32 match_image_part(const Approval *image, const MemoryFile *f, ImageRead fetch,
                            unsigned pos, unsigned *matched) {
    unsigned n = image_offer(image->bytes, pos);
    if (!fetch || !image->reference || !f->archive || !n || f->length != image->bytes ||
        f->length > LargeExeLimit)
        return 193;
    if (f->length > VolumeBytes) {
        unsigned room = VolumeBytes - ((u64)f->archive - 1 + pos) % VolumeBytes;
        if (n > room)
            n = room;
    }
    u32 status = fetch(f, pos, transfer_bytes, n);
    if (status)
        return status;
    unsigned difference = 0;
    for (unsigned i = 0; i < n; i++)
        difference |= transfer_bytes[i] ^ image->reference[pos + i];
    if (difference)
        return 193;
    *matched = n;
    return 0;
}
static u32 match_image(const Approval *image, const MemoryFile *f, ImageRead fetch) {
    unsigned pos = 0;
    do {
        unsigned n;
        u32 status = match_image_part(image, f, fetch, pos, &n);
        if (status)
            return status;
        pos += n;
    } while (pos < image->bytes);
    return 0;
}
// Reject skipped, repeated or short requests. No prefix can authorize
// execution. Return only bytes verified in this very read.
static void deliver_archive(Approval *image, const MemoryFile *f, ImageRead fetch,
                            unsigned capacity, Message *m) {
    if (!image || image->consumed || m->b != image->cursor ||
        !capacity || capacity != image_offer(image->bytes, image->cursor)) {
        m->error = 5;
        return;
    }
    unsigned n;
    m->error = match_image_part(image, f, fetch, image->cursor, &n);
    if (m->error)
        return;
    image->cursor += n;
    image->consumed = image->cursor == image->bytes;
    m->n = n;
    m->value = 1;
}
static int boot_archive(unsigned owner, const Approval *image) {
    if (service_client_package[0])
        return boot_from_volume && !application_child && owner < 2 && image == approved + owner;
    if (application_child) {
        // Only the approved set of the one application child may use
        // the archive. The service, network and ordinary launch paths
        // retain their original rules.
        if (owner != 1 || approved_library_count[1] > LibraryLimit || !image)
            return 0;
        for (unsigned i = 0; i <= approved_library_count[1]; ++i)
            if (image == image_approval(1, i))
                return 1;
        return 0;
    }
    return (boot_from_volume && owner == 1 && image == approved + 1) ||
           (boot_network && owner == 2 && image == approved + 2);
}
static u32 validate_image(unsigned owner, Approval *image, MemoryFile **selected) {
    if (!image || !image->reference || image->consumed)
        return 5;
    MemoryFile *f = find_disk(&image->name);
    if (!f || f->pending || f->directory)
        return 2;
    if ((application_child || service_client_package[0]) && !f->archive)
        return 193;
    if (!file_permits(f, FileRead | FileExecute))
        return 5;
    if (f->image_owners && (!share_installed || (f->image_owners & (1u << owner))))
        return 32;
    if (disk_denies(f, 1) || mapped_file(f, 1))
        return 32;
    for (unsigned p = 0; p < Clients; p++)
        for (unsigned i = 0; i < opens[p]; i++) {
            Handle *h = &handles[p][i];
            if (h->file == f && (h->rights & 6))
                return 32;
        }
    if (f->archive) {
        if (!boot_archive(owner, image) || image->cursor)
            return 193;
        u32 status = match_image(image, f, read_archive);
        if (status)
            return status;
    } else {
        if (!f->length || f->length != image->bytes || f->length > VolumeBytes)
            return 193;
        for (unsigned j = 0; j < f->length; j++)
            if (f->bytes[j] != image->reference[j])
                return 193;
    }
    *selected = f;
    return 0;
}
static u32 pin_image(unsigned owner) {
    // A failed CreateProcess may be retried. Do not leave a partial
    // reservation if one of the DLLs was missing, modified or busy.
    MemoryFile *selected[1 + LibraryLimit];
    if (owner >= Clients)
        return 5;
    unsigned count = approved_library_count[owner];
    if (count > LibraryLimit)
        return 5;
    for (unsigned i = 0; i <= count; i++) {
        u32 error = validate_image(owner, image_approval(owner, i), &selected[i]);
        if (error)
            return error;
        for (unsigned j = 0; j < i; ++j)
            if (selected[j] == selected[i])
                return 32;
    }
    // Several programs may share an installed image. Every set is
    // independently approved in full before any of its pins become live.
    for (unsigned i = 0; i <= count; i++)
        selected[i]->image_owners |= 1u << owner;
    return 0;
}
static void read_image(unsigned owner, Message *m) {
    Approval *image = image_approval(owner, m->a);
    unsigned capacity = m->n;
    m->n = m->value = 0;
    if (!image || !image->reference || image->consumed) {
        m->error = 5;
        return;
    }
    MemoryFile *f = find_disk(&image->name);
    if (!f || !(f->image_owners & (1u << owner)) || !f->length || f->length != image->bytes) {
        m->error = 5;
        return;
    }
    if (application_child && !f->archive) {
        m->error = 5;
        return;
    }
    if (f->archive) {
        if (!boot_archive(owner, image)) {
            m->error = 5;
            return;
        }
        deliver_archive(image, f, read_archive, capacity, m);
        return;
    }
    if (m->b || image->cursor || capacity > VolumeBytes || f->length > capacity) {
        m->error = 5;
        return;
    }
    memcpy(transfer_bytes, f->bytes, f->length);
    image->consumed = 1;
    m->n = f->length;
    m->value = 1;
}
static void detach_disk(MemoryFile *file) {
    resize_contents(file, 0);
    MemoryFile *last = files + (--file_count);
    if (file != last) {
        *file = *last;
        for (unsigned i = 0; i < sizeof sections / sizeof *sections; i++)
            if (sections[i].file == last)
                sections[i].file = file;
        for (unsigned p = 0; p < Clients; p++)
            for (unsigned j = 0; j < opens[p]; j++) {
                Handle *h = &handles[p][j];
                if (h->file == last)
                    h->file = file;
            }
    }
    memset(last, 0, sizeof *last);
    state_dirty = 1;
}
static void remove_disk(MemoryFile *file) {
    watch_name(file, ActionRemoved);
    detach_disk(file);
}
#include "folder.h"
#include "filedetails.h"
#include "dirlist.h"
static void unlink_entry(MemoryFile *file) {
    if (disk_open(file)) {
        file->pending = DeleteOnClose;
        state_dirty = 1;
    } else
        remove_disk(file);
}
// Drop the directory entry exactly once. Existing handles keep both
// the stream and its storage reservation until the last reference.
static void unlink_open_stream(MemoryFile *file) {
    watch_name(file, ActionRemoved);
    file->pending = DetachedStream;
    file->unlink_cursor = 0;
    state_dirty = 1;
}
static void move_entry(MemoryFile *file, const Name *name, MemoryFile *existing) {
    watch_move(file, name, existing);
    file->name = *name;
    if (file->length > resident_limit(name))
        file->nonresident = 1;
    file->changed = disk_now;
    // Compaction can move the source. Do not use its old pointer again.
    if (existing && existing != file)
        detach_disk(existing);
    state_dirty = 1;
}
#include "dirmove.h"
#include "byname.h"
#include "replacefile.h"
static u32 disk_path_operation(Message *m) {
    if (m->op == ReplaceDisk)
        return replace_disk(m);
    Name from = {0}, to = {0};
    int pair = m->op == MoveDisk || m->op == CopyDisk;
    if (m->op == AttributesDisk && !m->n) {
        m->value = 16;
        return 0;
    }
    unsigned n = pair ? m->a : m->n;
    if (n > m->n || m->n > sizeof m->data || !disk_name(&from, m->data, n, 0) ||
        (pair && !disk_name(&to, m->data + n, m->n - n, 0)))
        return 123;
    if (m->b > 1)
        return 87;
    if (!disk_parent_exists(&from) || (pair && !disk_parent_exists(&to)))
        return 3;
    MemoryFile *f = find_disk(&from);
    if (!f)
        return 2;
    if (f->pending)
        return 5;
    if (m->op == AttributesDisk) {
        if (!file_permits(f, ReadMetadata))
            return 5;
        m->value = file_flags(f);
        return 0;
    }
    if (f->archive)
        return 5;
    if (pair && !parent_permits(&to, f->directory))
        return 5;
    if (f->directory)
        return m->op == MoveDisk && file_permits(f, FileDelete) ? move_folder(f, &to) : 5;
    int copy = m->op == CopyDisk;
    if (!file_permits(f, copy ? FileRead : FileDelete))
        return 5;
    if (disk_denies(f, copy ? 1 : 4))
        return 32;
    if (m->op == DeleteDisk) {
        if (file_flags(f) & 1)
            return 5;
        unlink_entry(f);
        return 0;
    }
    MemoryFile *target = find_disk(&to);
    if (!copy && target == f) {
        // Access and delete sharing still apply. With the same spelling
        // there is no data to replace, name to change or event to publish.
        if (!same_name(&f->name, &to))
            move_entry(f, &to, target);
        return 0;
    }
    if (target) {
        if (target->archive || target->pending || target->directory)
            return 5;
        if (copy && m->b)
            return 80;
        if (!copy && !m->b)
            return 183;
        if (!file_permits(target, copy ? FileWrite | FileWriteDac : FileDelete))
            return 5;
        if (file_flags(target) & 1)
            return 5;
        if (target == f)
            return 32;
        // The source sharing check is complete. A path-based replacement
        // cannot remove a different live destination, even with SHARE_DELETE.
        if (disk_open(target))
            return !copy && open_file_handles(target) ? 5 : 32;
    }
    if (copy) {
        if (!acl_room(target, f->acl.size) ||
            f->length > volume_capacity - committed_except(target))
            return 112;
        int creating = !target;
        unsigned previous_size = target ? target->length : 0;
        u64 identity = target ? target->identity : 0;
        // Overwriting preserves the destination ID. Its content stamp
        // must advance even for a same-size copy from an older file.
        u32 revision = target ? target->revision + 1 : 0;
        if (!target) {
            if (file_count >= entry_limit() || last_file_index >= ~1ul)
                return 112;
            target = files + file_count++;
            identity = ++last_file_index;
        }
        if (!resize_contents(target, f->length))
            return 112;
        u8 *bytes = target->bytes;
        *target = *f;
        target->bytes = bytes;
        if (f->length)
            memcpy(bytes, f->bytes, f->length);
        target->reservation = target->growth = 0;
        target->image_owners = 0;
        target->identity = identity;
        target->revision = revision;
        target->created = target->accessed = target->changed = disk_now;
        target->name = to;
        target->nonresident = target->length > resident_limit(&to);
        if (creating)
            watch_name(target, ActionAdded);
        else
            watch_modified(target, WatchWrite | WatchAttrs |
                                       (previous_size != target->length ? WatchSize : 0));
    } else {
        move_entry(f, &to, target);
    }
    state_dirty = 1;
    return 0;
}
static void disk_names(Message *m) {
    m->value = 1;
    unsigned status = disk_path_operation(m);
    m->n = 0;
    if (status) {
        m->value = m->op == AttributesDisk ? 0xffffffffu : 0;
        m->error = status;
    }
}
static u32 allocate_disk(Handle *h, u64 size) {
    MemoryFile *f = h->file;
    if (!(h->rights & 2))
        return 5;
    if (f->directory)
        return 1;
    if (size >> 63)
        return 87;
    if (mapped_file(f, 0))
        return 1224;
    if (size > volume_capacity)
        return 112;
    // The observed file system rounds before comparing with EOF.
    // Growing an allocation explicitly can spill a resident stream.
    int spill = f->nonresident || size > stream_allocation(f, &f->name);
    unsigned reserved = rounded_stream(&f->name, size, spill);
    if (reserved > volume_capacity - committed_except(f))
        return 112;
    unsigned old = f->length;
    if (reserved < old && !resize_contents(f, reserved))
        return 112;
    f->reservation = reserved;
    f->growth = 0;
    if (spill && !f->nonresident) {
        f->nonresident = 1;
        state_dirty = 1;
    }
    if (reserved < old) {
        watch_modified(f, WatchSize | WatchWrite);
        f->revision++;
        f->written = f->changed = disk_now;
        state_dirty = 1;
    }
    return 0;
}
static u32 disk_seek(Handle *h, Message *m) {
    if (!h || !h->file)
        return 6;
    MemoryFile *f = h->file;
    if (m->n)
        return 87;
    if (f->archive && (m->op == AllocateDisk || m->op == EndDisk || m->op == ResizeDisk))
        return 5;
    if (m->op == AllocateDisk)
        return allocate_disk(h, ((u64)m->b << 32) | m->a);
    if (f->directory && (m->op == SeekDisk || m->op == EndDisk || m->op == ResizeDisk))
        return 1;
    u64 result;
    if (m->op == DescribeDisk) {
        m->c = !!f->pending;
        result = f->length;
    } else if (m->op == CursorDisk)
        result = h->cursor->offset;
    else if (m->op == SizeDisk)
        result = f->length;
    else if (m->op == TypeDisk)
        result = 1;
    else if (m->op == SeekDisk) {
        if (!(h->rights & 3))
            return 5;
        if (m->c > 2)
            return 87;
        u64 base = m->c == 2 ? f->length : m->c == 1 ? h->cursor->offset : 0;
        u32 status = seek_position(m, base, &result);
        if (status)
            return status;
        h->cursor->offset = result;
    } else {
        if (!(h->rights & 2))
            return 5;
        if (mapped_file(f, 0))
            return 1224;
        result = m->op == ResizeDisk ? ((u64)m->b << 32) | m->a : h->cursor->offset;
        if (result >> 63)
            return 87;
        unsigned previous = f->length;
        if (result > volume_capacity || !resize_contents(f, result))
            return 112;
        // Extending via SetEndOfFile may spill one eight-byte unit
        // earlier than extending via a write in the reference records.
        if (result > previous && result + 8 > resident_limit(&f->name))
            f->nonresident = 1;
        // The explicit EOF supersedes the reservation, even if the
        // logical length is unchanged or grows into a reserved cluster.
        f->reservation = f->growth = 0;
        if (previous != result)
            watch_modified(f, WatchSize | WatchWrite);
        f->revision++;
        f->written = f->changed = disk_now;
        state_dirty = 1;
    }
    m->a = result;
    m->b = result >> 32;
    return 0;
}
static void disk_position(Handle *h, Message *m) {
    u32 status = disk_seek(h, m);
    m->n = 0;
    m->value = !status;
    if (status)
        m->error = status;
}
