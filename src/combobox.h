// CBS_DROPDOWNLIST. Translate string and data requests into the operations
// on the local list. The edit variant, owner-draw and directory enumeration
// must not fall through to the static child procedure.
enum {
    CbGetEditSel = 0x140,
    CbLimitText,
    CbSetEditSel,
    CbAdd,
    CbDelete,
    CbDir,
    CbCount,
    CbGetCur,
    CbGetText,
    CbGetLength,
    CbInsert,
    CbReset,
    CbFind,
    CbSelect,
    CbSetCur,
    CbShow,
    CbGetData,
    CbSetData,
    CbDropRect,
    CbSetHeight,
    CbGetHeight,
    CbSetExtended,
    CbGetExtended,
    CbDropped,
    CbFindExact,
    CbSetLocale,
    CbGetLocale,
    CbGetTop,
    CbSetTop,
    CbGetExtent,
    CbSetExtent,
    CbGetWidth,
    CbSetWidth,
    CbInitStorage
};
enum {
    CbnChange = 1,
    CbnFocus = 3,
    CbnBlur = 4,
    CbnDropdown = 7,
    CbnClose = 8,
    CbnAccept = 9,
    CbnCancel = 10
};
static unsigned combo_width(GuestWindow *c) {
    unsigned width = combo_data(c)->width;
    return width > c->box.w ? width : c->box.w;
}
#include "comboinput.h"
static u64 combo_proc(GuestWindow *c, u32 m, u64 w, u64 l) {
    ComboData *d = combo_data(c);
    ListData *b = &d->list;

    switch (m) {
    case CbAdd:
        return list_proc(c, LbAdd, w, l);
    case CbInsert:
        return list_proc(c, LbInsert, w, l);
    case CbDelete:
        return list_proc(c, LbDelete, w, l);
    case CbReset:
        list_proc(c, LbReset, w, l);
        return 1;
    case CbGetCur:
        return list_proc(c, LbGetCur, w, l);
    case CbSetCur:
        if (list_index(b, (int)w))
            list_scroll(b, combo_rows(d), (int)w);
        return list_proc(c, LbSetCur, w, l);
    case CbGetText:
        return list_proc(c, LbGetText, w, l);
    case CbGetLength:
        return list_proc(c, LbGetLength, w, l);
    case CbGetData:
        return list_proc(c, LbGetData, w, l);
    case CbSetData:
        return list_proc(c, LbSetData, w, l);
    case CbCount:
        return list_proc(c, LbCount, w, l);
    case CbFind:
        return list_proc(c, LbFind, w, l);
    case CbFindExact:
        return list_proc(c, LbFindExact, w, l);
    case CbSelect:
        return list_proc(c, LbSelect, w, l);
    case CbGetTop:
        return list_proc(c, LbGetTop, w, l);
    case CbSetTop:
        return list_proc(c, LbSetTop, w, l);
    case CbGetExtent:
        return list_proc(c, LbGetExtent, w, l);
    case CbSetExtent:
        return list_proc(c, LbSetExtent, w, l);
    case CbGetLocale:
        return list_proc(c, LbGetLocale, w, l);
    case CbSetLocale:
        return list_proc(c, LbSetLocale, w, l);
    case CbInitStorage:
        return list_proc(c, LbInitStorage, w, l);
    case CbGetEditSel:
    case CbSetEditSel:
    case CbLimitText:
        return list_error(1422);
    case CbGetExtended:
        return d->extended;
    case CbSetExtended:
        if ((u32)w > 1)
            return -1;
        d->extended = (u32)w;
        return 0;
    case CbGetHeight:
        // The field sentinel is a pointer-sized -1, not UINT32_MAX.
        return w == ~0ul ? d->field : b->height;
    case CbSetHeight: {
        if (w != ~0ul)
            return list_proc(c, LbSetHeight, w, l);
        PopupBox next = c->box;
        next.h = (u16)l + ComboBorder;
        if ((u16)l > 255 || !valid_box(next))
            return list_error(87);
        d->field = (u16)l;
        if (next.h != c->box.h)
            relocate_child(c, next, c->shown && !c->destroying);
        change_control(c);
        return 0;
    }
    case CbSetWidth:
        if ((u32)w > 32767)
            return -1;
        d->width = (u32)w;
        return combo_width(c);
    case CbGetWidth:
        return combo_width(c);
    case CbDropRect: {
        if (!l)
            return error(87);
        PopupBox r;
        screen_box(c, &r);
        save(l, 4, r.x);
        save(l + 4, 4, r.y);
        save(l + 8, 4, r.x + combo_width(c));
        save(l + 12, 4, r.y + r.h + d->drop_height);
        return 1;
    }
    case CbShow:
        combo_show(c, !!w, 0);
        return 1;
    case CbDropped:
        return d->open;
    case WmNcCreate:
        c->title[0] = 0;
        return 1;
    case WmGetText: {
        int found = list_index(b, b->current);
        unsigned length = found ? b->items[b->current].length : 0;
        copy_label(found ? list_text(b, b->current) : (const u16[]){0}, l, w);
        return (u32)w < length ? (u32)w : length;
    }
    case WmTextLength:
        return list_index(b, b->current) ? b->items[b->current].length : 0;
    case WmSetText:
        return 0;
    case WmCode:
        return 0x81;
    case WmSetFocus:
        change_control(c);
        control_event(c, CbnFocus);
        return 0;
    case WmKillFocus: {
        u64 id = c->hwnd;
        if (d->open)
            combo_show(c, 0, 0);
        else
            control_event(c, CbnCancel);
        if (c->hwnd == id) {
            change_control(c);
            control_event(c, CbnBlur);
        }
        return 0;
    }
    case WmKeyDown:
    case Character: {
        int closing = m == WmKeyDown && d->open && (w == 13 || w == 27);
        combo_key(c, m, w);
        return closing;
    }
    case WmWheel:
        return combo_wheel(c, w);
    case 0x200:
    case 0x201:
    case 0x202:
    case 0x203:
    case 0x215:
    case 0x1f:
        combo_pointer(c, m, l);
        return m == 0x201 || m == 0x202 || m == 0x203;
    case WmNcDestroy:
        if (combo_owner == c->hwnd)
            combo_owner = 0;
        list_reset(b);
        break;
    default:
        if (m >= CbGetEditSel && m <= 0x165)
            return list_error(50);
    }
    return child_default(c, (u64[]){c->hwnd, m, w, l});
}
