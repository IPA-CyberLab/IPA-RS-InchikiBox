// Only the named, statically loaded application DLL can be looked up.
// Dynamic references pin this module in addition to the EXE's static one.
static unsigned pins;
static int loaded_name(u64 p) {
    if (!library.va || !p)
        return 0;
    for (unsigned i = 0; i < sizeof dll_name; i++) {
        unsigned c = load(p + 2 * i, 2);
        if (c >= 'A' && c <= 'Z')
            c += 32;
        if (!c)
            return !dll_name[i] ||
                   (i && i + 4 < sizeof dll_name && dll_name[i] == '.' && dll_name[i + 1] == 'd' &&
                    dll_name[i + 2] == 'l' && dll_name[i + 3] == 'l' && !dll_name[i + 4]);
        if (c != (unsigned char)dll_name[i])
            return 0;
    }
    return 0;
}
static u64 module_api(unsigned id, const u64 *a) {
    if (id == ApiGetModuleHandleW || id == ApiLoadLibraryW) {
        if (id == ApiGetModuleHandleW && !a[0])
            return exe.va;
        if (!loaded_name(a[0]))
            return error(126);
        if (id == ApiLoadLibraryW) {
            if (pins == 0xffff)
                return error(8);
            pins++;
        }
        return library.va;
    }
    if (!library.va || a[0] != library.va)
        return error(6);
    if (id == ApiFreeLibrary) {
        if (!pins)
            return error(6);
        pins--;
        return 1;
    }
    if (id == ApiGetProcAddress) {
        if (a[1] < 65536) {
            u64 target = by_ordinal(a[1]);
            return target ? target : error(127);
        }
        for (unsigned i = 0; i < exports; i++) {
            for (unsigned j = 0; j < sizeof symbols[i]; j++) {
                unsigned c = load(a[1] + j, 1);
                if (c != (unsigned char)symbols[i][j])
                    break;
                if (!c)
                    return functions[i];
            }
        }
        return error(127);
    }
    fail("unsupported module operation", id);
}
