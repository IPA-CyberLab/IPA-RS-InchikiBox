// The six entry points use the same modal dialog, including their child
// windows, queue, focus, notifications and synchronous result. MessageBox
// does not submit input or select a button on the application's behalf.
enum { NoticeUnits = 512 };
typedef struct {
    u64 owner, instance, text, caption;
    u32 style, language, symbol, choices, cancel;
    int wide, indirect;
} Notice;
static int notice_args(unsigned id, const u64 *a, Notice *box) {
    box->wide = id == ApiMessageBoxW || id == ApiMessageBoxExW || id == ApiMessageBoxIndirectW;
    box->indirect = id == ApiMessageBoxIndirectA || id == ApiMessageBoxIndirectW;
    u64 owner;
    if (box->indirect) {
        // Windows x64 and ARM64 MSGBOXPARAMS have the same LLP64 layout.
        if (!a[0] || load(a[0], 4) != 80)
            return error(87);
        const u8 *p = access_at(a[0], 80, R);
        owner = decode(p + 8, 8);
        box->instance = decode(p + 16, 8);
        box->text = decode(p + 24, 8);
        box->caption = decode(p + 32, 8);
        box->style = decode(p + 40, 4);
        box->language = decode(p + 72, 4);
        if (decode(p + 48, 8) || decode(p + 56, 8) || decode(p + 64, 8))
            return error(50);
    } else {
        owner = a[0];
        box->text = a[1];
        box->caption = a[2];
        box->style = a[3];
        if (id == ApiMessageBoxExW || id == ApiMessageBoxExA)
            box->language = (u16)a[4];
    }
    box->owner = owner;
    if (!can_own(owner))
        return error(50);
    if (box->language && box->language != profile.language && box->language != 0x409)
        return error(NoResourceLanguage);
    if ((box->style & 15) > 6)
        return error(87);
    box->symbol = (box->style >> 4) & 15;
    if (box->symbol > 4 || (box->style & ~0x3ffu))
        return error(50);
    if (!font_data)
        return error(NoResourceData);
    return 1;
}
static int notice_text(const Notice *box, u64 value, u16 *out, unsigned capacity) {
    if (!value) {
        out[0] = 0;
        return 1;
    }
    unsigned n;
    if (value <= 65535) {
        // In MSGBOXPARAMS a WORD instead of a string pointer denotes
        // the corresponding RT_STRING in the caller's module.
        if (!box->indirect)
            return error(87);
        UiResource res;
        if (!ui_resource(box->instance, 1 + value / 16, 1, StringType, &res))
            return 0;
        const u8 *p = res.data;
        unsigned left = res.size;
        for (unsigned i = 0;; i++) {
            if (left < 2)
                return error(13);
            n = 2 * decode(p, 2);
            if (n > left - 2)
                return error(13);
            if (i == value % 16)
                break;
            p += n + 2;
            left -= n + 2;
        }
        if (n >= 2 * capacity)
            return error(206);
        memcpy(out, p + 2, n);
    } else if (!guest_text(&value, box->wide, (u8 *)out, (capacity - 1) * 2, &n))
        return 0;
    out[n / 2] = 0;
    for (unsigned i = 0; i < n / 2;) {
        unsigned used;
        if (decode_utf16((const u8 *)(out + i), n / 2 - i, &used) > 0x10ffff)
            return error(1113);
        i += used;
    }
    return 1;
}
static void notice_label(u16 *out, const u16 *text) {
    unsigned i = 0;
    do
        out[i] = text[i];
    while (text[i++]);
}
static DialogPart *notice_child(DialogTemplate *t, int kind, u32 id, int x, int y, int w, int h) {
    DialogPart *p = t->children + t->count++;
    *p = (DialogPart){.id = id,
                      .x = x,
                      .y = y,
                      .w = w,
                      .h = h,
                      .style = VisibleStyle,
                      .klass = &system_classes[kind - 1]};
    return p;
}
static int notice_body(DialogTemplate *t, const u16 *text, int symbol) {
    // Each static label has its own child coordinates in dialog units.
    // Wrap between Unicode scalars, preserving explicit CR, LF and CRLF.
    int x = symbol ? 34 : 12;
    int width = t->root.w - x - 12;
    do {
        if (t->count >= ChildLimit - 3)
            return error(206);
        DialogPart *p = notice_child(t, StaticClass, 0xffff, x, 14 + 11 * (int)t->count, width, 10);
        p->style |= StaticNoPrefix;
        unsigned n = 0, pixels = 0;
        while (*text && *text != '\r' && *text != '\n') {
            unsigned used;
            u32 cp = decode_utf16((const u8 *)text, 2, &used);
            unsigned advance = little16(glyph(cp) + 4);
            if (n + used >= 64 || pixels + advance > (unsigned)dialog_pixel(width, 0))
                break;
            pixels += advance;
            while (used--)
                p->title[n++] = *text++;
        }
        if (*text == '\r') {
            text++;
            if (*text == '\n')
                text++;
        } else if (*text == '\n')
            text++;
    } while (*text);
    t->root.h = 59 + 11 * (int)t->count;
    return 1;
}
static int notice_template(Notice *box, DialogTemplate *t) {
    static const u8 options[][3] = {{1}, {1, 2}, {3, 4, 5}, {6, 7, 2}, {6, 7}, {4, 2}, {2, 10, 11}};
    static const u16 *const japanese[] = {0,           u"OK",         u"キャンセル",
                                          u"中止(&A)", u"再試行(&R)", u"無視(&I)",
                                          u"はい(&Y)", u"いいえ(&N)", 0,
                                          0,           u"再実行(&T)", u"続行(&C)"};
    static const u16 *const english[] = {0,         u"OK",      u"Cancel",     u"&Abort",
                                         u"&Retry", u"&Ignore", u"&Yes",       u"&No",
                                         0,         0,          u"&Try Again", u"&Continue"};
    int en = box->language == 0x409;
    t->root.style = 0x80c80000u | DsCenter | DsModalFrame;
    t->root.w = 216;
    u16 body[NoticeUnits];
    if (!notice_text(box, box->text, body, NoticeUnits) ||
        !notice_text(box, box->caption, t->root.title, 64))
        return 0;
    if (!box->caption)
        notice_label(t->root.title, en ? u"Error" : u"エラー");
    if (!notice_body(t, body, box->symbol))
        return 0;
    unsigned group = box->style & 15;
    const u8 *buttons = options[group];
    unsigned count = buttons[2] ? 3 : buttons[1] ? 2 : 1, preferred = (box->style >> 8) & 3;
    if (preferred >= count)
        preferred = 0;
    // Buttons precede the text in the child order. The first static
    // starts a separate WS_GROUP and is not a keyboard destination.
    if (t->count > ChildLimit - count)
        return error(206);
    memmove(t->children + count, t->children, t->count * sizeof(t->children[0]));
    t->children[count].style |= GroupStyle;
    unsigned body_count = t->count;
    t->count = 0;
    for (unsigned i = 0; i < count; i++) {
        unsigned id = buttons[i];
        DialogPart *p = notice_child(t, ButtonClass, group ? id : 2,
                                     t->root.w - 5 - 67 * (int)(count - i), t->root.h - 23, 62, 16);
        p->style |= TabStyle | (i ? 0 : GroupStyle) | (i == preferred ? BtnDefault : BtnPush);
        notice_label(p->title, en ? english[id] : japanese[id]);
        box->choices |= 1u << id;
    }
    t->count += body_count;
    box->cancel = !group ? 1 : (box->choices & (1u << 2)) ? 2 : 0;
    return 1;
}
static u64 message_box(unsigned id, const u64 *a) {
    Notice box = {0};
    DialogTemplate t = {0};
    if (!notice_args(id, a, &box) || !notice_template(&box, &t) || !begin_owned(box.owner, 0))
        return 0;
    queues[running].active = 1;
    u64 *sp = reg + (arm ? 31 : 4), top = *sp;
    if (top < STACK_AT(running) + 1024 || top > stack_top(running))
        fail("message box stack", top);
    u64 scratch = *sp = (top - 128) & ~15ul, result = 0;
    u64 h = build_dialog(&t, exe.va, scratch);
    if (h) {
        dialog_state.modal = 1;
        dialog_state.choices = box.choices;
        dialog_state.cancel = box.cancel;
        dialog_state.symbol = box.symbol;
        GuestWindow *initial = child_control(h, dialog_state.default_id);
        // MB_OK's only control is IDCANCEL even though its default
        // command and accepted result are IDOK.
        if (box.choices == (1u << 1))
            dialog_state.default_id = 1;
        if (initial)
            focus_item(h, initial->hwnd);
        if (own_dialog(h) && request_show(ShowNormal)) {
            result = run_modal_dialog(h, scratch);
            if (result == ~0ul)
                result = 0;
        } else if (own_dialog(h)) {
            u32 cause = last_error;
            window_api(ApiDestroyWindow, (u64[]){h});
            error(cause ? cause : 50);
        }
    }
    *sp = top;
    finish_owned(box.owner);
    return result;
}
