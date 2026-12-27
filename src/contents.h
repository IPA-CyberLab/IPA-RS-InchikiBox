// File metadata stays at a stable address across changes to its contents.
// The broker serializes edits. No worker or view retains a pointer into the
// byte pool across an edit. Empty files occupy no space.
static u8 volume[VolumeBytes];
static unsigned volume_used;
// One lazy BSS buffer per single-threaded process. The broker processes
// these synchronous requests completely before reading another pipe.
// No buffer pointer crosses the wire, nor is one saved in a deferred wait.
static u8 transfer_bytes[VolumeBytes];
static int long_transfer(u32 op) {
    return op == ReadLarge || op == WriteLarge;
}
static int resize_contents(MemoryFile *file, unsigned size) {
    unsigned old = file->length;
    if (old == size)
        return 1;
    if (size > VolumeBytes - (volume_used - old))
        return 0;
    u8 *start = old ? file->bytes : volume + volume_used;
    u8 *tail = start + old;
    long delta = (long)size - old;
    memmove(start + size, tail, volume + volume_used - tail);
    for (unsigned i = 0; i < file_count; i++) {
        MemoryFile *other = files + i;
        if (other != file && other->length && other->bytes >= tail)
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
