// The launcher assigns the main executable and library files to a specific
// process. No directory is searched. Only input bytes and names, never PE
// structures, are inspected before cloning and installing seccomp.
typedef struct {
    Blob image, dlls[LibraryLimit];
    long paths[LibraryLimit];
    const char *directory;
    unsigned count;
} ImageSet;
static ImageSet programs[Clients];
static int large_exe;
static void request_code_page(unsigned page, u8 *dest) {
    u32 previous = last_error;
    u32 bias = main_window.raw - WindowBase;
    Message m = {.op = ReadCodePage, .a = bias, .b = page, .n = Page};
    if (rpc(&m) != 1 || m.error || m.n != Page || m.a != bias || m.b != page)
        fail("code page rejected", page);
    memcpy(dest, m.data, Page);
    last_error = previous;
}

static void approve_library(unsigned slot, long path) {
    ImageSet *set = programs + slot;
    if (set->count >= LibraryLimit)
        fail("too many DLLs for process", slot);
    set->paths[set->count++] = path;
}
static void snapshot_program(unsigned slot, long path) {
    ImageSet *set = programs + slot;
    set_image_path(&image_paths[slot], slot, (const char *)path);
    // Only the launcher can opt into larger main images. Drivers and
    // approved libraries retain their original snapshot bounds.
    unsigned limit = large_exe && !(device_mode && slot) ? LargeExeLimit : ImageLimit;
    if (service_cache.bytes && job_worker(slot)) {
        // This operand is the approved guest leaf, never a host path.
        for (const char *p = (const char *)path; *p; ++p)
            if (*p == '/')
                fail("pinned service requires guest filename", slot);
        set->image.used = service_cache.bytes;
    } else if (!paged_exe)
        read_blob(&set->image, 1, path, limit);
    for (unsigned i = 0; i < set->count; i++) {
        set_image_path(&library_paths[slot][i], slot, (const char *)set->paths[i]);
        read_blob(&set->dlls[i], 1, set->paths[i], ImageLimit);
    }
}
static void approve_volume_file(Approval *file, const Blob *blob, GuestImage *image,
                                const Name *folder, unsigned limit) {
    unsigned prefix = units(folder);
    unsigned leaf = image->length - image->name;
    // This is a single volume filename, including possible interior spaces.
    // Use the same component and device-name checks as CreateFileW.
    u16 *base = image->path + image->name;
    if (!blob->used || blob->used > limit || leaf >= NameUnits || !disk_component(base, leaf, 0))
        fail("unsupported installed PE length or name", blob->used);
    if (prefix) {
        if (prefix + 1 + leaf >= NameUnits || image->length + prefix + 1 >= ImageUnits)
            fail("installed image path too long", prefix + 1 + leaf);
        // Make GetModuleFileNameW, command line, PEB and the broker's pin
        // agree on one guest path. Never copy a host directory into it.
        memmove(base + prefix + 1, base, 2 * (leaf + 1));
        memcpy(base, folder->ch, 2 * prefix);
        base[prefix] = '\\';
        image->name += prefix + 1;
        image->length += prefix + 1;
    }
    unsigned length = prefix ? prefix + 1 + leaf : leaf;
    if (!disk_name(&file->name, (const u8 *)base, 2 * length, 0))
        fail("invalid installed image path", leaf);
    file->reference = blob->data;
    file->bytes = blob->used;
}
static void select_volume_program(unsigned slot) {
    ImageSet *set = programs + slot;
    Name folder = {0};
    if (set->directory) {
        // Only relative guest directories. Validate every component just
        // like a disk request, including reserved names and empty segments.
        const char *s = set->directory;
        u8 raw[2 * NameUnits];
        unsigned n = 0, left = 0;
        while (s[left])
            left++;
        while (left) {
            unsigned used;
            u32 cp = decode_utf8((const u8 *)s, left, &used);
            if (cp > 0xffff || !cp || n >= NameUnits - 1)
                fail("invalid installed image directory", slot);
            encode(raw + 2 * n++, 2, cp);
            s += used;
            left -= used;
        }
        if (!disk_name(&folder, raw, 2 * n, 0))
            fail("invalid installed image directory", slot);
    }
    unsigned limit = VolumeBytes;
    if (archive_capacity && ((boot_from_volume && slot == 1) || job_worker(slot)))
        limit = LargeExeLimit;
    approve_volume_file(&approved[slot], &set->image, &image_paths[slot], &folder, limit);
    approved_library_count[slot] = set->count;
    for (unsigned i = 0; i < set->count; ++i)
        approve_volume_file(&approved_libraries[slot][i], &set->dlls[i], &library_paths[slot][i],
                            &folder, VolumeBytes);
}
static void receive_volume_image(Blob *blob, unsigned index) {
    // The operator copy is only a reference. In this private worker reuse
    // its storage for the complete file received from the session broker.
    unsigned pos = 0;
    if (receiver && receiver_size == ArchiveChunk) {
        if (index || blob->used != service_cache.bytes || !start_installed)
            fail("unexpected service image frame", index);
        while (pos < blob->used) {
            Message m = {.op = ReadImageFrame, .b = pos};
            if (rpc(&m) != blob->used || m.error || m.a || m.b != pos || m.n || !m.c ||
                m.c > receiver_size || m.c > blob->used - pos)
                fail("installed PE unavailable or not approved", m.error);
            __atomic_thread_fence(__ATOMIC_ACQUIRE);
            memcpy(blob->data + pos, receiver, m.c);
            pos += m.c;
        }
        return;
    }
    do {
        unsigned offer = image_offer(blob->used, pos);
        Message m = {.op = ReadImage, .a = index, .b = pos, .n = offer};
        if (!offer || !rpc(&m) || !m.n || m.n > offer || m.a != index || m.b != pos)
            fail("installed PE unavailable or not approved", m.error);
        memcpy(blob->data + pos, transfer_bytes, m.n);
        pos += m.n;
    } while (pos < blob->used);
}
// Each input came from a separate, length-bounded anonymous mapping.
// munmap rounds up to the host page boundary, including on 64-KiB hosts.
static long release_input(Blob *file) {
    long rc = call(UnmapHost, file->data, input_room(file->used), 0);
    if (!rc)
        *file = (Blob){0};
    return -rc;
}
static long release_program(unsigned slot) {
    ImageSet *set = programs + slot;
    if (service_cache.bytes && slot == 2 && !set->image.data && !set->count &&
        set->image.used == service_cache.bytes)
        return 0;
    if (program_worker(slot) && !set->image.data && !set->count)
        return 0;
    long error = release_input(&set->image);
    for (unsigned i = 0; !error && i < set->count; i++)
        error = release_input(&set->dlls[i]);
    if (!error) {
        set->count = 0;
        approved[slot].reference = 0;
        approved_library_count[slot] = 0;
        memset(approved_libraries[slot], 0, sizeof approved_libraries[slot]);
    }
    return error;
}
static void trim_reference(const Blob *file) {
    u64 keep = reference_room(file->used);
    u64 mapped = input_room(file->used);
    if (keep < mapped) {
        long status = call(UnmapHost, (long)(file->data + keep), mapped - keep, 0);
        if (status)
            fail("broker reference padding", -status);
    }
}
static void prepare_broker_images(void) {
    release_pages(__start_ib_guest, __stop_ib_guest);
    if (paged_exe)
        return;
    // Retain only the reference bytes needed to pin an installed image.
    for (unsigned i = 0; i < clients; i++) {
        if (approved[i].reference) {
            trim_reference(&programs[i].image);
            for (unsigned j = 0; j < programs[i].count; ++j)
                trim_reference(&programs[i].dlls[j]);
            continue;
        }
        long error = release_program(i);
        if (error)
            fail("broker input unmap", error);
    }
    if (service_cache.bytes) {
        if (!start_installed || !split_network || approved[2].reference ||
            approved[2].bytes != service_cache.bytes || service_cache.bytes <= FullExeLimit ||
            service_cache.bytes > LargeExeLimit)
            fail("invalid service cache", service_cache.bytes);
        // Shared anonymous, non-executable. No worker will be cloned
        // after this point except the restricted storage and verification helpers.
        long addr = sys(Map, 0, service_cache.bytes, 3, 0x21, -1);
        if (addr <= 0)
            fail("service verification mapping", -addr);
        service_cache.data = (u8 *)addr;
        long page = sys(Map, 0, ArchiveBurst * ArchiveRow, 3, 0x21, -1);
        if (page <= 0)
            fail("archive verification mapping", -page);
        service_cache.window = (u8 *)page;
        approved[2].reference = service_cache.data;
    }
}
