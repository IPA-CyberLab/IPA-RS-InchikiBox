// One insertion string per ReportEvent. The viewer derives every row
// (including its type and record number) from the Windows log.
static void publish(void) {
    Note note;
    int n = GetWindowTextW(edit, note.text, Limit + 1);
    if (!readable(note.text, n)) {
        announce(L"本文を入力してください");
        return;
    }
    const W *p = note.text;
    W type = 4 >> level;
    if (!ReportEventW(events, type, 0, FirstID + type, 0, 1, 0, &p, 0)) {
        announce(L"記録できませんでした");
        return;
    }
    // A notification can arrive during a paint instead of a pending wait.
    // Retain one wakeup through that window, regardless of the burst size.
    CHECK(SetEvent(wake[1]), 32);
    for (int i = 0; i <= n; i++)
        last.text[i] = note.text[i];
    last.level = level;
    sent++;
    CHECK(SetWindowTextW(edit, L""), 33);
    SetFocus(edit);
    announce(L"履歴に追加しました");
}
static void accept(const Record *r, U bytes) {
    const unsigned char *base = (const unsigned char *)r;
    if (r->count != 1 || r->texts < sizeof *r + sizeof source || r->texts > bytes - 6 ||
        (r->texts & 1) || (r->type != 1 && r->type != 2 && r->type != 4) ||
        r->id != FirstID + r->type)
        return;
    const W *name = (const W *)(r + 1);
    for (U i = 0; i < sizeof source / 2; i++)
        if (name[i] != source[i])
            return;
    const W *p = (const W *)(base + r->texts);
    U cap = (bytes - 4 - r->texts) / 2, n = 0;
    while (n < cap && p[n])
        n++;
    if (n == cap || !readable(p, n))
        return;
    Note *note = pending->rows + pending->n++;
    note->serial = r->number;
    note->level = r->type == 4 ? 0 : r->type == 2 ? 1 : 2;
    for (U i = 0; i <= n; ++i)
        note->text[i] = p[i];
    return;
}
static int read_log(void) {
    static union {
        Record head;
        unsigned char bytes[Rows * 4096];
    } data;
    U count, start, got, need;
    if (!GetNumberOfEventLogRecords(events, &count) || !GetOldestEventLogRecord(events, &start))
        return 0;
    pending->n = 0;
    if (count) {
        // Seek from a fresh lower bound on every wakeup, even after wrap.
        if (count > Rows)
            start += count - Rows;
        if (!ReadEventLogW(events, 6, start, &data, sizeof data, &got, &need) || got > sizeof data)
            return 0;
        for (U at = 0; at < got && pending->n < Rows;) {
            const Record *r = (const Record *)(data.bytes + at);
            if (got - at < sizeof *r + 4 || r->length < sizeof *r + 4 || r->length > got - at ||
                (r->length & 3))
                return 0;
            accept(r, r->length);
            at += r->length;
        }
    }
    replace(&current);
    return 1;
}
static void observe(void) {
    if (!read_log()) {
        announce(L"更新失敗  F5 で再読込");
        return;
    }
    if (!archive) {
        list();
        announce(L"最新の記録を表示");
    }
}
