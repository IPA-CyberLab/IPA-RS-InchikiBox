// Only numbered notes in our working directory participate. A second
// writer must reload if the current file no longer matches its last read.
static W filename[] = L"メモ00.txt";
static W saved[2 * MaxChars + 2], incoming[2 * MaxChars + 2];
static U saved_size, opened, entries[99], files, page;
static const W *name(U id) {
    filename[2] = '0' + id / 10;
    filename[3] = '0' + id % 10;
    return filename;
}
static void scan(void) {
    Entry item;
    H search = FindFirstFileW(L"*.txt", &item);
    files = 0;
    if (search != (H)-1) {
        do {
            if ((item.attributes & 16) || item.name[0] != L'メ' || item.name[1] != L'モ' ||
                item.name[2] < '0' || item.name[2] > '9' || item.name[3] < '0' ||
                item.name[3] > '9')
                continue;
            U id = (item.name[2] - '0') * 10 + item.name[3] - '0';
            const W *want = name(id);
            U i = 0;
            while (i < 9 && item.name[i] == want[i])
                i++;
            if (!id || i != 9 || files == 99)
                continue;
            U at = files++;
            while (at && entries[at - 1] > id) {
                entries[at] = entries[at - 1];
                at--;
            }
            entries[at] = id;
        } while (FindNextFileW(search, &item));
        if (GetLastError() != 18)
            status = L"一覧を取得できません";
        CHECK(FindClose(search), 31);
    } else if (GetLastError() != 2)
        status = L"一覧を取得できません";
    if (page >= files)
        page = files ? ((files - 1) / Page) * Page : 0;
}
static int read_book(H file, U *units) {
    Word size;
    U n;
    if (!GetFileSizeEx(file, &size) || size < 2 || size > sizeof incoming || (size & 1) ||
        !ReadFile(file, incoming, (U)size, &n, 0) || n != size || incoming[0] != 0xfeff)
        return 0;
    *units = n / 2;
    return 1;
}
static void track(U id, const W *source, U n) {
    opened = id;
    saved_size = n;
    for (U i = 0; i < n; i++)
        saved[i] = source[i];
    can_undo = modified = 0;
}
static void load(U id) {
    H file = CreateFileW(name(id), 0x80000000, 1, 0, 3, 128, 0);
    status = L"開けません";
    if (file == (H)-1)
        return;
    U units;
    if (read_book(file, &units)) {
        U n = decode(incoming + 1, units - 1);
        if (n <= MaxChars) {
            track(id, incoming, units);
            for (U i = 0; i < n; i++)
                book.text[i] = normalized[i];
            book.count = book.point = book.anchor = n;
            status = L"読み込みました";
        }
    }
    CHECK(CloseHandle(file), 32);
}
static int same_version(H file) {
    U n;
    if (!read_book(file, &n) || n != saved_size)
        return 0;
    for (U i = 0; i < n; i++)
        if (incoming[i] != saved[i])
            return 0;
    return 1;
}
static void save(void) {
    U id = opened;
    H file;
    status = L"保存できません";
    if (id) {
        file = CreateFileW(name(id), 0xc0000000, 0, 0, 3, 128, 0);
        if (file == (H)-1)
            return;
        if (!same_version(file)) {
            CHECK(CloseHandle(file), 33);
            status = L"競合　再読込が必要です";
            return;
        }
        CHECK(SetFilePointerEx(file, 0, 0, 0), 34);
    } else {
        for (id = 1; id <= 99; id++) {
            file = CreateFileW(name(id), 0x40000000, 0, 0, 1, 128, 0);
            if (file != (H)-1)
                break;
            if (GetLastError() != 80)
                return;
        }
        if (id > 99)
            return;
    }
    U n = encode(0, book.count, 1), wrote;
    int ok = WriteFile(file, transfer, 2 * n, &wrote, 0) && wrote == 2 * n && SetEndOfFile(file);
    CHECK(CloseHandle(file), 35);
    if (!ok)
        return;
    track(id, transfer, n);
    status = L"保存しました";
    scan();
    for (U i = 0; i < files; i++)
        if (entries[i] == id)
            page = (i / Page) * Page;
    H other = FindWindowW(OTHER, 0);
    if (other)
        PostMessageW(other, Refresh, 0, 0);
}
