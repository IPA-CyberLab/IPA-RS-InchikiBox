// An EDIT stores indices in UTF-16 code units. One history
// entry toggles between the contents before and after the last operation.
enum {
    EditCapacity = 32767,
    EditDefaultLimit = 30000,
    EditTabLimit = 32,
    EditLimitMax = 0x7ffffffe,
    EMulti = 4,
    EUpper = 8,
    ELower = 16,
    EPassword = 32,
    EAutoV = 64,
    EAutoH = 128,
    EKeepSelection = 256,
    EReadOnly = 0x800,
    EWantReturn = 0x1000,
    ENumber = 0x2000
};
enum { ESet, EReplace, EType, EBackspace, EDelete, EClear };
typedef struct {
    unsigned length, at, span;
    u16 value[EditCapacity + 1];
} EditVersion;
typedef struct {
    unsigned count;
    u16 stops[EditTabLimit];
} EditTabs;
typedef struct {
    unsigned first, last, anchor, caret, limit, password, current, merge;
    unsigned origin, revision, left, right;
    unsigned top, hscroll;
    unsigned rect_left, rect_right;
    unsigned margin_wrap, margin_revision, margin_client;
    int area[4], custom, multiline;
    EditTabs tabs;
    u64 word_proc;
    int modified, history, dragging;
    EditVersion versions[2];
} EditLine;
#include "listbuffer.h"
#include "combobuffer.h"
// A live child owns exactly one kind of buffer. Reuse the per-slot
// reservation for other built-in controls without increasing its size.
typedef union {
    EditLine edit;
    ListData list;
    ComboData combo;
} ControlBuffer;
_Static_assert(sizeof(ControlBuffer) == sizeof(EditLine), "control reservation");
// Offsets refer to the unchanged UTF-16 text, including any CRLFs.
// A trailing hard break has an empty final line. Even the narrowest
// wrap width advances over at least one complete cluster.
typedef struct {
    u16 first, end : 15, retained : 1;
} EditRow;
_Static_assert(EditCapacity < (1u << 15) && sizeof(EditRow) == 4, "compact row offsets");
typedef struct {
    unsigned count;
    EditRow rows[EditCapacity + 1];
} EditRows;
typedef struct {
    ControlBuffer slots[ChildLimit];
    u16 work[EditCapacity + 1];
    EditRows map;
    // A parent may synchronously start another replacement while the
    // outer one is still notifying it. Reserve slices in call order.
    unsigned held;
    u16 pending[EditCapacity];
} ControlStorage;
static ControlStorage *control_storage;
static const u16 *edit_hold(ControlStorage *store, const u16 *text, unsigned count) {
    if (count > EditCapacity - store->held)
        return 0;
    u16 *p = store->pending + store->held;
    if (count)
        memcpy(p, text, count * 2);
    store->held += count;
    return p;
}
static EditVersion *edit_version(EditLine *e) {
    return &e->versions[e->current];
}
static unsigned edit_default_margin(const EditLine *e) {
    return e->multiline ? 0 : 3;
}
static void edit_initialize(EditLine *e, unsigned style) {
    // Do not touch unused text or history pages. No earlier length is retained.
    e->first = e->last = e->anchor = e->caret = e->origin = 0;
    e->current = e->merge = e->modified = e->history = e->dragging = 0;
    e->revision = 0;
    e->top = e->hscroll = e->custom = e->tabs.count = 0;
    memset(e->area, 0, sizeof e->area);
    e->multiline = !!(style & EMulti);
    e->word_proc = 0;
    e->left = e->right = edit_default_margin(e);
    e->rect_left = e->rect_right = e->margin_wrap = 0;
    e->limit = EditDefaultLimit;
    e->password = (style & EPassword) && !(style & EMulti) ? '*' : 0;
    EditVersion *v = edit_version(e);
    v->length = v->at = v->span = v->value[0] = 0;
}
static unsigned edit_min(unsigned a, unsigned b) {
    return a < b ? a : b;
}
static void edit_selection(EditLine *e, unsigned first, unsigned last) {
    unsigned length = edit_version(e)->length;
    if (first == 0xffffffffu)
        first = last = e->last;
    first = edit_min(first, length);
    last = edit_min(last, length);
    e->first = edit_min(first, last);
    e->last = first > last ? first : last;
    e->caret = e->last;
    if (e->origin > length)
        e->origin = length;
    e->anchor = e->first;
}
static int edit_trail(u16 c) {
    return c >= 0xdc00 && c <= 0xdfff;
}
static int edit_lead(u16 c) {
    return c >= 0xd800 && c <= 0xdbff;
}
static int edit_mark(u16 c) {
    return (c >= 0x300 && c <= 0x36f) || c == 0x3099 || c == 0x309a || (c >= 0xfe00 && c <= 0xfe0f);
}
static unsigned edit_next(const EditVersion *v, unsigned i) {
    if (i >= v->length)
        return v->length;
    if ((edit_lead(v->value[i]) && edit_trail(v->value[i + 1])) ||
        (v->value[i] == 13 && v->value[i + 1] == 10))
        i++;
    do {
        i++;
    } while (i < v->length && edit_mark(v->value[i]));
    return i;
}
static unsigned edit_previous(const EditVersion *v, unsigned i) {
    if (!i)
        return 0;
    do {
        i--;
    } while (i && edit_mark(v->value[i]));
    if (i && ((edit_trail(v->value[i]) && edit_lead(v->value[i - 1])) ||
              (v->value[i] == 10 && v->value[i - 1] == 13)))
        i--;
    return i;
}
static unsigned edit_selected(EditLine *e) {
    return e->first | (e->last << 16);
}
static void edit_forget(EditLine *e) {
    e->history = 0;
    e->merge = ESet;
}
static int edit_undo(EditLine *e) {
    if (!e->history)
        return 0;
    e->revision++;
    e->current ^= 1;
    EditVersion *v = edit_version(e);
    unsigned start = (v->span || e->multiline) ? v->at : 0;
    unsigned span = v->span;
    // WM_SETTEXT can exceed the limit. Undoing a deletion reinserts only
    // what the current limit permits; never truncate the unchanged suffix.
    if (span && v->length > e->limit) {
        unsigned retained = v->length - span;
        v->span = retained < e->limit ? e->limit - retained : 0;
        memmove(v->value + start + v->span, v->value + start + span,
                2 * (v->length - start - span + 1));
        v->length = retained + v->span;
        if (!v->span && !e->versions[!e->current].span)
            e->history = 0;
    }
    edit_selection(e, start, start + span);
    e->modified = 1;
    e->merge = ESet;
    return span != v->span;
}
// Caller supplies bounded, already cased input. Coalesce adjacent typing,
// backward deletions and forward deletions. Explicit replacement starts
// a new entry. Callbacks are issued only after the buffer is consistent.
static void edit_write(EditLine *e, unsigned op, int undo, unsigned first, unsigned last,
                       const u16 *s, unsigned n) {
    EditVersion *v = edit_version(e);
    if (first > last || last > v->length || n > EditCapacity - (v->length - (last - first)))
        fail("EDIT replacement range", last);
    e->revision++;
    unsigned old = last - first;
    int combined = 0;
    if (undo && e->history && e->merge == op) {
        EditVersion *prior = &e->versions[!e->current];
        if (op == EType && first == v->at + v->span && !old) {
            v->span += n;
            combined = 1;
        } else if (op == EBackspace && v->at == last) {
            prior->at = v->at = first;
            prior->span += old;
            combined = 1;
        } else if (op == EDelete && v->at == first) {
            prior->span += old;
            combined = 1;
        }
    }
    if (!undo)
        edit_forget(e);
    else if (!combined) {
        EditVersion *t = &e->versions[!e->current];
        memcpy(t->value, v->value, 2 * (v->length + 1));
        t->length = v->length;
        t->at = first;
        t->span = old;
        v->at = first;
        v->span = n;
        e->history = 1;
        e->merge = op;
    }
    memmove(v->value + first + n, v->value + last, 2 * (v->length - last + 1));
    if (n)
        memcpy(v->value + first, s, 2 * n);
    v->length = v->length - old + n;
    e->modified = op != ESet;
    unsigned caret = op == ESet ? 0 : first + n;
    edit_selection(e, caret, caret);
}
