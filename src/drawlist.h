// Private serialization of an ordered list of immutable drawing commands.
// No handles, addresses, pointers into guest memory or per-packet owner.
enum { DrawHeader = 24, DrawCount = 96 };
_Static_assert(DrawHeader + TextUnits * 2 + ScaledTail <= FileBytes, "one string fits");
static int append_draw(Message *list, const Message *m) {
    if (list->n > FileBytes - DrawHeader || list->a >= DrawCount ||
        m->n > FileBytes - DrawHeader - list->n)
        return 0;
    u8 *p = list->data + list->n;
    encode(p, 2, m->op);
    encode(p + 2, 2, m->n);
    encode(p + 4, 4, m->a);
    encode(p + 8, 4, m->b);
    encode(p + 12, 4, m->c);
    encode(p + 16, 8, m->value);
    if (m->n)
        memcpy(p + DrawHeader, m->data, m->n);
    list->n += DrawHeader + m->n;
    list->a++;
    return 1;
}
// Debit the same number of calls and text bytes as ungrouped requests.
// The transport header is not guest data. Parse the entire boundary before
// executing any record; replay also validates every string and clip.
static unsigned draw_cost(const Message *list) {
    if (!list->a || list->a > DrawCount || list->n > FileBytes)
        return 0;
    unsigned index = 0, extra = 0;
    for (unsigned i = 0; i < list->a; i++) {
        if (list->n - index < DrawHeader)
            return 0;
        const u8 *p = list->data + index;
        unsigned op = little16(p), n = little16(p + 2);
        if (n > list->n - index - DrawHeader)
            return 0;
        if (op == Rectangle) {
            if (n || p[19])
                return 0;
        } else if (op == PaintText || op == BoundedText || op == EditText || op == ScaledText) {
            u32 mode = little32(p + 20);
            unsigned tail = op == BoundedText ? TextClipBytes : op == ScaledText ? ScaledTail : 0;
            if ((tail && n <= tail) || n > 2 * TextUnits + tail || n % 2 || p[15] || p[19] ||
                (mode != 1 && mode != 2))
                return 0;
            const u8 *clip = p + DrawHeader + n - tail;
            if (op == ScaledText) {
                if (!valid_scaled_text(clip, (n - tail) / 2))
                    return 0;
                // Charge for worst-case full-width pixels before replay.
                // The factor is bounded by 16 and total n by FileBytes.
                unsigned pixels = clip[8] * clip[9];
                extra += ((pixels - 1) / 256) * (n - tail);
            } else if (tail && !valid_text_clip(clip))
                return 0;
        } else
            return 0;
        index += DrawHeader + n;
    }
    return index == list->n ? list->a + list->n - DrawHeader * list->a + extra : 0;
}
static unsigned unpack_draw(Message *m, const u8 *p) {
    m->op = little16(p);
    m->n = little16(p + 2);
    m->a = little32(p + 4);
    m->b = little32(p + 8);
    m->c = little32(p + 12);
    m->value = decode(p + 16, 8);
    if (m->n)
        memcpy(m->data, p + DrawHeader, m->n);
    return DrawHeader + m->n;
}
