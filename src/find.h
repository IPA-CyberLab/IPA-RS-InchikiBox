// Results are private to this process and do not outlive FindClose. Handle
// values increase even when a slot is reused, so stale enumerators fail.
enum { SearchLimit = 8 };
typedef struct {
    u64 handle;
    unsigned offset, size;
    u8 entries[FileBytes];
} SearchCursor;
static SearchCursor *searches;
static u64 next_search = 0xb0000;
static int next_match(SearchCursor *s, u64 out, int wide) {
    if (s->offset == s->size)
        return error(18);
    unsigned left = s->size - s->offset;
    const u8 *row = s->entries + s->offset;
    if (left < DirectoryRow)
        fail("short directory record", left);
    unsigned len = decode(row + DiskStatBytes, 2);
    if (!len || (len & 1) || len >= 2 * NameUnits || len > left - DirectoryRow)
        fail("directory entry length", len);
    unsigned bytes = wide ? 592 : 320;
    u8 *dest = access_at(out, bytes, W);
    memset(dest, 0, bytes);
    memcpy(dest, row, DiskStatBytes);
    if (wide)
        memcpy(dest + 44, row + DirectoryRow, len);
    else
        ansi_bytes(row + DirectoryRow, len, dest + 44);
    s->offset += DirectoryRow + len;
    return 1;
}
static u64 open_search(unsigned id, const u64 *a) {
    int ex = id == ApiFindFirstFileExW || id == ApiFindFirstFileExA;
    int wide = id == ApiFindFirstFileW || id == ApiFindFirstFileExW;
    u64 output = a[ex ? 2 : 1];
    if (!output || (ex && ((u32)a[1] > 1 || (u32)a[3] || a[4] || ((u32)a[5] & ~2u)))) {
        error(87);
        return ~0ul;
    }
    ResolvedPath path;
    if (!resolve_path(a[0], wide, 1, &path))
        return ~0ul;
    if (path.trailing || !path.relative.ch[0]) {
        error(2);
        return ~0ul;
    }
    access_at(output, wide ? 592 : 320, W);
    unsigned i = 0;
    while (i < SearchLimit && searches[i].handle)
        i++;
    if (i == SearchLimit) {
        error(4);
        return ~0ul;
    }
    Message m = {.op = ScanFolder};
    put_path(&m, &path.relative);
    if (!rpc(&m))
        return ~0ul;
    SearchCursor *s = searches + i;
    memcpy(s->entries, m.data, m.n);
    s->size = m.n;
    s->offset = 0;
    if (!next_match(s, output, wide))
        return ~0ul;
    s->handle = next_search;
    next_search += 4;
    return s->handle;
}
// These are waitable directory handles. Search enumerators have a
// separate, process-local namespace and cannot enter a wait set.
static u64 open_change(const u64 *a, int wide) {
    u32 previous = last_error;
    u32 filter = a[2];
    if (filter & ~WatchMask)
        return error(87), ~0ul;
    ResolvedPath path;
    if (!resolve_path(a[0], wide, 0, &path))
        return ~0ul;
    Message open = {.op = OpenDisk,
                    .a = 1 | ReadMetadata | CanWait,
                    .b = 7,
                    .c = 3 | OverlappedOpen | AcceptDirectory | RequireDirectory};
    put_path(&open, &path.relative);
    u64 handle = rpc(&open);
    if (handle == ~0ul)
        return handle;
    Message begin = {
        .op = ArmChange, .value = handle, .a = filter | ((u32)a[1] ? WatchSubtree : 0)};
    if (!rpc(&begin)) {
        u32 saved = last_error;
        Message close = {.op = CloseObject, .value = handle};
        if (!rpc(&close))
            fail("change notification rollback", handle);
        last_error = saved;
        return ~0ul;
    }
    // Opening the directory is internal. The last-error value from
    // before FindFirstChangeNotification survives a successful call.
    last_error = previous;
    return handle;
}
static u64 find_api(unsigned id, const u64 *a) {
    if (id == ApiFindFirstChangeNotificationW || id == ApiFindFirstChangeNotificationA)
        return open_change(a, id == ApiFindFirstChangeNotificationW);
    if (id == ApiFindNextChangeNotification || id == ApiFindCloseChangeNotification) {
        Message request = {.op = id == ApiFindNextChangeNotification ? RepeatChange : CloseObject,
                           .value = a[0]};
        return rpc(&request);
    }
    if (id == ApiFindFirstFileW || id == ApiFindFirstFileA || id == ApiFindFirstFileExW ||
        id == ApiFindFirstFileExA)
        return open_search(id, a);
    if (id == ApiFindClose || id == ApiFindNextFileW || id == ApiFindNextFileA) {
        for (unsigned i = 0; i < SearchLimit; i++) {
            SearchCursor *s = searches + i;
            if (a[0] && s->handle == a[0]) {
                if (id == ApiFindClose) {
                    s->handle = 0;
                    return 1;
                }
                if (!a[1])
                    return error(87);
                return next_match(s, a[1], id == ApiFindNextFileW);
            }
        }
        return error(6);
    }
    if (id == ApiGetFileAttributesExW || id == ApiGetFileAttributesExA) {
        if ((u32)a[1] || !a[2])
            return error(87);
        Message m = {.op = ReadAttributes};
        if (!file_argument(&m, a[0], id == ApiGetFileAttributesExW) || !rpc(&m))
            return 0;
        if (m.n != DiskStatBytes)
            fail("disk attributes length", m.n);
        memcpy(access_at(a[2], m.n, W), m.data, m.n);
        return 1;
    }
    if (id != ApiGetFileTime && id != ApiSetFileTime)
        fail("unsupported file information operation", id);
    int get = id == ApiGetFileTime;
    Message m = {.op = get ? ReadTimes : SetTimes, .value = a[0], .n = 24};
    for (unsigned i = 0; i < 3; i++) {
        if (!a[i + 1])
            continue;
        if (get)
            access_at(a[i + 1], 8, W);
        else
            encode(m.data + 8 * i, 8, load(a[i + 1], 8));
    }
    if (!rpc(&m))
        return 0;
    if (get) {
        if (m.n != 24)
            fail("file times length", m.n);
        for (unsigned i = 0; i < 3; i++)
            if (a[i + 1])
                save(a[i + 1], 8, decode(m.data + 8 * i, 8));
    }
    return 1;
}
