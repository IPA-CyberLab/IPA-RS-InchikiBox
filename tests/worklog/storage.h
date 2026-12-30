// UTF-16LE TSV with a BOM. Only replace a previous snapshot after the
// whole file has been written and flushed. Never merge it into the log.
static const W heading[] = L"\xfeff番号\t種類\t内容\r\n";
static const W path[] = L"作業記録.tsv", temp[] = L"作業記録.tmp";
enum { Title = sizeof heading / 2 - 1, MaxUnits = Title + Rows * (10 + 1 + 2 + 1 + Limit + 2) };
static W data[MaxUnits + 1];
static int save(void) {
    W *p = data;
    for (U i = 0; i < Title; ++i)
        *p++ = heading[i];
    for (U i = 0; i < current->n; ++i) {
        const Note *note = current->rows + i;
        p += decimal(p, note->serial);
        *p++ = '\t';
        *p++ = levels[note->level][0];
        *p++ = levels[note->level][1];
        *p++ = '\t';
        for (U j = 0; note->text[j]; j++)
            *p++ = note->text[j];
        *p++ = '\r';
        *p++ = '\n';
    }
    H file = CreateFileW(temp, 0x40000000, 0, 0, 2, 0x80, 0);
    if (file == (H) ~(Word)0)
        return 0;
    U size = (p - data) * 2, wrote;
    int ok = WriteFile(file, data, size, &wrote, 0) && wrote == size && FlushFileBuffers(file);
    return CloseHandle(file) && ok && MoveFileExW(temp, path, 1);
}
static int restore(void) {
    H file = CreateFileW(path, 0x80000000, 1, 0, 3, 0x80, 0);
    if (file == (H) ~(Word)0)
        return 0;
    Word size;
    U got;
    int ok = GetFileSizeEx(file, &size) && !(size & 1) && size > Title * 2 &&
             size <= MaxUnits * 2 && ReadFile(file, data, (U)size, &got, 0) && got == size;
    if (!CloseHandle(file) || !ok)
        return 0;
    W *p = data, *end = p + got / 2;
    for (U i = 0; i < Title; ++i)
        if (*p++ != heading[i])
            return 0;
    pending->n = 0;
    U prev = 0;
    while (p < end) {
        if (pending->n >= Rows || *p == '0')
            return 0;
        Note *note = pending->rows + pending->n++;
        Word serial = 0;
        while (p < end && *p >= '0' && *p <= '9') {
            serial = serial * 10 + (*p++ - '0');
            if (serial > 0xffffffffu)
                return 0;
        }
        if (serial <= prev || end - p < 7 || p[0] != '\t' || p[3] != '\t')
            return 0;
        prev = note->serial = serial;
        U kind = 0;
        while (kind < 3 && (levels[kind][0] != p[1] || levels[kind][1] != p[2]))
            kind++;
        if (kind == 3)
            return 0;
        note->level = kind;
        p += 4;
        U n = 0;
        while (p + n < end && p[n] != '\r')
            n++;
        if (end - p < n + 2 || p[n + 1] != '\n' || !readable(p, n))
            return 0;
        for (U j = 0; j < n; j++)
            note->text[j] = p[j];
        note->text[n] = 0;
        p += n + 2;
    }
    replace(&saved);
    return 1;
}
static int copy_line(void) {
    if (!visible || !OpenClipboard(window))
        return 0;
    const W *p = row(selection)->text;
    U n = length(p);
    H g = GlobalAlloc(2, 2 * (n + 1));
    W *q = g ? GlobalLock(g) : 0;
    int ok = 0;
    if (q) {
        for (U i = 0; i <= n; ++i)
            q[i] = p[i];
        GlobalUnlock(g);
        ok = EmptyClipboard() && SetClipboardData(13, g);
    }
    if (!ok && g)
        GlobalFree(g);
    return CloseClipboard() && ok;
}
