// All iteration is bounded by the number of children. A notification can
// destroy an item and replace it in the same slot: snapshot only the HWND.
enum {
    WmCode = 0x87,
    RadioCode = 64,
    WmCommand = 0x111,
    BmGetCheck = 0xf0,
    BmSetCheck,
    BmGetState,
    BmSetState,
    BmSetStyle,
    BmClick,
    BmGetImage,
    BmSetImage
};
typedef struct {
    u64 list[ChildLimit];
    unsigned count, pos;
} DialogOrder;
static DialogOrder dialog_order(u64 parent, u64 start, int group) {
    DialogOrder d = {0};
    for (unsigned i = 0; i < child_count; i++) {
        GuestWindow *c = ordered_child(i);
        if (c->unlinked || c->parent != parent)
            continue;
        d.list[d.count++] = c->hwnd;
        if (start == c->hwnd)
            d.pos = d.count;
    }
    if (!group || !d.pos)
        return d;
    // WS_GROUP marks a new group in a circular list. The first entries
    // without this flag belong to the group starting nearest the tail.
    unsigned first = d.pos - 1;
    for (unsigned i = 0; i < d.count; i++) {
        if (child_by_id(d.list[first])->style & GroupStyle)
            break;
        first = first ? first - 1 : d.count - 1;
    }
    DialogOrder g = {0};
    for (unsigned i = 0; i < d.count; i++) {
        u64 h = d.list[(first + i) % d.count];
        if (i && (child_by_id(h)->style & GroupStyle))
            break;
        g.list[g.count++] = h;
        if (h == start)
            g.pos = g.count;
    }
    return g;
}
static u64 next_dialog(GuestWindow *p, u64 start, int reverse, int group) {
    if (p->hwnd == start)
        start = 0;
    DialogOrder d = dialog_order(p->hwnd, start, group);
    if (start && !d.pos)
        return error(1400);
    if (!start && reverse)
        return 0;
    if (!d.count)
        return p->hwnd;
    unsigned j = d.pos ? d.pos - 1 : reverse ? 0 : d.count - 1;
    for (unsigned i = 0; i < d.count; i++) {
        j = reverse ? (j ? j - 1 : d.count - 1) : (j + 1) % d.count;
        GuestWindow *c = child_by_id(d.list[j]);
        if (c->shown && !c->disabled && (group || (c->style & TabStyle)))
            return c->hwnd;
    }
    return start ? start : d.list[0];
}
static u64 radio_range(GuestWindow *p, int first, int last, int selected) {
    const DialogOrder d = dialog_order(p->hwnd, 0, 0);
    u64 hwnd = p->hwnd;
    for (unsigned i = 0; i < d.count; i++) {
        GuestWindow *c = child_by_id(d.list[i]);
        if (!c || c->destroying)
            continue;
        int id = c->control;
        if (id < first || id > last)
            continue;
        call_target(c, BmSetCheck, id == selected, 0);
        if (p->hwnd != hwnd)
            return error(1400);
    }
    return p->hwnd == hwnd; // An empty range is a completed enumeration.
}
#include "dialogtext.h"
static u64 dialog_number(GuestWindow *c, const u64 *a, int set) {
    // WM_GETTEXT/WM_SETTEXT must run even for application-defined controls.
    // Reserve only guest addresses and keep the nested callback below them.
    enum { Capacity = 47 };
    u16 text[Capacity + 1] = {0};
    u64 *sp = reg + (arm ? 31 : 4), saved = *sp;
    if (saved < STACK_AT(running) + 384 || saved > STACK_AT(running) + StackSize)
        fail("dialog text stack", saved);
    u64 ptr = *sp = (saved - 2 * Capacity) & ~15ul;
    u8 *raw = access_at(ptr, Capacity * 2, W);
    memset(raw, 0, Capacity * 2);
    u64 result = 0;
    if (set) {
        unsigned n = write_control_number(text, a[2], (u32)a[3] != 0);
        for (unsigned i = 0; i < n; i++)
            encode(raw + 2 * i, 2, text[i]);
        result = call_target(c, WmSetText, 0, ptr);
    } else {
        u32 n = call_target(c, WmGetText, Capacity, ptr);
        int ok = 0;
        if (n && n < Capacity) {
            for (unsigned i = 0; i < n; i++)
                text[i] = little16(raw + 2 * i);
            result = read_control_number(text, (u32)a[3] != 0, &ok);
        }
        if (a[2])
            save(a[2], 4, ok);
    }
    *sp = saved;
    return result;
}
static u64 dialog_api(unsigned id, const u64 *a) {
    GuestWindow *p = local_window(a[0]);
    if (!p || p->owner != running)
        return error(1400);
    switch (id) {
    case ApiGetNextDlgTabItem:
    case ApiGetNextDlgGroupItem:
        return next_dialog(p, a[1], (u32)a[2] != 0, id == ApiGetNextDlgGroupItem);
    case ApiCheckRadioButton:
        return radio_range(p, a[1], a[2], a[3]);
    }
    GuestWindow *c = child_control(p->hwnd, a[1]);
    if (!c) {
        if (id == ApiGetDlgItemInt && a[2])
            save(a[2], 4, 0);
        return error(1421);
    }
    switch (id) {
    case ApiCheckDlgButton:
        call_target(c, BmSetCheck, (u32)a[2], 0);
        return 1;
    case ApiIsDlgButtonChecked:
        return (u32)call_target(c, BmGetCheck, 0, 0);
    case ApiGetDlgItemInt:
    case ApiSetDlgItemInt:
        return dialog_number(c, a, id == ApiSetDlgItemInt);
    default:
        fail("unexpected dialog request", id);
    }
}
