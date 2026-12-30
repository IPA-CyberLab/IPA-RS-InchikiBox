// In a multiline EDIT the parent sees deletion and insertion separately,
// even during Undo. A parent can replace the text or destroy this HWND in
// either notification. Resume an insertion only at the current position
// of the original control. Adjacent inserted ranges can form one step.
static int edit_same_step(GuestWindow *c, u64 h, unsigned revision) {
    return c->hwnd == h && edit_line(c)->revision == revision;
}
static int edit_multiline_change(GuestWindow *c, unsigned op, int undo, unsigned first,
                                 unsigned last, const u16 *text, unsigned count, int clipped) {
    EditLine *e = edit_line(c);
    const u64 h = c->hwnd;
    unsigned prefix = 0;
    int replacing = first < last && (count || clipped);
    if (replacing) {
        // Store the pending input outside both versions. The parent
        // can reuse work[], change this field, or edit a second one.
        const u16 *pending = edit_hold(control_storage, text, count);
        if (!pending)
            return edit_failure(c);
        edit_write(e, EReplace, 1, first, last, 0, 0);
        unsigned revision = e->revision;
        edit_changed(c);
        control_storage->held -= count;
        if (c->hwnd != h || c->destroying)
            return 1;
        // No callback before the input is consumed (or discarded).
        // Redo both size checks against the current document and limit.
        EditVersion *v = edit_version(e);
        if (e->revision != revision || e->first != first || e->last != first) {
            first = e->caret;
            replacing = 0;
            // When the parent replaced text at this position and left
            // its caret at the end, the remainder belongs to the same
            // insertion. Keep the parent's original deleted range.
            if (undo && e->revision != revision && e->history && e->merge == EReplace &&
                e->first == e->last && v->at + v->span == first)
                prefix = v->span;
        }
        last = first;
        unsigned room = v->length < e->limit ? e->limit - v->length : 0;
        if (count > room) {
            if (room && pending[room - 1] == 13 && pending[room] == 10)
                --room;
            count = room;
            clipped = 1;
        }
        if (count > EditCapacity - v->length)
            return edit_failure(c);
        text = pending;
    }
    if ((clipped && !count) ||
        (count && !(c->style & EAutoV) && !edit_fits(c, first, last, text, count))) {
        unsigned revision = e->revision;
        edit_changed(c);
        if (!edit_same_step(c, h, revision))
            return 1;
        control_event(c, EnMaxText);
        if (replacing && edit_same_step(c, h, revision) && e->history) {
            edit_undo(e);
            unsigned start = e->first, end = e->last;
            edit_selection(e, end, end);
            revision = e->revision;
            edit_changed(c);
            if (edit_same_step(c, h, revision) && e->first == end && e->last == end) {
                edit_selection(e, start, end);
                if (!undo)
                    edit_forget(e);
                change_control(c);
            }
        }
        return 1;
    }
    int original = (replacing || prefix) && undo && e->history;
    edit_write(e, op, undo && !original, first, last, text, count);
    if (original) {
        // Keep the version prior to the deletion as the single undo step.
        EditVersion *v = edit_version(e);
        v->at = first - prefix;
        v->span = prefix + count;
        e->history = 1;
        e->merge = op;
    }
    unsigned revision = e->revision;
    edit_changed(c);
    if (clipped && edit_same_step(c, h, revision))
        control_event(c, EnMaxText);
    return 1;
}
static int edit_before_undo(GuestWindow *c) {
    EditLine *e = edit_line(c);
    EditVersion *v = edit_version(e);
    unsigned at = v->at, n = v->span;
    if (!n || !e->versions[!e->current].span)
        return 1;
    // Preserve the deleted portion past the new NUL so the old version
    // can become the redo entry after the deletion notification.
    if (at > v->length || n > v->length - at)
        fail("EDIT undo range", at);
    memcpy(control_storage->work, v->value + at, 2 * n);
    edit_write(e, EClear, 0, at, at + n, 0, 0);
    memcpy(v->value + v->length + 1, control_storage->work, 2 * n);
    unsigned revision = e->revision;
    u64 h = c->hwnd;
    edit_changed(c);
    if (!edit_same_step(c, h, revision) || e->first != at || e->last != at)
        return 0;
    v = edit_version(e);
    memcpy(control_storage->work, v->value + v->length + 1, 2 * n);
    edit_write(e, EReplace, 0, at, at, control_storage->work, n);
    e->history = 1;
    return 1;
}
