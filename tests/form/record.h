// Both the persisted file and WM_COPYDATA use the same UTF-16LE record,
// e.g. BOM followed by "配送・至急 04 日本茶", no trailing NUL.
typedef struct {
    W units[Header + Limit + 1];
} Ticket;
static int valid(const W *s, U n) {
    if (n <= Header || n > Header + Limit || s[0] != 0xfeff ||
        !((s[1] == L'店' && s[2] == L'頭') || (s[1] == L'配' && s[2] == L'送')) || s[3] != L'・' ||
        !((s[4] == L'至' && s[5] == L'急') || (s[4] == L'通' && s[5] == L'常')) || s[6] != ' ' ||
        s[9] != ' ' || s[7] < '0' || s[7] > '9' || s[8] < '0' || s[8] > '9' ||
        (s[7] == '0' && s[8] == '0'))
        return 0;
    for (U i = Header; i < n; i++) {
        if (s[i] < 32 || s[i] == 127 || (s[i] >= 0xd800 && s[i] <= 0xdfff))
            return 0;
    }
    return 1;
}
static U capture(Ticket *t) {
    W *s = t->units;
    U n = GetDlgItemTextW(window, Product, s + Header, Limit + 1);
    int parsed = 0;
    U count = GetDlgItemInt(window, Quantity, &parsed, 0);
    if (!n || !parsed || !count || count > 99)
        return 0;
    int send = IsDlgButtonChecked(window, Deliver) == 1;
    int urgent = IsDlgButtonChecked(window, Urgent) == 1;
    s[0] = 0xfeff;
    s[1] = send ? L'配' : L'店';
    s[2] = send ? L'送' : L'頭';
    s[3] = L'・';
    s[4] = urgent ? L'至' : L'通';
    s[5] = urgent ? L'急' : L'常';
    s[6] = ' ';
    s[7] = '0' + count / 10;
    s[8] = '0' + count % 10;
    s[9] = ' ';
    return valid(s, n + Header) ? (n + Header) * 2 : 0;
}
static int save(const Ticket *t, U bytes) {
    H f = CreateFileW(PATH, 0x40000000, 0, 0, 2, 0x80, 0);
    if (f == (H)-1)
        return 0;
    U written;
    int ok = WriteFile(f, t, bytes, &written, 0) && written == bytes;
    return CloseHandle(f) && ok;
}
static const W *restore(void) {
    H f = CreateFileW(PATH, 0x80000000, 1, 0, 3, 0x80, 0);
    if (f == (H)-1)
        return GetLastError() == 2 ? L"新しい注文票" : L"読み込みに失敗しました";
    Ticket record;
    W *s = record.units;
    U bytes;
    int ok = ReadFile(f, s, sizeof record, &bytes, 0);
    if (!CloseHandle(f) || !ok || (bytes & 1) || !valid(s, bytes / 2))
        return L"保存した注文票を確認してください";
    s[bytes / 2] = 0;
    CHECK(SetDlgItemTextW(window, Product, s + Header), 24);
    CHECK(SetDlgItemInt(window, Quantity, (s[7] - '0') * 10 + s[8] - '0', 0), 25);
    CHECK(CheckRadioButton(window, Collect, Deliver, s[1] == L'店' ? Collect : Deliver), 26);
    CHECK(CheckDlgButton(window, Urgent, s[4] == L'至'), 27);
    return L"保存した注文票を読み込みました";
}
static H other_branch(void) {
#ifdef FORM_DIALOG
    return FindWindowW(L"#32770", PEER);
#else
    return FindWindowW(PEER, 0);
#endif
}
static int transmit(Ticket *t, U bytes) {
    H peer = other_branch();
    if (!peer)
        return 0;
    Envelope e = {Channel, bytes, t->units};
    return SendMessageW(peer, 0x4a, (Word)window, (Word)&e) == bytes;
}
static Word receive(H sender, const Envelope *m) {
    if (!sender || sender != other_branch() || m->channel != Channel || (m->length & 1) ||
        !valid(m->text, m->length / 2))
        return 0;
    W line[Header + Limit + 1];
    for (U i = 1; i < m->length / 2; i++)
        line[i - 1] = m->text[i];
    line[m->length / 2 - 1] = 0;
    if (!SetDlgItemTextW(window, Result, line))
        return 0;
    CHECK(UpdateWindow(GetDlgItem(window, Result)), 28);
    return m->length;
}
