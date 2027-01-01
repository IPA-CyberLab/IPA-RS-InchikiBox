// Input locale information is available before a thread creates a window.
// Do not advertise external dictionaries, prediction or reconversion.
static u32 ime_information(unsigned id, const u64 *a) {
    if (id == ApiImmIsIME)
        return a[0] == JapaneseHkl;
    if (a[0] != JapaneseHkl)
        return error(InvalidHandle);
    if (id == ApiImmGetProperty) {
        switch ((u32)a[1]) {
        case 4:
            return 0x80000; // IME_PROP_UNICODE
        case 8:
            return ModeHiragana | ModeKatakana;
        case 12: // sentence modes
        case 16: // rotated text
        case 24: // inheritance from another IME
            return 0;
        case 20:
            return 1; // SCS_CAP_COMPSTR
        default:
            return error(50);
        }
    }
    static const char name[] = "InchikiBox IME";
    unsigned width = id == ApiImmGetDescriptionW ? 2 : 1, capacity = a[2], n = sizeof name - 1;
    if (!capacity)
        return n;
    if (!a[1])
        return error(87);
    if (capacity <= n)
        n = capacity - 1;
    u8 *out = access_at(a[1], width * (n + 1), W);
    for (unsigned i = 0; i <= n; i++)
        encode(out + i * width, width, i == n ? 0 : name[i]);
    return n;
}

enum { ImeRect = 1, ImePoint = 2, ImeForce = 32, ImeChoicePoint = 64, ImeExclude = 128 };
static int ime_coordinate(int v) {
    return v >= -32768 && v <= 32767;
}
static int ime_valid_form(const ImeForm *f, int candidate) {
    if (candidate ? f->style != ImeChoicePoint && f->style != ImeExclude
                  : f->style && f->style != ImePoint && f->style != ImeRect && f->style != ImeForce)
        return error(50);
    if (f->style && f->style != ImeRect && (!ime_coordinate(f->x) || !ime_coordinate(f->y)))
        return error(87);
    if (f->style == ImeRect || f->style == ImeExclude) {
        if (!ime_coordinate(f->left) || !ime_coordinate(f->top) || !ime_coordinate(f->right) ||
            !ime_coordinate(f->bottom) || f->left >= f->right || f->top >= f->bottom)
            return error(87);
    }
    return 1;
}
static u32 ime_form(ImeState *ic, unsigned id, const u64 *a) {
    int candidate = id == ApiImmGetCandidateWindow || id == ApiImmSetCandidateWindow;
    int get = id == ApiImmGetCandidateWindow || id == ApiImmGetCompositionWindow;
    u64 address = a[1 + (candidate && get)];
    if (!address)
        return error(87);
    unsigned size = candidate ? 32 : 28;
    ImeForm *form = candidate ? &ic->candidate : &ic->form;
    if (candidate) {
        u32 index = get ? a[1] : load(address, 4);
        if (index)
            return error(index > 3 ? 87 : 50); // one candidate list
    }
    u8 *p = access_at(address, size, get ? W : R);
    if (get) {
        if (candidate) {
            encode(p, 4, 0);
            p += 4;
        }
        const u32 v[] = {form->style, form->x,     form->y,     form->left,
                         form->top,   form->right, form->bottom};
        for (unsigned i = 0; i < 7; i++)
            encode(p + 4 * i, 4, v[i]);
        return 1;
    }
    p += 4 * candidate;
    ImeForm next = {decode(p, 4),           (int)decode(p + 4, 4),  (int)decode(p + 8, 4),
                    (int)decode(p + 12, 4), (int)decode(p + 16, 4), (int)decode(p + 20, 4),
                    (int)decode(p + 24, 4)};
    if (!ime_valid_form(&next, candidate) || (ime_window(ic) && !ime_room(1)))
        return 0;
    *form = next;
    u64 hwnd = ime_window(ic);
    return !hwnd || post(hwnd, ImeNotify, candidate ? 9 : 11, candidate);
}
// Store a private copy in the HIMC. A composition font never consumes
// an HFONT or changes what an application's DC has selected.
static u32 ime_font(ImeState *ic, unsigned id, u64 address) {
    int wide = id == ApiImmGetCompositionFontW || id == ApiImmSetCompositionFontW;
    if (!address)
        return error(87);
    if (id == ApiImmGetCompositionFontW || id == ApiImmGetCompositionFontA) {
        if (ic->font.scale.height)
            return describe_font(&ic->font, 92, address, wide);
        // Querying a fresh context describes the default face. It must
        // not explicitly select that face or trigger a notification.
        LogicalFont initial = bitmap_stock;
        encode(initial.prefix + 4, 4, font_advance(initial.scale, 8));
        return describe_font(&initial, 92, address, wide);
    }
    if (!parse_font(&ic->font, &address, 1, wide))
        return 0;
    // A notification can query or replace this very font. Do not keep
    // a reference to either the HIMC or the target across a guest call.
    GuestWindow *target = local_window(window.focused);
    if (target && target->owner == running && ime_for_window(target) == ic)
        call_target(target, ImeNotify, ChangedFont, 0);
    return 1;
}
