// The launcher assigns the main executable and library files to a specific
// process. No directory is searched. Only input bytes and names, never PE
// structures, are inspected before cloning and installing seccomp.
typedef struct {
    Blob image, dlls[LibraryLimit];
    long paths[LibraryLimit];
    unsigned count;
} ImageSet;
static ImageSet programs[Clients];

static void approve_library(unsigned slot, long path) {
    ImageSet *set = programs + slot;
    if (set->count >= LibraryLimit)
        fail("too many DLLs for process", slot);
    set->paths[set->count++] = path;
}
static void snapshot_program(unsigned slot, long path) {
    ImageSet *set = programs + slot;
    set_image_path(&image_paths[slot], slot, (const char *)path);
    read_blob(&set->image, 1, path);
    for (unsigned i = 0; i < set->count; i++) {
        set_image_path(&library_paths[slot][i], slot, (const char *)set->paths[i]);
        read_blob(&set->dlls[i], 1, set->paths[i]);
    }
}
// Each input came from its own anonymous mapping of file size + 1.
// munmap rounds up to the host page boundary, including on 64-KiB hosts.
static long release_input(Blob *file) {
    long rc = call(UnmapHost, file->data, file->used + 1, 0);
    if (!rc)
        *file = (Blob){0};
    return -rc;
}
static long release_program(unsigned slot, int keep_reference) {
    ImageSet *set = programs + slot;
    long error = keep_reference ? 0 : release_input(&set->image);
    for (unsigned i = 0; !error && i < set->count; i++)
        error = release_input(&set->dlls[i]);
    if (!error) {
        set->count = 0;
        if (!keep_reference)
            approved[slot].reference = 0;
    }
    return error;
}
static void prepare_broker_images(void) {
    // Retain only the reference bytes needed to pin an installed image.
    for (unsigned i = 0; i < clients; i++) {
        long error = release_program(i, approved[i].reference != 0);
        if (error)
            fail("broker input unmap", error);
    }
}
