// Query-only support for a locked, scoped snapshot. Keep this list closed:
// new broker operations never inherit permission to run during inspection.
#include "sha256.h"
// An operator-selected PE may be read only once, sequentially, by a
// metadata-only worker. Unlike --inspect-state there is no reader PE.
static Name inspect_program_name;
static unsigned inspect_program_limit, inspect_cursor;
static int inspect_closed, inspect_window;
static void inspect_read_program(unsigned owner, Message *m) {
    unsigned capacity = m->n;
    m->n = m->value = 0;
    m->error = 5;
    if (!inspect_state || !inspect_program_name.ch[0] || owner || clients != 1 || inspect_closed ||
        m->op != ReadImage || m->a || m->b != inspect_cursor || capacity != VolumeBytes)
        return;
    MemoryFile *f = find_disk(&inspect_program_name);
    if (!f || f->pending || f->directory) {
        m->error = 2;
        return;
    }
    if (!file_permits(f, FileRead) || disk_denies(f, 1) || mapped_file(f, 1))
        return;
    unsigned n = image_offer(f->length, inspect_cursor);
    if (!n || f->length > inspect_program_limit ||
        inspect_program_limit > (inspect_window ? PagedExeLimit : LargeExeLimit) ||
        (!f->archive && (!f->bytes || f->length > volume_capacity))) {
        m->error = 193;
        return;
    }
    if (f->archive) {
        unsigned room = ArchivePage - ((u64)f->archive - 1 + inspect_cursor) % ArchivePage;
        if (n > room)
            n = room;
        m->error = archive_read(f, inspect_cursor, transfer_bytes, n);
        if (m->error)
            return;
    } else {
        memcpy(transfer_bytes, f->bytes + inspect_cursor, n);
        m->error = 0;
    }
    m->value = f->length;
    m->n = n;
    inspect_cursor += n;
    inspect_closed = inspect_cursor == f->length;
}
static int inspect_allowed(const Message *m) {
    if (inspect_program_name.ch[0])
        return m->op == Diagnostic || (!inspect_closed && m->op == ReadImage);
    switch (m->op) {
    case Output:
    case ErrorOutput:
    case Diagnostic:
    case Timestamp:
    case FileTimeNow:
    case CommandLine:
    case ProcessInfo:
    case ReadDisk:
    case ReadAtDisk:
    case ReadLarge:
    case SeekDisk:
    case SizeDisk:
    case TypeDisk:
    case CloseObject:
    case DigestDisk:
    case QueryProduct:
        return 1;
    case ProductFeatureUse:
        return !m->a;
    case ScManager:
        return !(m->a & ~1u) && !m->n;
    case ScOpen:
        return m->a == ScQueryStatus;
    case ScQuery:
        return !m->a;
    case ScClose:
        return !m->n;
    case OpenDisk:
        return m->c == 3 && !(m->a & ~0x120089u);
    default:
        return 0;
    }
}
// Deliberately separate from guest CNG. One bounded pass per launch,
// with no change of file position or increase to the IPC allowance.
static unsigned inspect_digest(unsigned owner, Message *m) {
    static int consumed;
    if (!inspect_state || consumed)
        return 5;
    Handle *handle = lookup(owner, m->value);
    if (!handle || !handle->file)
        return 6;
    const MemoryFile *f = handle->file;
    if (!(handle->rights & 1) || f->directory || f->pending)
        return 5;
    if (f->length > 32u * 1024 * 1024)
        return 1816;
    consumed = 1;
    Sha256 hash;
    sha256_begin(&hash);
    if (f->archive) {
        for (unsigned pos = 0; pos < f->length;) {
            unsigned n = ArchivePage - (f->archive - 1 + pos) % ArchivePage;
            if (n > f->length - pos)
                n = f->length - pos;
            unsigned err = archive_read(f, pos, transfer_bytes, n);
            if (err)
                return err;
            sha256_feed(&hash, transfer_bytes, n);
            pos += n;
        }
    } else if (f->length) {
        if (!f->bytes || f->length > volume_capacity)
            return 30;
        sha256_feed(&hash, f->bytes, f->length);
    }
    sha256_end(&hash, m->data);
    m->n = 32;
    return 0;
}
