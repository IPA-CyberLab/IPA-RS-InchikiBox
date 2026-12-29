// Query-only support for a locked, scoped snapshot. Keep this list closed:
// new broker operations never inherit permission to run during inspection.
#include "sha256.h"
static int inspect_allowed(const Message *m) {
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
