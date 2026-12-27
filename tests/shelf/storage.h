// Only our prefixed leaf names participate. No path components, device
// names or variable-length encodings can be supplied through the edit box.
static int allowed(const W *s, int title) {
    if (!*s)
        return 0;
    for (; *s; s++) {
        W c = *s;
        if (c < 32 || (c >= 0xd800 && c < 0xe000) || c == 0xfffe || c == 0xffff)
            return 0;
        if (title &&
            !(('0' <= c && c <= '9') || ('A' <= c && c <= 'Z') || ('a' <= c && c <= 'z') ||
              c == '-' || c == '_' || (0x3041 <= c && c <= 0x30ff) || (0x4e00 <= c && c <= 0x9fff)))
            return 0;
    }
    return 1;
}
static void filename(W *out, int drawer, const W *s) {
    W *p = copy(out, drawer ? ARCHIVE : LIBRARY);
    p = copy(p, L"\\文-");
    p = copy(p, s);
    copy(p, L".txt");
}
static void ensure_folder(const W *path) {
    CHECK(CreateDirectoryW(path, 0) || GetLastError() == 183, 14);
}
static void initialize(void) {
    mutex = CreateMutexW(0, 0, L"Inchiki書庫保存");
    closing = CreateEventW(0, 1, 0, L"Inchiki書庫終了");
    CHECK(mutex && closing, 15);
    enter();
    ensure_folder(LIBRARY);
    ensure_folder(ARCHIVE);
    // Subscribe before the first enumeration, including the archive.
    changes = FindFirstChangeNotificationW(LIBRARY, 1, 1 | 2 | 8 | 16);
    CHECK(changes != BAD, 16);
    leave();
}
static void insert(const DirectoryEntry *e) {
    const W *file = e->name;
    if ((e->attributes & (16 | 1024)) || file[0] != L'文' || file[1] != '-')
        return;
    U n = length(file);
    if (n <= 6 || n > MaxTitle + 6 || compare(file + n - 4, L".txt"))
        return;
    W name[MaxTitle + 1];
    for (U i = 0; i < n - 6; i++)
        name[i] = file[2 + i];
    name[n - 6] = 0;
    if (!allowed(name, 1))
        return;
    if (count == Capacity) {
        full = 1;
        return;
    }
    U at = count++;
    while (at && compare(items[at - 1].name, name) > 0) {
        copy(items[at].name, items[at - 1].name);
        at--;
    }
    copy(items[at].name, name);
}
static int inventory(int drawer) {
    DirectoryEntry e;
    count = full = 0;
    H f = FindFirstFileW(drawer ? ARCHIVE L"\\*.txt" : LIBRARY L"\\*.txt", &e);
    if (f == BAD)
        return GetLastError() == 2;
    do {
        insert(&e);
    } while (FindNextFileW(f, &e));
    U error = GetLastError();
    CHECK(FindClose(f), 17);
    return error == 18;
}
static int read_content(H f, Document *doc) {
    FileInfo info;
    W bytes[MaxLine + 1];
    if (!GetFileInformationByHandle(f, &info) || info.high || info.size < 4 ||
        info.size > sizeof bytes || (info.size & 1) || (info.attributes & (16 | 1024)))
        return 0;
    U offset = 0;
    while (offset < info.size) {
        U n = 0;
        if (!ReadFile(f, (unsigned char *)bytes + offset, info.size - offset, &n, 0) || !n)
            return 0;
        offset += n;
    }
    if (bytes[0] != 0xfeff)
        return 0;
    U units = offset / 2 - 1;
    for (U i = 0; i < units; i++) {
        if (!bytes[1 + i])
            return 0;
        doc->text[i] = bytes[1 + i];
    }
    doc->text[units] = 0;
    doc->serial = info.volume;
    doc->high = info.index_high;
    doc->low = info.index_low;
    return allowed(doc->text, 0);
}
static int fetch(const W *name, Document *doc) {
    W path[32];
    filename(path, archived, name);
    H f = CreateFileW(path, 0x80000000u, 1, 0, 3, 128, 0);
    if (f == BAD)
        return 0;
    int ok = read_content(f, doc);
    close_handle(f);
    if (ok)
        copy(doc->title.name, name);
    return ok;
}
static int unchanged(void) {
    Document current;
    return fetch(opened.title.name, &current) && opened.serial == current.serial &&
           opened.high == current.high && opened.low == current.low &&
           !compare(opened.text, current.text);
}
static int space_for_one(int drawer) {
    return inventory(drawer) && !full && count < Capacity;
}
static int publish(const W *dest, const W *s, int replace) {
    W bytes[MaxLine + 2];
    bytes[0] = 0xfeff;
    U size = 2 * (U)(copy(bytes + 1, s) - bytes);
    H f = CreateFileW(TEMPORARY, 0x40000000u, 0, 0, 1, 128, 0);
    if (f == BAD)
        return 0;
    U n = 0;
    int ok = WriteFile(f, bytes, size, &n, 0) && n == size && FlushFileBuffers(f);
    close_handle(f);
    if (ok && MoveFileExW(TEMPORARY, dest, replace ? 1 : 0))
        return 1;
    CHECK(DeleteFileW(TEMPORARY), 18);
    return 0;
}
