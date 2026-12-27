static int ends(const W *s, const W *tail) {
    U n = 0, k = 0;
    while (s[n])
        n++;
    while (tail[k])
        k++;
    if (k >= n || s[n - k - 1] != ' ')
        return 0;
    for (U i = 0; i < k; i++)
        if (s[n - k + i] != tail[i])
            return 0;
    return 1;
}
// Check the save/load path on an isolated Windows desktop. The bitmap
// is built in the same DIB and written with the interactive serializer.
static void check_stamp(int reopen, int loaded) {
    CHECK(loaded == reopen, 50);
    if (!reopen) {
        // Use a shared blank canvas so a reader of either ISA sees
        // exactly the same file for this transfer test.
        CHECK(GdiFlush(), 51);
        for (U i = 0; i < Pixels; i++)
            page.color[i] = Paper;
        remember();
        page.color[0] = palette[3];
        page.color[Columns - 1] = palette[2];
        page.color[Pixels - 1] = palette[5];
        page.color[Pixels - Columns] = palette[4];
        for (U y = 1; y < Rows - 1; y++) {
            page.color[y * Columns + y + 1] = palette[7];
            page.color[y * Columns + y + 2] = palette[1];
        }
        CHECK(store(), 52);
    }
    CHECK(GdiFlush(), 53);
    for (U i = 0; i < Pixels; i++) {
        U x = i % Columns, y = i / Columns;
        U expected = y == 0          ? (x == 0             ? 3
                                        : x == Columns - 1 ? 2
                                                           : 0)
                     : y == Rows - 1 ? (x == 0             ? 4
                                        : x == Columns - 1 ? 5
                                                           : 0)
                     : x == y + 1    ? 7
                     : x == y + 2    ? 1
                                     : 0;
        CHECK(page.color[i] == palette[expected], 54);
    }
    live = 0;
    CHECK(DestroyWindow(window), 55);
}
