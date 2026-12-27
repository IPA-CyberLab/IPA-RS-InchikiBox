static int read_card(U index, Card *card) {
    H f = CreateFileW(paths[index], 0x80000000, 1, 0, 3, 0x80, 0);
    if (f == (H) ~(Word)0) {
        CHECK(GetLastError() == 2, 41);
        return 0;
    }
    U n;
    Word size;
    CHECK(GetFileSizeEx(f, &size) && size == sizeof *card &&
              ReadFile(f, card, sizeof *card, &n, 0) && n == sizeof *card && CloseHandle(f),
          42);
    CHECK(card->magic == Signature && card->palette < 2 && card->star < 2, 43);
    for (U i = 0; i <= Letters; i++) {
        W c = card->text[i];
        if (!c)
            return 1;
        CHECK(c >= 32 && (c < 0xd800 || c > 0xdfff), 44);
    }
    ExitProcess(45);
}
static void replace_line(const W *text) {
    loading = 1;
    CHECK(SetWindowTextW(edit, text), 46);
    U n = length(text);
    SendMessageW(edit, Select, n, n);
    loading = 0;
}
static void load_card(void) {
    Card card;
    exists = read_card(self, &card);
    if (exists) {
        replace_line(card.text);
        palette = card.palette;
        star = card.star;
        status = L"読込済み";
    } else
        status = L"新しい手紙";
    refresh();
}
static int save_card(void) {
    Card card;
    card.magic = Signature;
    card.palette = palette;
    card.star = star;
    int n = GetWindowTextW(edit, card.text, Letters + 1);
    CHECK(n >= 0 && n <= Letters, 47);
    for (U i = n; i <= Letters; i++)
        card.text[i] = 0;
    H f = CreateFileW(temp[self], 0x40000000, 0, 0, 2, 0x80, 0);
    int ok = f != (H) ~(Word)0;
    if (ok) {
        U wrote;
        ok = WriteFile(f, &card, sizeof card, &wrote, 0) && wrote == sizeof card &&
             FlushFileBuffers(f);
        if (!CloseHandle(f))
            ok = 0;
    }
    if (ok && MoveFileExW(temp[self], paths[self], 1)) {
        exists = 1;
        status = L"保存済み";
        refresh();
        return 1;
    }
    status = L"保存失敗";
    refresh();
    return 0;
}
static void deliver(void) {
    if (!save_card())
        return;
    H peer = FindWindowW(class_name, names[self ^ 1]);
    status = peer && PostMessageW(peer, Received, self, 0) ? L"送信済み" : L"宛先なし";
    refresh();
}
