// Process-local search policy. A separate worker owns each guest process.
// A search only asks the session broker about synthetic volume entries.
// It cannot extend the list of executable images admitted at launch.
enum { SafeSearch = 1, PermanentSearch = 0x8000, NormalSearch = 0x10000 };
static u32 search_mode;
static int select_search_mode(u32 flags) {
    if (flags != SafeSearch && flags != (SafeSearch | PermanentSearch) && flags != NormalSearch)
        return error(87);
    if (search_mode & PermanentSearch)
        return error(5);
    search_mode = flags;
    return 1;
}
static int need_search_cwd(u64 address, int wide) {
    static const u16 key[] = u"NoDefaultCurrentDirectoryInExePath";
    u16 text[260];
    unsigned bytes;
    if (!guest_text(&address, wide, (u8 *)text, sizeof text, &bytes))
        return 0;
    for (unsigned i = 0; i < bytes / 2; i++)
        if (text[i] == '\\')
            return 1;
    Variable hit;
    return !env_find((const u8 *)key, sizeof key - 2, &hit);
}
typedef struct {
    u16 name[260];
    unsigned length;
    ResolvedPath found;
} SearchName;
static int search_separator(u16 c) {
    return c == '\\' || c == '/';
}
static int search_directory(SearchName *file, const u16 *base, unsigned length) {
    u16 path[260];
    unsigned slash = length && !search_separator(base[length - 1]);
    if (length + slash + file->length > 260)
        return error(206);
    if (length)
        memcpy(path, base, 2 * length);
    if (slash)
        path[length++] = '\\';
    memcpy(path + length, file->name, 2 * file->length);
    if (!resolve_counted((const u8 *)path, 2 * (length + file->length), 0, &file->found))
        return 0;
    Message m = {.op = AttributesDisk};
    put_path(&m, &file->found.relative);
    u32 attributes = rpc(&m);
    if (attributes == 0xffffffffu)
        return 0;
    if (file->found.trailing && !(attributes & 16))
        return error(3);
    return 1;
}
static int search_directories(SearchName *file, const u16 *list, unsigned count) {
    unsigned start = 0;
    for (unsigned i = 0; i <= count; ++i) {
        if (i != count && list[i] != ';')
            continue;
        if (start != i && search_directory(file, list + start, i - start))
            return 1;
        start = i + 1;
    }
    return 0;
}
static int search_default(SearchName *file) {
    const GuestImage *image = image_paths + process_slot();
    int safe = search_mode & SafeSearch;
    if (search_directory(file, image->path, image->name) || (!safe && search_directory(file, 0, 0)))
        return 1;
    Variable path;
    if (env_find((const u8 *)u"Path", 8, &path)) {
        u16 list[EnvBytes / 2];
        unsigned size = path.next - path.separator - 4;
        memcpy(list, var_page + path.separator + 2, size);
        if (search_directories(file, list, size / 2))
            return 1;
    }
    return safe && search_directory(file, 0, 0);
}
static u32 search_path(const u64 *a, int wide) {
    SearchName file;
    u32 saved = last_error;
    u64 source = a[1];
    unsigned bytes;
    if (!guest_text(&source, wide, (u8 *)file.name, sizeof file.name, &bytes))
        return 0;
    if (!bytes)
        return error(2);
    file.length = bytes / 2;
    unsigned end = file.length;
    while (end && !search_separator(file.name[end - 1]) && file.name[end - 1] != '.')
        --end;
    if (a[2] && (!end || file.name[end - 1] != '.')) {
        u64 extension = a[2];
        unsigned extra;
        if (!guest_text(&extension, wide, (u8 *)file.name + bytes, sizeof file.name - bytes,
                        &extra))
            return 0;
        if (extra && file.name[file.length] != '.')
            return error(87);
        file.length += extra / 2;
    }
    // A drive, rooted name or explicit .\ or ..\ is not a bare search name.
    unsigned dots = 0;
    while (dots < file.length && file.name[dots] == '.')
        ++dots;
    if ((file.length >= 2 && file.name[1] == ':') ||
        (dots <= 2 && dots < file.length && search_separator(file.name[dots]))) {
        if (!search_directory(&file, 0, 0))
            return 0;
    } else if (a[0]) {
        u16 list[EnvBytes / 2];
        u64 path = a[0];
        if (!guest_text(&path, wide, (u8 *)list, sizeof list, &bytes))
            return 0;
        if (!search_directories(&file, list, bytes / 2))
            return error(2);
    } else if (!search_default(&file))
        return error(2);
    last_error = saved;
    // SearchPath sizes the final matched name, after normalizing components.
    file.found.required = 0;
    return path_output(file.found, wide, a[3], a[4], a[5]);
}
static u64 search_or_location(unsigned id, const u64 *a) {
    if (id == ApiSetSearchPathMode)
        return select_search_mode(a[0]);
    if (id == ApiNeedCurrentDirectoryForExePathA || id == ApiNeedCurrentDirectoryForExePathW)
        return need_search_cwd(a[0], id == ApiNeedCurrentDirectoryForExePathW);
    if (id == ApiSearchPathW || id == ApiSearchPathA)
        return search_path(a, id == ApiSearchPathW);
    return location_api(id, a);
}
