// Predefined controls are local children. Calls between them, a subclass
// and the parent may run arbitrary guest callbacks at each transition.
enum {
    BtnPush,
    BtnDefault,
    BtnCheck,
    BtnAutoCheck,
    BtnRadio,
    BtnTri,
    BtnAutoTri,
    BtnFrame,
    BtnAutoRadio = 9,
    BtnNotify = 0x4000,
    BtnDown = 4,
    BtnFocus = 8,
    BtnMask = 3,
    BtnKeyPress = 1,
    BtnMousePress = 2,
    BtnDetachedKey = 3,
    BtnFinishing = 4
};
static unsigned button_kind(const GuestWindow *c) {
    return c->style & 15;
}
static int radio_button(unsigned type) {
    return type == BtnRadio || type == BtnAutoRadio;
}
static unsigned check_maximum(unsigned type) {
    if (type == BtnTri || type == BtnAutoTri)
        return 2;
    if (type == BtnCheck || type == BtnAutoCheck || radio_button(type))
        return 1;
    return 0;
}
static FontScale control_scale(const GuestWindow *c) {
    u64 h = control_fonts[view_index(c)];
    return h ? font_by_id(h)->scale : standard_scale;
}
static void change_control(GuestWindow *c) {
    if (owner_handoff && suspended_child(c->hwnd)) {
        // The saved backing store is read-only until the dialog closes.
        refresh_controls |= 1u << (unsigned)(c - children);
    } else if (!c->destroying) {
        if (queue_caret.control && queue_caret.hwnd == c->hwnd)
            sync_edit_caret(c, 0);
        expose_window(c);
    }
}
static void control_event(GuestWindow *c, unsigned event) {
    GuestWindow *p = notification_parent(c);
    if (p && !p->destroying && !c->destroying)
        call_target(p, WmCommand, pair16(c->control, event), c->hwnd);
}
static void set_button(GuestWindow *c, unsigned mask, unsigned value) {
    unsigned before = c->button_state;
    c->button_state = (before & ~mask) | value;
    if (c->button_state != before)
        change_control(c);
}
static void set_check(GuestWindow *c, unsigned value) {
    unsigned type = button_kind(c), limit = check_maximum(type);
    if (value > limit)
        value = limit;
    if (radio_button(type))
        c->style = (c->style & ~TabStyle) | (value ? TabStyle : 0);
    set_button(c, BtnMask, value);
}
static void press_change(GuestWindow *c, int pressed) {
    if (!!(c->button_state & BtnDown) != pressed)
        call_target(c, BmSetState, pressed, 0);
}
static void select_button(GuestWindow *c) {
    u64 hwnd = c->hwnd;
    unsigned type = button_kind(c);
    if (type == BtnAutoCheck || type == BtnAutoTri) {
        unsigned value = ((c->button_state & BtnMask) + 1) % (check_maximum(type) + 1);
        call_target(c, BmSetCheck, value, 0);
    } else if (type == BtnAutoRadio) {
        DialogOrder d = dialog_order(c->parent, hwnd, 1);
        u64 parent = c->parent;
        for (unsigned i = 0; i < d.count; i++) {
            // The selected button comes first. A subclass may change
            // its group or destroy a control during WM_GETDLGCODE.
            u64 target = d.list[(d.pos + d.count - 1 + i) % d.count];
            GuestWindow *b = child_by_id(target);
            if (!b || b->destroying || b->parent != parent ||
                (b != c && (!b->shown || b->disabled)))
                continue;
            u32 flags = call_target(b, WmCode, 0, 0);
            if (c->hwnd != hwnd)
                return;
            b = child_by_id(target);
            if (b && !b->destroying && b->parent == parent && (flags & RadioCode))
                call_target(b, BmSetCheck, target == hwnd, 0);
            if (c->hwnd != hwnd)
                return;
        }
    }
}
static void press_start(GuestWindow *c, int source) {
    u64 hwnd = c->hwnd;
    if (c->pressing || !input_enabled(c))
        return;
    c->pressing = source;
    if (capture_window != hwnd)
        take_pointer(c);
    if (c->hwnd != hwnd || !c->pressing)
        return;
    if (capture_window != hwnd) {
        c->pressing = 0;
        return;
    }
    c->button_state |= 0x10;
    focus_api(ApiSetFocus, hwnd);
    if (c->hwnd != hwnd)
        return;
    c->button_state &= ~0x10u;
    if (c->pressing == source)
        press_change(c, 1);
}
static void press_finish(GuestWindow *c, int commit) {
    u64 hwnd = c->hwnd;
    if (!c->pressing || c->pressing == BtnFinishing)
        return;
    int release = c->pressing != BtnDetachedKey;
    int clicked = commit && (c->button_state & BtnDown);
    int source = c->pressing;
    c->pressing = BtnFinishing;
    if (release)
        c->button_state |= source == BtnMousePress ? 0x60 : 0x20;
    press_change(c, 0);
    if (c->hwnd == hwnd && clicked)
        select_button(c);
    if (c->hwnd != hwnd)
        return;
    c->button_state &= ~0x60u;
    c->pressing = 0;
    if (release && capture_window == hwnd)
        release_pointer();
    if (c->hwnd == hwnd && clicked)
        control_event(c, 0);
}
static int control_hit(const GuestWindow *c, u64 point) {
    return (u32)(short)point < c->box.w && (u32)(short)(point >> 16) < c->box.h;
}
static u64 button_proc(GuestWindow *c, u32 m, u64 w, u64 l) {
    u64 h = c->hwnd;
    unsigned type = button_kind(c);
    switch (m) {
    case WmNcHitTest:
        if (type == BtnFrame)
            return ~0ul;
        break;
    case WmCode:
        if (type == BtnFrame)
            return 0x100;
        return 0x2000 | (type == BtnPush      ? 0x20
                         : type == BtnDefault ? 0x10
                         : radio_button(type) ? RadioCode
                                              : 0);
    case BmGetCheck:
        return c->button_state & BtnMask;
    case BmGetState: {
        unsigned active =
            capture_window == h && (c->pressing == BtnMousePress || c->pressing == BtnKeyPress)
                ? 0x20
                : 0;
        if (active && c->pressing == BtnMousePress)
            active |= 0x40;
        return c->button_state | active | (c->clicking ? 0x100 : 0);
    }
    case BmSetCheck:
        set_check(c, w);
        return 0;
    case BmSetState:
        set_button(c, BtnDown, w ? BtnDown : 0);
        return 0;
    case BmSetStyle:
        if ((w & 15) == 8 || (w & 15) > 9)
            return error(50);
        c->style = (c->style & ~15u) | (w & 15);
        if ((u16)l)
            change_control(c);
        return 0;
    case BmGetImage:
        return 0; // No image is associated with a text button.
    case BmClick:
        if (c->clicking)
            return 0;
        c->clicking = 1;
        call_target(c, 0x201, 0, 0);
        if (c->hwnd == h)
            call_target(c, 0x202, 0, 0);
        if (c->hwnd == h)
            c->clicking = 0;
        return 0;
    case WmSetFocus:
        set_button(c, BtnFocus, BtnFocus);
        if (radio_button(type) && !(c->button_state & BtnMask) && !c->pressing) {
            control_event(c, 0);
            if (c->hwnd != h)
                return 0;
        }
        if (c->style & BtnNotify)
            control_event(c, 6);
        return 0;
    case WmKillFocus:
        if (c->pressing)
            press_finish(c, c->pressing != BtnMousePress);
        else if (c->button_state & BtnDown) {
            press_change(c, 0);
            if (c->hwnd == h)
                select_button(c);
            if (c->hwnd == h)
                control_event(c, 0);
        }
        if (c->hwnd != h)
            return 0;
        set_button(c, BtnFocus, 0);
        if (c->style & BtnNotify)
            control_event(c, 7);
        return 0;
    case 0x215:
        if (c->pressing == BtnKeyPress)
            c->pressing = BtnDetachedKey;
        // Mouse presses are abandoned on capture loss. A key can still
        // complete on WM_KEYUP without releasing another window's capture.
        // Fall through.
    case 0x1f:
        if (c->pressing == BtnMousePress)
            press_finish(c, 0);
        if (c->hwnd != h)
            return 0;
        break;
    case 0x203:
        if ((c->style & BtnNotify) || type == BtnRadio) {
            control_event(c, 5);
            return 0;
        }
    // Fall through for buttons which handle double-clicks as presses.
    case 0x201:
        press_start(c, BtnMousePress);
        return 0;
    case 0x200:
        if (c->pressing == BtnMousePress)
            press_change(c, control_hit(c, l));
        return 0;
    case 0x202:
        if (c->pressing == BtnMousePress)
            press_finish(c, 1);
        return 0;
    case WmKeyDown:
        if (w == 32)
            press_start(c, BtnKeyPress);
        else if (c->pressing == BtnKeyPress || c->pressing == BtnDetachedKey)
            press_finish(c, 0);
        return 0;
    case WmKeyUp:
        if (c->pressing == BtnKeyPress || c->pressing == BtnDetachedKey)
            press_finish(c, w == 32);
        return 0;
    }
    return child_default(c, (u64[]){h, m, w, l});
}
#include "edit.h"
#include "listbox.h"
#include "combobox.h"
#include "controlpaint.h"
// Fixed-height list metrics are shared by paint, keyboard scrolling
// and mouse hit testing. Preserve the contents and selection on a resize.
static int list_font_size(GuestWindow *c, unsigned height, int redraw) {
    PopupBox box = c->box;
    int combo = c->klass->kind == ComboClass;
    if (combo)
        box.h = height + 2 + ComboBorder;
    else if (!(c->style & LFreeHeight) && box.h >= height)
        box.h -= box.h % height;
    if (!valid_box(box))
        return error(87);
    if (box.h != c->box.h && (c->dc.id || suspended_child(c->hwnd)))
        return error(170);
    ListData *b = list_data(c);
    int visible = b->current >= b->top && b->current - b->top < list_display_rows(c);
    b->height = height;
    if (combo)
        combo_data(c)->field = height + 2;
    if (box.h != c->box.h)
        relocate_child(c, box, redraw && c->shown && !c->destroying);
    int rows = list_display_rows(c);
    list_scroll(b, rows, b->top);
    if (visible)
        list_reveal(b, rows, b->current);
    return 1;
}
static u64 control_proc(GuestWindow *w, u32 m, u64 wp, u64 lp) {
    if ((m == WmKeyDown || m == WmSysKeyDown) && wp == 121 && window.control)
        return call_window(WmSystemCommand, SystemKeyMenu, 0);
    if (m == ImeSetContext)
        return 0; // The control has no separate system IME window.
    if (m == WmGetFont)
        return control_fonts[view_index(w)];
    if (m == WmSetFont) {
        const LogicalFont *font = wp ? font_by_id(wp) : &bitmap_stock;
        if (!font)
            return error(InvalidHandle);
        if (w->klass->kind == ListClass || w->klass->kind == ComboClass) {
            if (!list_font_size(w, font->scale.height, (u16)lp))
                return 0;
        } else if (wp && w->klass->kind != ButtonClass && w->klass->kind != StaticClass &&
                   w->klass->kind != EditClass)
            return error(50);
        control_fonts[view_index(w)] = wp;
        if (w->klass->kind == EditClass) {
            EditLine *e = edit_line(w);
            e->tabs.cell = wp ? font->scale.width : 0;
            e->revision++;
            e->origin = e->hscroll = e->margin_wrap = 0;
            if (font_data) {
                if (e->multiline)
                    edit_follow(w);
                else
                    edit_reveal(w);
                if (!(u16)lp)
                    sync_edit_caret(w, 0);
            }
        }
        if ((u16)lp) {
            change_control(w);
            // A subclass may replace the font or destroy the window
            // during WM_PAINT. Do not write to the slot after delivery.
            if (!w->destroying && !suspended_child(w->hwnd))
                deliver_paints(w);
        }
        return 0;
    }
    if (m == WmPaint)
        return control_paint(w);
    if (m == WmErase)
        return 0;
    if (w->klass->kind == StaticClass) {
        unsigned type = w->style & 31;
        if (m == WmSetText && type >= 4 && type <= 9)
            return 1; // Graphic static styles retain their creation caption.
        if (m == 10 && (w->style & 0x100)) {
            change_control(w);
            control_event(w, wp ? 2 : 3);
            return 0;
        }
    }
    if (w->klass->kind == EditClass && m != 10)
        return edit_proc(w, m, wp, lp);
    if (w->klass->kind == ComboClass && m != 10)
        return combo_proc(w, m, wp, lp);
    if (w->klass->kind == ListClass && m != 10 && m != WmSetText)
        return list_proc(w, m, wp, lp);
    if (m == WmSetText || m == 10) {
        u64 id = w->hwnd;
        u64 result = child_default(w, (u64[]){id, m, wp, lp});
        if (w->hwnd == id)
            change_control(w);
        return result;
    }
    if (w->klass->kind == ButtonClass)
        return button_proc(w, m, wp, lp);
    int notify = w->style & 0x100;
    switch (m) {
    case WmCode:
        return 0x100;
    case WmNcHitTest:
        return notify ? 1 : ~0ul;
    case 0x201:
    case 0x203:
        if (notify)
            control_event(w, m == 0x203);
        return 0;
    case 0x171:
    case 0x173:
        return 0; // No icon or image for the supported static styles.
    }
    return child_default(w, (u64[]){w->hwnd, m, wp, lp});
}
