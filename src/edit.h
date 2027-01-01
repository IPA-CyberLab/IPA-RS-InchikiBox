// Standard Unicode EDIT. All callbacks stay on the UI
// thread. Never retain a guest text pointer across a parent notification.
enum {
    EmGetSel = 0xb0,
    EmSetSel,
    EmGetRect,
    EmSetRect,
    EmSetRectNP,
    EmScroll,
    EmLineScroll,
    EmScrollCaret,
    EmGetModify,
    EmSetModify,
    EmGetLineCount,
    EmLineIndex,
    EmSetHandle,
    EmGetHandle,
    EmGetThumb,
    EmLineLength = 0xc1,
    EmReplaceSel,
    EmGetLine = 0xc4,
    EmLimitText,
    EmCanUndo,
    EmUndo,
    EmFmtLines,
    EmLineFromChar,
    EmSetTabStops = 0xcb,
    EmSetPassword = 0xcc,
    EmEmptyUndo,
    EmFirstVisible,
    EmSetReadOnly,
    EmSetWord,
    EmGetWord,
    EmGetPassword,
    EmSetMargins,
    EmGetMargins,
    EmGetLimitText,
    EmPosFromChar,
    EmCharFromPos,
    EnSetFocus = 0x100,
    EnKillFocus = 0x200,
    EnChange = 0x300,
    EnUpdate = 0x400,
    EnErrSpace = 0x500,
    EnMaxText = 0x501
};
static EditLine *edit_line(GuestWindow *c) {
    return &control_storage->slots[c - children].edit;
}
#include "editmulti.h"
static void edit_changed(GuestWindow *c) {
    if (c->style & EMulti)
        edit_follow(c);
    u64 h = c->hwnd, parent = c->parent;
    u32 id = c->control;
    control_event(c, EnUpdate);
    if (c->hwnd == h)
        change_control(c);
    // A handler may have destroyed or replaced the child during EN_UPDATE.
    // The paired EN_CHANGE belongs to the original sender.
    GuestWindow *p = local_window(parent);
    if (p && !p->destroying)
        call_target(p, WmCommand, pair16(id, EnChange), h);
}
static int edit_failure(GuestWindow *c) {
    control_event(c, EnErrSpace);
    return error(8);
}
static unsigned edit_load(u64 ptr) {
    if (!ptr)
        return 0;
    for (unsigned i = 0; i <= EditCapacity; i++) {
        u16 ch = load(ptr + i * 2, 2);
        if (!ch)
            return i;
        control_storage->work[i] = ch;
    }
    return EditCapacity + 1;
}
#include "editnotify.h"
// work[] is private to the worker. The buffer has been consumed in full
// before any synchronous notification could start a nested operation.
static int edit_replace(GuestWindow *c, unsigned op, int undo, const u16 *text, unsigned count) {
    if (count > EditCapacity)
        return edit_failure(c);
    EditLine *e = edit_line(c);
    unsigned length = edit_version(e)->length;
    unsigned start = e->first, end = e->last;
    int clipped = 0;
    if (op == ESet) {
        start = 0;
        end = length;
    } else {
        unsigned remain = length - (end - start), room = remain >= e->limit ? 0 : e->limit - remain;
        if (count > room) {
            if ((c->style & EMulti) && room && text[room - 1] == 13 && text[room] == 10)
                --room;
            count = room;
            clipped = 1;
        }
        if (count > EditCapacity - remain)
            return edit_failure(c);
        if (start == end && !count) {
            if (clipped) {
                u64 h = c->hwnd;
                control_event(c, EnMaxText);
                if (op == EReplace && c->hwnd == h)
                    edit_changed(c);
            }
            return 1;
        }
    }
    if (c->style & (ELower | EUpper)) {
        for (unsigned i = 0; i < count; i++) {
            int value = nls_case(text[i], (c->style & ELower) != 0);
            if (value < 0)
                return error(50);
            control_storage->work[i] = value;
        }
        text = control_storage->work;
    }
    if (op != ESet && (c->style & EMulti))
        return edit_multiline_change(c, op, undo, start, end, text, count, clipped);
    edit_write(e, op, undo, start, end, text, count);
    if (op == ESet) {
        e->origin = e->top = e->hscroll = 0;
        if (c->style & EMulti) {
            // A multiline WM_SETTEXT bypasses EN_UPDATE and EN_CHANGE.
            change_control(c);
            return 1;
        }
    }
    u64 h = c->hwnd;
    unsigned revision = e->revision;
    if (clipped)
        control_event(c, EnMaxText);
    if (clipped && !count && undo && c->hwnd == h && revision == e->revision && edit_undo(e))
        control_event(c, EnMaxText);
    if (c->hwnd == h)
        edit_changed(c);
    return 1;
}
static int edit_from_guest(GuestWindow *c, u64 ptr, int set, int undo) {
    unsigned n = edit_load(ptr);
    if (n) {
        // Nested parent calls reload the thread's error value from the
        // guest TEB. Make this transition visible before EN_UPDATE.
        ui_thread_error(0);
    }
    return edit_replace(c, set ? ESet : EReplace, undo, control_storage->work, n);
}
static int undo_request(GuestWindow *c) {
    EditLine *e = edit_line(c);
    if (e->history) {
        u64 h = c->hwnd;
        if (e->multiline && !edit_before_undo(c))
            return 1;
        if (edit_undo(e))
            control_event(c, EnMaxText);
        if (c->hwnd == h)
            edit_changed(c);
    }
    return 1;
}
static void edit_delete(GuestWindow *c, int back, int selection_only) {
    EditLine *e = edit_line(c);
    if (c->style & EReadOnly)
        return;
    unsigned op = EClear;
    if (e->first == e->last) {
        if (selection_only)
            return;
        EditVersion *v = edit_version(e);
        op = back ? EBackspace : EDelete;
        if (back) {
            // Backspace removes a combining mark independently of its
            // base, but still keeps a UTF-16 surrogate pair intact.
            if (e->first)
                e->first--;
            if (e->first &&
                ((edit_trail(v->value[e->first]) && edit_lead(v->value[e->first - 1])) ||
                 ((c->style & EMulti) && v->value[e->first] == 10 && v->value[e->first - 1] == 13)))
                e->first--;
        } else
            e->last = edit_next(v, e->last);
    }
    edit_replace(c, op, 1, 0, 0);
}
static void edit_move(GuestWindow *c, unsigned dest, int shift) {
    EditLine *e = edit_line(c);
    unsigned anchor = shift ? e->anchor : dest;
    edit_selection(e, anchor, dest);
    e->anchor = anchor;
    e->caret = dest;
    if (c->style & EMulti)
        edit_follow(c);
    change_control(c);
}
#include "editclip.h"
#include "editword.h"
static void edit_key(GuestWindow *c, u32 key) {
    EditLine *e = edit_line(c);
    EditVersion *v = edit_version(e);
    unsigned dest = e->caret;
    int ctrl = (queues[running].keys[17] & 128) != 0;
    if (ctrl && key == 'A') {
        edit_selection(e, 0, ~0u);
        if (c->style & EMulti)
            edit_follow(c);
        change_control(c);
        return;
    }
    if ((c->style & EMulti) && ((key >= 33 && key <= 36) || key == 38 || key == 40)) {
        dest = edit_vertical(c, key, ctrl);
        edit_move(c, dest, (queues[running].keys[16] & 128) != 0);
        return;
    }
    if (ctrl && key >= 37 && key <= 40) {
        if (edit_word(c, dest, key >= 39, &dest))
            edit_move(c, dest, (queues[running].keys[16] & 128) != 0);
        return;
    }
    switch (key) {
    case 35:
        dest = v->length;
        break;
    case 36:
        dest = 0;
        break;
    case 37:
    case 38:
        dest = edit_previous(v, dest);
        break;
    case 39:
    case 40:
        dest = edit_next(v, dest);
        break;
    case 46:
        if (e->first != e->last || e->last < v->length)
            ui_thread_error(0);
        edit_delete(c, 0, 0);
        return;
    default:
        return;
    }
    if (dest != e->caret)
        ui_thread_error(0);
    edit_move(c, dest, (queues[running].keys[16] & 128) != 0);
}
static int edit_char(GuestWindow *c, u16 ch) {
    if (ch == 3 || ch == 24) {
        edit_copy(c, ch == 24);
        return 1;
    }
    if (ch == 22) {
        edit_paste(c);
        return 1;
    }
    if (c->style & EReadOnly)
        return 1;
    if (ch == 8) {
        edit_delete(c, 1, 0);
        return 1;
    }
    if (ch == 26)
        return undo_request(c);
    if ((c->style & EMulti) && (ch == 13 || ch == 10 || ch == 9)) {
        static const u16 newline[] = {13, 10};
        if (ch != 9)
            return edit_replace(c, EType, 1, newline, 2);
        return edit_replace(c, EType, 1, &ch, 1);
    }
    if (ch < 30) {
        if (ch == 9 || ch == 13 || ch == 27)
            error(50); // system beep unavailable
        return 1;
    }
    if ((c->style & ENumber) && !(ch >= '0' && ch <= '9') && !(ch >= 0xff10 && ch <= 0xff19))
        return 1;
    ui_thread_error(0);
    return edit_replace(c, EType, 1, &ch, 1);
}
static u64 edit_pointer(GuestWindow *c, u32 m, u64 w, u64 l);
// A single-line control uses the top of the formatting rectangle.
// The border is independent of EM_GETMARGINS. Explicit margins can
// cross, so preserve both edges for callers but use zero layout width.
static EditArea edit_single_area(GuestWindow *c) {
    const EditLine *e = edit_line(c);
    int inset = c->style & StyleBorder ? 2 : 0;
    int w = c->box.w, h = c->box.h;
    int x = inset + (int)e->left, right = w - inset - (int)e->right;
    int y = inset < h ? inset : h,
        bottom = edit_clamp(y + control_scale(c).height, y, h - inset > y ? h - inset : y);
    return (EditArea){x, y, right, bottom, right > x ? right - x : 0, bottom - y, 1};
}
static u64 edit_layout(GuestWindow *c, u32 m, u32 w, u32 l);
static u64 edit_proc(GuestWindow *c, u32 m, u64 w, u64 l) {
    EditLine *e = edit_line(c);
    EditVersion *v = edit_version(e);
    if (c->style & EMulti) {
        switch (m) {
        case EmGetRect:
        case EmSetRect:
        case EmSetRectNP:
        case EmCharFromPos:
        case EmPosFromChar:
        case EmGetLine:
        case EmGetLineCount:
        case EmLineIndex:
        case EmLineFromChar:
        case EmLineScroll:
        case EmScroll:
        case EmScrollCaret:
        case EmLineLength:
        case EmFirstVisible:
        case WmWheel:
            return edit_multi(c, m, w, l);
        case EmSetHandle:
        case EmGetHandle:
        case EmGetThumb:
        case EmSetPassword:
            return error(50);
        case EmFmtLines:
            if (!edit_format_lines(e, w ? edit_wrapped_rows(c, edit_area(c).width) : 0,
                                   control_storage->work))
                return edit_failure(c);
            sync_edit_caret(c, 0);
            return w;
        case EmSetTabStops:
            if (!edit_tab_stops(e, w, l))
                return 0;
            sync_edit_caret(c, 0);
            return 1;
        case WmCode:
            return 0x8d;
        }
    }
    switch (m) {
    case 0x201:
    case 0x203:
    case 0x200:
    case 0x202:
    case 0x215:
    case 0x1f:
        return edit_pointer(c, m, w, l);
    case WmNcCreate:
        return !!control_storage;
    case WmCreate:
        return edit_from_guest(c, load(l + 56, 8), 1, 0) ? 0 : ~0ul;
    case WmNcDestroy:
        edit_initialize(e, 0);
        break;
    case WmCode:
        return 0x89;
    case WmSetText:
        return edit_from_guest(c, l, 1, 0);
    case WmGetText:
        if (l && (int)w > 0)
            last_error = 0;
        return copy_label(v->value, l, w);
    case WmTextLength:
        return v->length;
    case EmGetSel:
        if (w)
            save(w, 4, e->first);
        if (l)
            save(l, 4, e->last);
        return edit_selected(e);
    case EmSetSel:
        edit_selection(e, w, l);
        change_control(c);
        if (window.focused != c->hwnd)
            last_error = AccessDenied;
        return 1;
    case EmGetRect: {
        EditArea a = edit_single_area(c);
        u8 *r = access_at(l, 16, W);
        encode(r, 4, a.x);
        encode(r + 4, 4, a.y);
        encode(r + 8, 4, a.right);
        encode(r + 12, 4, a.bottom);
        return 1;
    }
    case EmSetMargins:
    case EmGetMargins:
    case EmCharFromPos:
    case EmPosFromChar:
        return edit_layout(c, m, w, l);
    case EmGetLine: {
        unsigned count = edit_min(load(l, 2), v->length);
        if (count)
            memcpy(access_at(l, 2 * count, W), v->value, 2 * count);
        return count;
    }
    case EmGetLineCount:
        return 1;
    case EmLineIndex:
    case EmLineFromChar:
    case EmGetHandle:
    case EmSetHandle:
    case EmSetRect:
    case EmSetRectNP:
    case EmLineScroll:
    case EmGetThumb:
    case EmFmtLines:
        return 0;
    case EmScrollCaret:
        change_control(c);
        return 0;
    case EmLineLength:
        return v->length;
    case EmFirstVisible:
        return e->origin;
    case EmGetModify:
        return e->modified;
    case EmSetModify:
        e->modified = !!w;
        return 1;
    case EmGetLimitText:
        return e->limit;
    case EmLimitText:
        if (c->style & EMulti)
            e->limit = (u32)w ? (u32)w : ~0u;
        else
            e->limit = (u32)w ? edit_min(w, EditLimitMax) : EditLimitMax;
        return 1;
    case EmCanUndo:
        return e->history;
    case EmEmptyUndo:
        edit_forget(e);
        return 1;
    case EmUndo:
    case WmUndo:
        return undo_request(c);
    case EmReplaceSel:
        return edit_from_guest(c, l, 0, w != 0);
    case EmSetReadOnly:
        c->style = (c->style & ~EReadOnly) | (w ? EReadOnly : 0);
        change_control(c);
        return 1;
    case EmGetWord:
        return e->word_proc;
    case EmSetWord:
        if (l && !window_callback(l))
            return 0;
        e->word_proc = l;
        return 1;
    case EmGetPassword:
        return e->password;
    case EmSetPassword:
        e->password = (u16)w;
        c->style = (c->style & ~EPassword) | (e->password ? EPassword : 0);
        change_control(c);
        return 1;
    case WmSetFocus:
    case WmKillFocus:
        if (m == WmSetFocus)
            sync_edit_caret(c, 1);
        else if (queue_caret.control && queue_caret.hwnd == c->hwnd && window.focused != c->hwnd)
            retire_child_caret(c);
        change_control(c);
        call_target(notification_parent(c), WmCommand,
                    pair16(c->control, m == WmSetFocus ? EnSetFocus : EnKillFocus), c->hwnd);
        return 0;
    case WmKeyDown:
        edit_key(c, w);
        return 1;
    case Character:
        return edit_char(c, w);
    case WmCut:
    case WmCopy:
        return edit_copy(c, m == WmCut);
    case WmPaste:
        return edit_paste(c);
    case WmClear:
        edit_delete(c, 0, 1);
        return 0;
    case ImeComposition: {
        ImeState *ic = ime_for_window(c);
        if (ic && (l & ResultString) && ic->result_window == c->hwnd) {
            // A parent notification may start a new composition.
            u16 committed[KanaLimit];
            unsigned n = ic->result.to[ic->result.count];
            memcpy(committed, ic->result.text, n * 2);
            ic->result_window = 0;
            if (!(c->style & EReadOnly))
                edit_replace(c, EReplace, 1, committed, n);
            else
                change_control(c);
        } else
            change_control(c);
        return 0;
    }
    case ImeStart:
    case ImeEnd:
    case ImeNotify:
        change_control(c);
        return 0;
    }
    return child_default(c, (u64[]){c->hwnd, m, w, l});
}
