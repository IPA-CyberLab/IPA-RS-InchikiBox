// File metadata stays at a stable address across changes to its contents.
// The broker serializes edits. No worker or view retains a pointer into the
// byte pool across an edit. Empty files occupy no space.
#pragma clang section bss = "ib_station"
static u8 default_volume[BaseVolume];
#pragma clang section bss = ""
static u8 *volume = default_volume;
static unsigned volume_used;
// The packed pool contains only logical bytes. An explicit reservation
// holds capacity for this stream without making zero-filled data readable.
static unsigned committed_except(const MemoryFile *except) {
    unsigned bytes = volume_used - (except && !except->archive ? except->length : 0);
    for (unsigned i = 0; i < file_count; i++) {
        const MemoryFile *f = files + i;
        if (f != except && f->reservation > f->length)
            bytes += f->reservation - f->length;
    }
    return bytes;
}
// Model successive extensions past the current allocation in clusters.
// The private file cursor remembers the number of allocation changes.
// Extra space is a transient hint, not a guaranteed reservation. Drop
// the hint if this session cannot accommodate the predicted extent.
static void record_growth(MemoryFile *file, FileCursor *cursor, unsigned previous) {
    unsigned required = rounded_stream(&file->name, file->length, 1) / ClusterBytes;
    unsigned old = previous / ClusterBytes;
    unsigned quantum = 1u << cursor->extensions;
    if (cursor->extensions < 8)
        cursor->extensions++;
    unsigned clusters = (old + quantum - 1) / quantum + (required - old);
    unsigned estimate = clusters * quantum * ClusterBytes;
    unsigned available = volume_capacity - committed_except(file);
    file->growth = estimate > required * ClusterBytes && estimate <= available ? estimate : 0;
}
// One lazy BSS buffer per single-threaded process. The broker processes
// these synchronous requests completely before reading another pipe.
// No buffer pointer crosses the wire, nor is one saved in a deferred wait.
static u8 transfer_bytes[VolumeBytes];
static int long_transfer(u32 op) {
    return op == ReadLarge || op == WriteLarge;
}
static int resize_contents(MemoryFile *file, unsigned size) {
    if (file->archive)
        return 0;
    unsigned old = file->length;
    if (old == size)
        return 1;
    if (size > old && size > volume_capacity - committed_except(file))
        return 0;
    u8 *start = old ? file->bytes : volume + volume_used;
    u8 *tail = start + old;
    long delta = (long)size - old;
    memmove(start + size, tail, volume + volume_used - tail);
    for (unsigned i = 0; i < file_count; i++) {
        MemoryFile *other = files + i;
        if (other != file && !other->archive && other->length && other->bytes >= tail)
            other->bytes += delta;
    }
    volume_used = volume_used - old + size;
    if (size > old)
        memset(start + old, 0, size - old);
    else
        memset(volume + volume_used, 0, old - size);
    file->bytes = size ? start : 0;
    file->length = size;
    if (size > old && size > resident_limit(&file->name))
        file->nonresident = 1;
    return 1;
}
