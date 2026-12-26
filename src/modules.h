// Only already mapped images can be referenced. Dynamic pins are counted
// separately from the lifetime of each static dependency.
static unsigned loaded_name(u64 p) {
    if (!p)
        return LibraryLimit;
    char name[128];
    for (unsigned i = 0; i < sizeof name; i++) {
        unsigned c = load(p + 2 * i, 2);
        if (c > 127)
            break;
        name[i] = c;
        if (!c)
            return find_dll(name, 1);
    }
    return LibraryLimit;
}
static u64 module_api(unsigned id, const u64 *a) {
    if (id == ApiGetModuleHandleW || id == ApiLoadLibraryW) {
        if (id == ApiGetModuleHandleW && !a[0])
            return exe.va;
        unsigned index = loaded_name(a[0]);
        if (index == LibraryLimit)
            return error(126);
        if (id == ApiLoadLibraryW) {
            if (tables[index].pins == 0xffff)
                return error(8);
            tables[index].pins++;
        }
        return libraries[index].va;
    }
    unsigned index = 0;
    while (index < library_count && libraries[index].va != a[0])
        index++;
    if (index == library_count)
        return error(6);
    ExportTable *t = tables + index;
    if (id == ApiFreeLibrary) {
        if (!t->pins)
            return error(6);
        t->pins--;
        return 1;
    }
    if (id == ApiGetProcAddress) {
        Export *entry = 0;
        if (a[1] < 65536)
            entry = ordinal_export(t, a[1]);
        else {
            char name[128];
            for (unsigned i = 0; i < sizeof name; i++) {
                name[i] = load(a[1] + i, 1);
                if (!name[i]) {
                    entry = named_export(t, name);
                    break;
                }
            }
        }
        return entry && entry->address ? entry->address : error(127);
    }
    fail("unsupported module operation", id);
}
