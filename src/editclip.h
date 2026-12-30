// Clipboard bytes belong to the broker for this session. No host clipboard
// or guest HGLOBAL is involved in internal EDIT-to-EDIT transfers.
_Static_assert(ChildLimit <= ClipChildSlots, "clipboard child range");
enum { WmCut = 0x300, WmCopy, WmPaste, WmClear, WmUndo };
static unsigned edit_copy(GuestWindow *c, int cut) {
    EditLine *e = edit_line(c);
    u64 h = c->hwnd, owner = window.hwnd;
    unsigned first = e->first, last = e->last, revision = e->revision;
    if (e->password || first == last || (cut && (c->style & EReadOnly)))
        return 0;
    unsigned bytes = (last - first) * 2;
    if (bytes + 2 > FileBytes) {
        error(122);
        return 0;
    }
    // EmptyClipboard can notify the previous owner synchronously. Snapshot
    // before doing so, and never delete a subsequent selection on return.
    Message msg = {.op = ClipPut, .b = UnicodeText, .n = bytes + 2};
    memcpy(msg.data, edit_version(e)->value + first, bytes);
    if (!clipboard_open(owner, 1 + (unsigned)(c - children)))
        return 0;
    int ok = clipboard_api(ApiEmptyClipboard, &owner, owner) && rpc(&msg);
    if (!clipboard_api(ApiCloseClipboard, &owner, owner))
        return 0;
    if (ok && cut && c->hwnd == h && e->revision == revision && e->first == first &&
        e->last == last)
        edit_delete(c, 0, 1);
    return ok && !cut ? bytes : 0;
}
static int edit_paste(GuestWindow *c) {
    if (c->style & EReadOnly)
        return 1; // Handled. A read-only EDIT does not modify the selection.
    u64 h = c->hwnd, owner = window.hwnd;
    unsigned count = 0;
    if (clipboard_open(owner, 1 + (unsigned)(c - children))) {
        Message msg = {0};
        int ok = clipboard_read(&msg, UnicodeText);
        if (!clipboard_api(ApiCloseClipboard, &owner, owner) || c->hwnd != h)
            return 0;
        if (ok) {
            if (msg.n < 2 || (msg.n & 1) || little16(msg.data + msg.n - 2))
                fail("clipboard Unicode text length", msg.n);
            while (count + 1 < msg.n / 2) {
                u16 ch = little16(msg.data + 2 * count);
                if (!ch || (ch == 13 && !(c->style & EMulti)))
                    break;
                control_storage->work[count++] = ch;
            }
        }
    }
    // On the reference desktops an absent or busy clipboard still
    // replaces a selection with empty text. The edit is undoable.
    return edit_replace(c, EReplace, 1, control_storage->work, count);
}
