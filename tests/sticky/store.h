static void validate(const Note *note) {
    CHECK(note->format == Signature && note->marked < 2, 42);
    for (U i = 0; i < Rows; i++) {
        U n = 0;
        while (n <= Letters && note->lines[i][n]) {
            W c = note->lines[i][n++];
            CHECK(c >= 32 && (c < 0xd800 || c > 0xdfff), 43);
        }
        CHECK(n <= Letters, 44);
    }
}
static void load_note(void) {
    path[2] += index + 1;
    draft[2] += index + 1;
    H f = CreateFileW(path, 0x80000000, 1, 0, 3, 0x80, 0);
    if (f == (H) ~(Word)0) {
        CHECK(GetLastError() == 2, 45);
        status = L"新しい付箋";
        return;
    }
    Word size;
    U read;
    Note note;
    CHECK(GetFileSizeEx(f, &size) && size == sizeof note &&
              ReadFile(f, &note, sizeof note, &read, 0) && read == sizeof note && CloseHandle(f),
          46);
    validate(&note);
    marked = note.marked;
    for (U i = 0; i < Rows; i++)
        CHECK(SetWindowTextW(fields[i], note.lines[i]), 47);
    status = L"読込済み";
}
static void save_note(void) {
    Note note;
    note.format = Signature;
    note.marked = marked;
    for (U i = 0; i < Rows; i++) {
        int n = GetWindowTextW(fields[i], note.lines[i], Letters + 1);
        CHECK(n >= 0 && n <= Letters, 48);
        for (U j = n; j <= Letters; j++)
            note.lines[i][j] = 0;
    }
    validate(&note);
    H f = CreateFileW(draft, 0x40000000, 0, 0, 2, 0x80, 0);
    U wrote;
    int good = f != (H) ~(Word)0;
    if (good) {
        good = WriteFile(f, &note, sizeof note, &wrote, 0) && wrote == sizeof note &&
               FlushFileBuffers(f);
        if (!CloseHandle(f))
            good = 0;
    }
    if (good && MoveFileExW(draft, path, 1)) {
        status = L"保存済み";
    } else
        status = L"保存失敗";
    refresh();
}
