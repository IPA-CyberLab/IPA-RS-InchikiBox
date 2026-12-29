// ABI layouts below are the two Windows 64-bit layouts. None use a
// Linux cpu_set_t or depend on the width of a Linux structure.
enum {
    RelCore,
    RelNuma,
    RelCache,
    RelPackage,
    RelGroup,
    RelDie,
    RelNumaEx,
    RelModule,
    RelAll = 0xffff
};
_Static_assert(GuestCpus == 1 && GuestGroups == 1,
               "extend CPU and node maps before adding processors");
static void topology_affinity(u8 *out) {
    memset(out, 0, 16);
    encode(out, 8, guest_affinity());
}
static void topology_cache(u8 *out, unsigned index) {
    ProcessorCache c = processor_caches[index];
    out[0] = c.level;
    out[1] = c.ways;
    encode(out + 2, 2, GuestLineBytes);
    encode(out + 4, 4, c.sets * c.ways * GuestLineBytes);
    encode(out + 8, 4, c.kind);
}
static unsigned logical_record(u8 *out, unsigned relation, unsigned index, int extended) {
    if (!extended) {
        memset(out, 0, 32);
        encode(out, 8, guest_affinity());
        encode(out + 8, 4, relation);
        if (relation == RelCache)
            topology_cache(out + 16, index);
        return 32;
    }
    unsigned bytes = relation == RelGroup ? 80 : relation == RelCache ? 56 : 48;
    memset(out, 0, bytes);
    encode(out, 4, relation);
    encode(out + 4, 4, bytes);
    if (relation == RelGroup) {
        encode(out + 8, 2, GuestGroups);
        encode(out + 10, 2, GuestGroups);
        out[32] = out[33] = GuestCpus;
        encode(out + 72, 8, guest_affinity());
    } else {
        // One GROUP_AFFINITY follows the WORD count. The preceding
        // fields have different widths in CACHE_RELATIONSHIP.
        unsigned offset = relation == RelCache ? 40 : 32;
        if (relation == RelCache)
            topology_cache(out + 8, index);
        encode(out + offset - 2, 2, GuestGroups);
        topology_affinity(out + offset);
    }
    return bytes;
}
static u32 logical_processors(int extended, const u64 *a) {
    u32 filter = extended ? (u32)a[0] : RelAll;
    u64 address = a[extended], length = a[extended + 1];
    if (!length)
        return error(87);
    if (filter > RelModule && filter != RelAll) {
        save(length, 4, 0);
        return error(31);
    }
    unsigned capacity = load(length, 4);
    access_at(length, 4, W);
    // A legacy NUMA query and a full-group NUMA query refer to the same
    // node. Only enumerate that node once when asked for all records.
    if (filter == RelNumaEx)
        filter = RelNuma;
    u8 output[5 * 48 + 80 + GuestCacheCount * 56];
    unsigned used = 0;
    for (unsigned relation = RelCore; relation <= (extended ? RelModule : RelPackage); ++relation) {
        if (relation == RelNumaEx || (filter != RelAll && filter != relation))
            continue;
        unsigned n = relation == RelCache ? GuestCacheCount : 1;
        for (unsigned i = 0; i < n; i++)
            used += logical_record(output + used, relation, i, extended);
    }
    if (capacity < used) {
        save(length, 4, used);
        return error(122);
    }
    if (!address)
        return error(87);
    memcpy(access_at(address, used, W), output, used);
    save(length, 4, used);
    return 1;
}
static u32 topology_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiGetLogicalProcessorInformation:
    case ApiGetLogicalProcessorInformationEx:
        return logical_processors(id == ApiGetLogicalProcessorInformationEx, a);
    case ApiGetProcessGroupAffinity: {
        if (a[0] != ~0ul)
            return error(InvalidHandle);
        if (!a[1])
            return error(87);
        u16 n = load(a[1], 2);
        save(a[1], 2, GuestGroups);
        if (n < GuestGroups)
            return error(122);
        if (!a[2])
            return error(87);
        save(a[2], 2, 0);
        return 1;
    }
    case ApiGetThreadGroupAffinity:
        if (a[0] != ~1ul && !thread_object(a[0]))
            return error(InvalidHandle);
        if (!thread_permits(a[0], ThreadQueryLimited))
            return error(5);
        if (!a[1])
            return error(87);
        topology_affinity(access_at(a[1], 16, W));
        return 1;
    case ApiGetNumaHighestNodeNumber:
        if (!a[0])
            return error(87);
        save(a[0], 4, 0);
        return 1;
    case ApiGetNumaProcessorNode:
    case ApiGetNumaProcessorNodeEx: {
        int extended = id == ApiGetNumaProcessorNodeEx;
        if (!a[1] || (extended && !a[0]))
            return error(87);
        unsigned group = extended ? load(a[0], 2) : 0;
        unsigned cpu = extended ? load(a[0] + 2, 1) : (u8)a[0];
        int found = group < GuestGroups && cpu < GuestCpus;
        save(a[1], extended ? 2 : 1, found ? 0 : 0xffff);
        if (!found)
            return error(87);
        return 1;
    }
    case ApiGetNumaNodeProcessorMask:
        if ((u8)a[0] || !a[1])
            return error(87);
        save(a[1], 8, guest_affinity());
        return 1;
    case ApiGetNumaNodeProcessorMaskEx:
    case ApiGetNumaNodeProcessorMask2:
        if ((u16)a[0])
            return error(87);
        if (id == ApiGetNumaNodeProcessorMask2) {
            if (!a[3])
                return error(87);
            save(a[3], 2, GuestGroups);
            if ((u16)a[2] < GuestGroups)
                return error(122);
        }
        if (!a[1])
            return error(87);
        topology_affinity(access_at(a[1], 16, W));
        return 1;
    default:
        fail("processor topology API", id);
    }
}
