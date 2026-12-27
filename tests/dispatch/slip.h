typedef struct {
    W text[48];
} Slip;
static void quote(void) {
    U total = 0;
    for (U i = 0; i < Fields; i++) {
        Word at = SendMessageW(boxes[i], Current, 0, 0);
        Word value = SendMessageW(boxes[i], Item, at, 0);
        CHECK((value >> 32) == Kind, 25);
        total += (U)value;
    }
    CHECK(SetDlgItemInt(window, Fee, total, 0), 26);
}
static U capture(Slip *s) {
    s->text[0] = 0xfeff;
    U n = 1;
    for (U i = 0; i < Fields; i++) {
        if (i)
            s->text[n++] = L'・';
        CHECK(n + 9 <= 48, 28);
        U size = GetDlgItemTextW(window, First + i, s->text + n, 9);
        CHECK(size && size < 9, 29);
        n += size;
    }
    return n * 2;
}
static int parse(const W *s, U bytes, U *out) {
    if (!s || bytes < 4 || bytes > sizeof(Slip) || (bytes & 1) || s[0] != 0xfeff)
        return 0;
    U n = bytes / 2, at = 1;
    for (U i = 0; i < Fields; i++) {
        if (i && (at == n || s[at++] != L'・'))
            return 0;
        U j = 0;
        for (; options[i][j].label; j++) {
            const W *v = options[i][j].label;
            U k = 0;
            while (v[k] && at + k < n && s[at + k] == v[k])
                k++;
            if (!v[k]) {
                at += k;
                break;
            }
        }
        if (!options[i][j].label)
            return 0;
        out[i] = j;
    }
    return at == n;
}
static int store(Slip *s, U bytes) {
    H f = CreateFileW(FILE_NAME, 0x40000000, 0, 0, 2, 0x80, 0);
    if (f == (H)-1)
        return 0;
    U n;
    int ok = WriteFile(f, s, bytes, &n, 0) && n == bytes;
    return CloseHandle(f) && ok;
}
static const W *restore(void) {
    H f = CreateFileW(FILE_NAME, 0x80000000, 1, 0, 3, 0x80, 0);
    if (f == (H)-1)
        return GetLastError() == 2 ? L"新しい配送票" : L"読み込みに失敗しました";
    W text[49];
    U n, at[Fields];
    int ok = ReadFile(f, text, sizeof text, &n, 0);
    if (!CloseHandle(f) || !ok || !parse(text, n, at))
        return L"保存データを確認してください";
    for (U i = 0; i < Fields; i++)
        CHECK(SendMessageW(boxes[i], Choose, at[i], 0) == at[i], 30);
    return L"配送票を読み込みました";
}
static int transmit(const Slip *s, U bytes) {
    H peer = FindWindowW(RECEIVER, 0);
    if (!peer)
        return 0;
    Envelope e = {Kind, bytes, s->text};
    return SendMessageW(peer, 0x4a, (Word)window, (Word)&e) == bytes;
}
static Word receive(H sender, const Envelope *m) {
    U at[Fields];
    if (!sender || sender != FindWindowW(RECEIVER, 0) || m->channel != Kind ||
        !parse(m->text, m->length, at))
        return 0;
    W text[48];
    U n = m->length / 2;
    for (U i = 1; i < n; i++)
        text[i - 1] = m->text[i];
    text[n - 1] = 0;
    return SetDlgItemTextW(window, Incoming, text) ? m->length : 0;
}
