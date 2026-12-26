#include "../childtree/api.h"
static U gets, sets, lens;
static Word child(H h, U m, Word w, Word l) {
    if (m == Detail)
        return (w ^ l) + GetDlgCtrlID(h);
    if (m == 12)
        sets++;
    if (m == 13)
        gets++;
    if (m == 14)
        lens++;
    return DefWindowProcW(h, m, w, l);
}
static void text(H r, H h, U cap, int dlg) {
    W s[12];
    for (U i = 0; i < COUNT(s); i++)
        s[i] = 0x5555;
    note(dlg ? GetDlgItemTextW(r, 41, s, cap) : (U)GetWindowTextW(h, s, cap));
    note(GetWindowTextLengthW(h));
    for (U i = 0; i < 10; i += 2)
        note((U)s[i] + ((U)s[i + 1] << 16));
    note(sets);
    note(gets);
    note(lens);
}
void start(void) {
    H r = start_tree(basic, child);
    H h = add(r, 41, L"日本語窓", 6, 7, 54, 26, 0, 0);
    text(r, h, 12, 0);
    text(r, h, 12, 1);
    text(r, h, 3, 1);
    text(r, h, 1, 1);
    note(!!SetDlgItemTextW(r, 41, L"切替後"));
    text(r, h, 12, 0);
    note(!!SetWindowTextW(h, L"新しい名前"));
    text(r, h, 12, 1);
    both(SendDlgItemMessageW(r, 41, Detail, 0x1111111122222222ull, 0x4444444488888888ull));
    both(SendMessageW(h, Detail, 0x1111111122222222ull, 0x4444444488888888ull));
    W s[2] = {42, 43};
    OBS(GetDlgItemTextW(r, 999, s, 2));
    note(s[0]);
    note(s[1]);
    OBS(!!SetDlgItemTextW(r, 999, L"不明"));
    OBS(SendDlgItemMessageW(r, 999, Detail, 0, 0));
    note(!!SetWindowTextW(h, 0));
    text(r, h, 12, 0);
    finish_tree(r);
}
