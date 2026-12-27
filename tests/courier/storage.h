static void read_card(void) {
    H f = CreateFileW(CARD, 0x80000000u, 1, 0, 3, 128, 0);
    if (f == BAD) {
        CHECK(GetLastError() == 2, 12);
        record.signature = Signature;
        return;
    }
    U n = 0;
    Word size = 0;
    CHECK(GetFileSizeEx(f, &size) && size == sizeof record, 13);
    CHECK(ReadFile(f, &record, sizeof record, &n, 0) && n == sizeof record, 14);
    close_handle(f);
    CHECK(record.signature == Signature && !record.spare && record.confirmed <= record.issued &&
              record.read <= record.received && valid_text(record.draft) &&
              valid_text(record.sent) && valid_text(record.item) &&
              !!record.sent[0] == !!record.issued && !!record.item[0] == !!record.received,
          15);
    restored = 1;
}
static int write_card(void) {
    W text[Units + 1];
    U n = GetDlgItemTextW(window, Body, text, Units + 1);
    CHECK(n <= Units, 16);
    text[n] = 0;
    copy_text(record.draft, text);
    if (!valid_text(record.draft))
        return 0;
    H f = CreateFileW(TEMP_CARD, 0x40000000u, 0, 0, 2, 128, 0);
    if (f == BAD)
        return 0;
    int ok =
        WriteFile(f, &record, sizeof record, &n, 0) && n == sizeof record && FlushFileBuffers(f);
    close_handle(f);
    return ok && MoveFileExW(TEMP_CARD, CARD, 1);
}
