// Headless path for independent volume checks with both CPU orders.
// All changes go through the same storage code as interactive edits.
API const W *GetCommandLineW(void);
static int argument(const W *value) {
    const W *line = GetCommandLineW();
    U n = length(line), tail = length(value);
    return n > tail && line[n - tail - 1] == ' ' && !compare(line + n - tail, value);
}
static void check_storage(int write) {
    W path[32], cold[32], other[32];
    filename(path, 0, L"予定");
    filename(cold, 1, L"予定");
    filename(other, 0, L"控え");
    enter();
    CHECK(!allowed(L"..", 1) && !allowed(L"x\\y", 1) && !allowed(L"", 0), 70);
    if (write) {
        CHECK(inventory(0) && !count, 71);
        CHECK(publish(path, L"来週の会議", 0), 72);
        CHECK(!publish(path, L"上書き禁止", 0), 73);
    }
    CHECK(inventory(0) && count == 1 && !compare(items[0].name, L"予定"), 74);
    CHECK(fetch(L"予定", &opened) && !compare(opened.text, L"来週の会議") && unchanged(), 75);
    // Replacing a file with identical content must invalidate the old
    // identity. A second writer cannot rely on a byte comparison alone.
    CHECK(publish(path, opened.text, 1) && !unchanged(), 76);
    CHECK(MoveFileExW(path, cold, 0) && !unchanged(), 77);
    CHECK(inventory(1) && count == 1 && !compare(items[0].name, L"予定"), 78);
    CHECK(inventory(0) && !count && MoveFileExW(cold, other, 0), 79);
    CHECK(MoveFileExW(other, path, 0) && fetch(L"予定", &opened) && unchanged(), 80);
    CHECK(!WaitForSingleObject(changes, 0) && FindNextChangeNotification(changes), 81);
    leave();
}
