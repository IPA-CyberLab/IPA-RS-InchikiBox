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
// Test mode drives the same controls, command handler and file routines.
// A fresh process must reconstruct the selection and quote by name.
static void check_dispatch(int reopen) {
    U goal[] = {2, 1, 1, 1};
    if (!reopen) {
        for (U i = 0; i < Fields; i++) {
            SetFocus(boxes[i]);
            for (U j = 0; j < goal[i]; j++) {
                SendMessageW(boxes[i], 256, 40, 0);
                SendMessageW(boxes[i], 257, 40, 0);
            }
        }
    }
    for (U i = 0; i < Fields; i++)
        CHECK(SendMessageW(boxes[i], Current, 0, 0) == goal[i], 70 + i);
    int parsed = 0;
    U cost = GetDlgItemInt(window, Fee, &parsed, 0);
    CHECK(parsed && cost == 980, 75);
    if (!reopen)
        SendMessageW(GetDlgItem(window, Store), Click, 0, 0);
    live = 0;
    CHECK(DestroyWindow(window), 76);
    ExitProcess(0);
}
