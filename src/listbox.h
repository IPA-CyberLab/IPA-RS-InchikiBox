// Unicode, single-column LISTBOX messages. All mutable state belongs to
// one worker. Item data is an opaque 64-bit guest value, never a pointer
// that the interpreter dereferences.
enum {
    LbAdd = 0x180,
    LbInsert,
    LbDelete,
    LbRangeEx,
    LbReset,
    LbSetSel,
    LbSetCur,
    LbGetSel,
    LbGetCur,
    LbGetText,
    LbGetLength,
    LbCount,
    LbSelect,
    LbGetTop = 0x18e,
    LbFind,
    LbSelCount,
    LbSelItems,
    LbGetExtent = 0x193,
    LbSetExtent,
    LbSetTop = 0x197,
    LbRect,
    LbGetData,
    LbSetData,
    LbRange,
    LbSetAnchor,
    LbGetAnchor,
    LbSetCaret,
    LbGetCaret,
    LbSetHeight,
    LbGetHeight,
    LbFindExact,
    LbSetLocale = 0x1a5,
    LbGetLocale,
    LbSetCount,
    LbInitStorage,
    LbPoint
};
enum { LbnChange = 1, LbnDouble = 2, LbnCancel = 3, LbnFocus = 4, LbnBlur = 5 };
static int list_error(u32 code) {
    last_error = code;
    return -1;
}
static ComboData *combo_data(GuestWindow *c) {
    return &control_storage->slots[c - children].combo;
}
static ListData *list_data(GuestWindow *c) {
    if (c->klass->kind == ComboClass)
        return &combo_data(c)->list;
    return &control_storage->slots[c - children].list;
}
static int multi_list(GuestWindow *c) {
    return c->klass->kind == ListClass && (c->style & (LMulti | LExtended));
}
static int list_display_rows(GuestWindow *c) {
    if (c->klass->kind == ComboClass)
        return combo_rows(combo_data(c));
    return list_rows(list_data(c), c->box.h);
}
static void list_change(GuestWindow *c) {
    if (!(c->style & LNoRedraw))
        change_control(c);
}
static void list_event(GuestWindow *c, unsigned code) {
    // Focus notification is independent of LBS_NOTIFY and can arrive in
    // the middle of DestroyWindow, before the sender has been retired.
    if (c->klass->kind == ComboClass) {
        if (code == (unsigned)-2)
            control_event(c, -1);
        return;
    }
    if (code == LbnFocus || code == LbnBlur) {
        GuestWindow *parent = local_window(c->parent);
        if (parent && !parent->destroying)
            call_target(parent, WmCommand, pair16(c->control, code), c->hwnd);
    } else if (c->style & LNotify)
        control_event(c, code);
}
static int list_compare(const ListData *b, int index, const u16 *key, unsigned n, int prefix) {
    // The first actual comparison in a process clears LastError. An
    // empty search and subsequent comparisons leave it alone.
    static u8 lower[128];
    if (!lower['a']) {
        for (unsigned i = 0; i < 128; ++i)
            lower[i] = nls_case(i, 1);
        last_error = 0;
    }
    const u16 *s = list_text(b, index);
    unsigned len = b->items[index].length;
    for (unsigned i = 0; i < n && i < len; i++) {
        int a = s[i] < 128 ? lower[s[i]] : nls_case(s[i], 1);
        int z = key[i] < 128 ? lower[key[i]] : nls_case(key[i], 1);
        if (a < 0 || z < 0)
            fail("unsupported LISTBOX character comparison", a < 0 ? s[i] : key[i]);
        if (a != z)
            return a < z ? -1 : 1;
    }
    return len < n ? -1 : prefix || len == n ? 0 : 1;
}
static int list_find(ListData *b, int start, const u16 *key, unsigned n, int exact) {
    if (start < -1 || start >= b->count)
        start = -1;
    for (int i = 0; i < b->count; ++i) {
        if (++start >= b->count)
            start = 0;
        if (!list_compare(b, start, key, n, !exact))
            return start;
    }
    return -1;
}
static int list_sorted(ListData *b, const u16 *key, unsigned n) {
    int lo = 0, hi = b->count;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (list_compare(b, mid, key, n, 0) < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}
static int list_set_current(GuestWindow *c, int index) {
    ListData *b = list_data(c);
    if (multi_list(c) || (index != -1 && !list_index(b, index)))
        return -1;
    b->current = index;
    if (index == -1 && b->caret < 0)
        b->caret = 0;
    if (index >= 0) {
        b->caret = index;
        list_reveal(b, list_display_rows(c), index);
    }
    list_change(c);
    return index;
}
static u64 list_strings(GuestWindow *c, u32 m, int index, u64 ptr) {
    ListData *b = list_data(c);
    unsigned length = edit_load(ptr);
    const u16 *key = control_storage->work;
    if (m == LbAdd || m == LbInsert) {
        if (m == LbInsert && index < -1)
            return -2;
        if (length > EditCapacity) {
            list_event(c, -2);
            return -2;
        }
        if (c->klass->kind == ComboClass && (c->style & (ComboUpper | ComboLower))) {
            for (unsigned i = 0; i < length; ++i) {
                int value = nls_case(key[i], !!(c->style & ComboLower));
                if (value < 0)
                    return list_error(50);
                control_storage->work[i] = value;
            }
        }
        int sorted = c->style & (c->klass->kind == ComboClass ? ComboSort : LSort);
        if (sorted) {
            // Only the tested case-insensitive alphanumeric ordering is
            // available. Do not silently substitute code-unit order for NLS.
            for (unsigned i = 0; i < length; ++i) {
                u16 ch = key[i];
                if (!(ch >= '0' && ch <= '9') && !(ch >= 'a' && ch <= 'z') &&
                    !(ch >= 'A' && ch <= 'Z'))
                    return list_error(50);
            }
        }
        if (m == LbAdd)
            index = sorted ? list_sorted(b, key, length) : -1;
        int result = list_insert(b, index, key, length);
        if (result >= 0)
            list_change(c);
        else if (result == -2)
            list_event(c, -2);
        else
            return list_error(1413);
        return result;
    }
    if (!length || length > EditCapacity)
        return -1;
    int found = list_find(b, index, key, length, m == LbFindExact);
    if (m == LbSelect && found >= 0)
        return list_set_current(c, found);
    return found;
}
static u64 list_get_text(ListData *b, int index, u64 ptr) {
    if (!list_index(b, index))
        return list_error(1413);
    if (!ptr)
        return -1;
    unsigned n = b->items[index].length;
    u8 *dst = access_at(ptr, 2 * (n + 1), W);
    const u16 *s = list_text(b, index);
    for (unsigned i = 0; i <= n; i++)
        encode(dst + 2 * i, 2, s[i]);
    return n;
}
static u64 list_indices(ListData *b, int limit, u64 ptr) {
    if (limit < 0 || (limit && !ptr))
        return -1;
    int n = list_selected(b);
    if (n > limit)
        n = limit;
    if (!n)
        return 0;
    u8 *out = access_at(ptr, n * 4, W);
    for (int i = 0, j = 0; i < b->count && j < n; ++i)
        if (b->items[i].selected)
            encode(out + 4 * j++, 4, i);
    return n;
}
static int list_range(GuestWindow *c, u32 m, int index, u32 raw) {
    if (!multi_list(c))
        return -1;
    ListData *b = list_data(c);
    int first, last, select;
    if (m == LbSetSel) {
        first = last = (int)raw;
        select = !!index;
        if (first >= b->count)
            return list_error(87);
        if (first == -1) {
            first = 0;
            last = b->count - 1;
            if (!b->count)
                return 0;
        } else {
            if (select) {
                b->caret = b->anchor = first;
                list_reveal(b, list_rows(b, c->box.h), first);
            }
            if (first < 0)
                return 0;
        }
    } else if (m == LbRange) {
        first = (u16)raw;
        last = (u16)(raw >> 16);
        select = !!index;
    } else {
        select = (u32)index < raw;
        first = index;
        last = (int)raw;
    }
    if (first > last) {
        int tmp = first;
        first = last;
        last = tmp;
    }
    if (first < 0)
        first = 0;
    if (last >= b->count)
        last = b->count - 1;
    if (first > last)
        return 0; // A range with no items after clipping is empty.
    int result = list_choose(b, first, last, select);
    if (!result)
        list_change(c);
    return result;
}
static u32 list_point(GuestWindow *c, u64 l) {
    ListData *b = list_data(c);
    int x = (short)l, y = (short)(l >> 16);
    if (y < 0)
        return pair16(b->top, 1);
    int outside = (u32)x > c->box.w || (u32)y > c->box.h;
    if ((u32)y > c->box.h)
        y = c->box.h;
    int at = b->top + y / (int)b->height;
    if (at >= b->count)
        return pair16(b->count - 1, 1);
    return pair16(at, outside);
}
static u64 list_bounds(GuestWindow *c, int index, u64 ptr) {
    ListData *b = list_data(c);
    if (!ptr)
        return -1;
    u8 *r = access_at(ptr, 16, W);
    if (index < -1 || (index > 0 && index >= b->count)) {
        memset(r, 0, 16);
        return list_error(1413);
    }
    int top = (index - b->top) * (int)b->height, bottom = top + (int)b->height;
    encode(r, 4, 0);
    encode(r + 4, 4, top);
    encode(r + 8, 4, c->box.w);
    encode(r + 12, 4, bottom);
    return bottom > 0 && top < (int)c->box.h;
}
#include "listinput.h"
static u64 list_proc(GuestWindow *c, u32 m, u64 w, u64 l) {
    ListData *b = list_data(c);
    int at = (int)w, rows = list_display_rows(c);
    int multiple = multi_list(c);
    switch (m) {
    case LbCount:
        return b->count;
    case LbGetCur:
        return multiple ? b->caret : b->current;
    case LbSetCur:
        return list_set_current(c, at);
    case LbGetCaret:
        return b->caret;
    case LbGetAnchor:
        return b->anchor;
    case LbSetCaret:
        if (!multiple && b->current >= 0)
            return list_index(b, at) ? -1 : list_error(1413);
        b->caret = at;
        list_reveal(b, rows, at);
        list_change(c);
        return 0;
    case LbSetAnchor:
        if (at >= b->count)
            return list_error(1413);
        b->anchor = at;
        return 0;
    case LbGetSel:
        if (!list_index(b, at))
            return -1;
        return multiple ? b->items[at].selected : (unsigned)(b->current == at);
    case LbSetSel:
    case LbRange:
    case LbRangeEx:
        return list_range(c, m, at, l);
    case LbSelCount:
        return multiple ? list_selected(b) : -1;
    case LbSelItems:
        return multiple ? list_indices(b, at, l) : ~0ul;
    case LbAdd:
    case LbInsert:
    case LbFind:
    case LbFindExact:
    case LbSelect:
        return list_strings(c, m, at, l);
    case LbGetData:
        if (!list_index(b, at))
            return list_error(1413);
        return b->items[at].data;
    case LbSetData:
        if (at == -1) {
            for (int i = 0; i < b->count; i++)
                b->items[i].data = l;
        } else if (list_index(b, at))
            b->items[at].data = l;
        else
            return list_error(1413);
        return 1;
    case LbGetLength:
        return list_index(b, at) ? (int)b->items[at].length : list_error(1413);
    case LbGetText:
        return list_get_text(b, at, l);
    case LbDelete: {
        int count = list_delete(b, at);
        if (count >= 0) {
            if (c->klass->kind == ComboClass) {
                // A hidden drop list retains its origin until the top
                // item itself no longer has a valid index.
                if (b->top >= count)
                    list_scroll(b, rows, b->top);
            } else if (count < rows)
                b->top = 0;
            else if (b->top >= count)
                b->top = count - 1;
            list_change(c);
        } else
            return list_error(1413);
        return count;
    }
    case LbReset: {
        int captured = b->dragging && capture_window == c->hwnd;
        list_reset(b);
        list_change(c);
        if (captured)
            release_pointer();
        return 0;
    }
    case LbSetCount:
        return list_error(1433); // LB_SETCOUNT requires LBS_NODATA.
    case LbInitStorage:
        return list_reserve(b, w, l);
    case LbGetTop:
        return b->top;
    case LbSetTop:
        if (at && !list_index(b, at))
            return list_error(1413);
        list_scroll(b, rows, at);
        list_change(c);
        return 0;
    case LbGetHeight:
        return b->height;
    case LbSetHeight:
        if (!(u16)l || (u16)l > 255)
            return list_error(87);
        b->height = (u16)l;
        list_change(c);
        return 0;
    case LbGetExtent:
        return b->extent;
    case LbSetExtent:
        b->extent = (u32)w;
        list_change(c);
        return 0;
    case LbGetLocale:
        return b->locale ? b->locale : profile.language;
    case LbSetLocale: {
        unsigned old = b->locale ? b->locale : profile.language;
        if ((u32)w != LocaleJaJapan && (u32)w != LocaleEnUs)
            return -1;
        b->locale = (u32)w;
        return old;
    }
    case WmWheel:
    case 0x115:
        return list_scroll_message(c, m, w, l);
    case LbRect:
        return list_bounds(c, at, l);
    case LbPoint:
        return list_point(c, l);
    case WmChanging:
        if (!(c->style & LFreeHeight) && !(load(l + 32, 4) & NoSize)) {
            unsigned height = load(l + 28, 4);
            if (height >= b->height)
                save(l + 28, 4, height - height % b->height);
        }
        return 0;
    case WmSize:
        list_scroll(b, rows, b->top);
        return 0;
    case WmCode:
        return 0x81;
    case WmSetFocus:
    case WmKillFocus:
        if (m == WmKillFocus && b->dragging) {
            u64 id = c->hwnd;
            list_pointer(c, 0x202, 0, 0);
            if (c->hwnd != id)
                return 0;
        }
        list_change(c);
        list_event(c, m == WmSetFocus ? LbnFocus : LbnBlur);
        return 0;
    case WmKeyDown:
    case Character:
        list_key(c, m, w);
        return 0;
    case 0x200:
    case 0x201:
    case 0x202:
    case 0x203:
    case 0x215:
    case 0x1f:
        return list_pointer(c, m, w, l);
    case WmNcDestroy:
        list_reset(b);
        break;
    }
    return child_default(c, (u64[]){c->hwnd, m, w, l});
}
