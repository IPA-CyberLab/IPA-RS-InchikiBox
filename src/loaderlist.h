// Current process only. Never follow a LIST_ENTRY or a path supplied by the
// guest when enumerating modules, loading a library or resolving a symbol.
enum {
    LoadedLimit = SystemLimit + LibraryLimit,
    EntryStride = 768,
    EntryBase = 256,
    EntryName = 192,
    MemoryList = 32,
    MemoryLinks = 16
};
_Static_assert(EntryBase + LoadedLimit * EntryStride <= LoaderSpan, "loader data bounds");
_Static_assert(EntryName + 2 * ImageUnits <= EntryStride, "loader path bounds");
static unsigned loaded[LoadedLimit], loaded_count;
static void write_loader_list(void) {
    unsigned last = MemoryList;
    for (unsigned i = 0; i < loaded_count; i++) {
        unsigned index = loaded[i], entry = EntryBase + index * EntryStride;
        unsigned link = entry + MemoryLinks;
        encode(loader_bytes + last, 8, LOADER_DATA + link);
        encode(loader_bytes + link + 8, 8, LOADER_DATA + last);
        last = link;
        GuestImage scratch;
        const GuestImage *path = module_path(index, &scratch);
        unsigned bytes = 2 * path->length;
        u8 *e = loader_bytes + entry;
        encode(e + 48, 8, module_image(index)->va);
        encode(e + 72, 2, bytes);
        encode(e + 74, 2, bytes + 2);
        encode(e + 80, 8, LOADER_DATA + entry + EntryName);
        memcpy(e + EntryName, path->path, bytes);
        encode(e + EntryName + bytes, 2, 0);
    }
    encode(loader_bytes + last, 8, LOADER_DATA + MemoryList);
    encode(loader_bytes + MemoryList + 8, 8, LOADER_DATA + last);
    render_loader = 0;
}
static void add_loaded(unsigned index) {
    if (loaded_count == LoadedLimit || index >= LoadedLimit)
        fail("module list limit", index);
    loaded[loaded_count++] = index;
    render_loader = write_loader_list;
}
static void remove_loaded(unsigned index) {
    for (unsigned i = 0; i < loaded_count; i++)
        if (loaded[i] == index) {
            loaded_count--;
            for (; i < loaded_count; i++)
                loaded[i] = loaded[i + 1];
            render_loader = write_loader_list;
            return;
        }
    fail("unlisted module", index);
}
static void init_loader_list(u8 *storage) {
    loader_bytes = storage;
    save(PEB + 24, 8, LOADER_DATA);
    add_loaded(0);
    add_loaded(Ntdll);
    for (unsigned i = 1; i < SystemLimit; i++)
        if (i != Ntdll && systems[i].va)
            add_loaded(i);
    for (unsigned i = 0; i < discovered; i++)
        add_loaded(SystemLimit + load_order[i]);
}
static u64 inspect_module(unsigned id, const u64 *a) {
    if (a[0] != ~0ul) {
        // A NULL module selects the pre-approved child's executable.
        // The parent cannot read or enumerate the child's address space.
        if (!a[1] && (id == ApiK32GetModuleFileNameExW || id == ApiK32GetModuleFileNameExA)) {
            const GuestImage *image = process_image_path(a[0], 0);
            return image ? copy_image_name(image, a + 1, id == ApiK32GetModuleFileNameExW, 0) : 0;
        }
        return error(6);
    }
    if (id == ApiK32EnumProcessModules || id == ApiK32EnumProcessModulesEx) {
        u32 flags = id == ApiK32EnumProcessModulesEx ? a[4] : 0;
        if (flags > 3 || !a[3] || (!a[1] && (u32)a[2]))
            return error(87);
        // Every supported PE is 64-bit; LIST_MODULES_32BIT selects none.
        unsigned count = flags == 1 ? 0 : loaded_count;
        unsigned slots = (u32)a[2] / 8;
        if (slots > count)
            slots = count;
        if (slots) {
            u8 *out = access_at(a[1], slots * 8, W);
            for (unsigned i = 0; i < slots; i++)
                encode(out + 8 * i, 8, module_image(loaded[i])->va);
        }
        save(a[3], 4, count * 8);
        return 1;
    }
    if (id == ApiK32GetModuleInformation) {
        int index = a[1] ? by_module_address(a[1], 1) : 0;
        if (index < 0)
            return error(126);
        if (!a[2] || (u32)a[3] < 24)
            return error(122);
        Module *m = module_image(index);
        u8 *out = access_at(a[2], 24, W);
        encode(out, 8, m->va);
        encode(out + 8, 4, m->extent);
        encode(out + 16, 8, m->entry);
        return 1;
    }
    int wide = id == ApiK32GetModuleBaseNameW || id == ApiK32GetModuleFileNameExW;
    int basename = id == ApiK32GetModuleBaseNameW || id == ApiK32GetModuleBaseNameA;
    if (!wide && !basename && id != ApiK32GetModuleFileNameExA)
        fail("unsupported module query", id);
    return module_filename(a + 1, wide, basename);
}
