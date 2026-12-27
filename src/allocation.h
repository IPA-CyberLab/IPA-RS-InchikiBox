// Report the same logical allocation in standard information, directory
// listings and change notifications. This is a model for a newly created,
// uncompressed unnamed stream on the reference volume. It does not reserve
// slots in the private byte pool, whose capacity is tracked separately.
static u64 stream_allocation(u64 bytes, const Name *path) {
    unsigned characters = units(path) - leaf_index(path);
    unsigned resident = 640 - (characters / 4) * 8;
    u64 alignment = bytes <= resident ? 8 : ClusterBytes;
    return (bytes + alignment - 1) & ~(alignment - 1);
}
