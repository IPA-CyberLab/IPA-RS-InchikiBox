// Session clipboard. The broker stores only bounded, eager copies. Handles
// returned by GetClipboardData have meaning in a single worker.
enum {
    ClipAnsi = 1,
    ClipOem = 7,
    UnicodeText = 13,
    ClipLocale = 16,
    ClipboardNotOpen = 1418,
    ClipSlots = 8,
    ClipChildSlots = 32, // one slot for each bit of the worker child view mask
    ClipFormatLimit = ClipSlots + 4
};
typedef struct {
    u32 format, length;
    u8 data[FileBytes];
} ClipEntry;
static AtomRecord clip_names[AtomSlots];
static ClipEntry clip_data[ClipSlots];
static struct {
    unsigned open, thread, window, child, owner, owner_window, sequence, count, stored, changed;
    u32 formats[ClipFormatLimit];
} clip = {.sequence = 1};
static int clip_text(u32 format) {
    return format == UnicodeText || format == ClipAnsi || format == ClipOem;
}
static ClipEntry *clip_stored(u32 format) {
    for (unsigned i = 0; i < clip.stored; i++)
        if (clip_data[i].format == format)
            return &clip_data[i];
    return 0;
}
static unsigned clip_index(u32 format) {
    for (unsigned i = 0; i < clip.count; i++)
        if (clip.formats[i] == format)
            return i;
    return clip.count;
}
// At most ClipSlots explicit and four automatically generated entries.
static unsigned clip_add(u32 format) {
    if (clip_index(format) != clip.count)
        return 0;
    clip.formats[clip.count++] = format;
    return 1;
}
static void clip_close(void) {
    if (clip_stored(UnicodeText) || clip_stored(ClipAnsi) || clip_stored(ClipOem)) {
        clip.sequence += clip_add(ClipLocale);
        clip.sequence += clip_add(ClipAnsi);
        clip.sequence += clip_add(ClipOem);
        clip.sequence += clip_add(UnicodeText);
    }
    clip.open = clip.thread = clip.window = clip.child = 0;
}
static void clip_release(unsigned slot) {
    if (clip.open == slot + 1)
        clip_close();
    if (clip.owner == slot + 1)
        clip.owner = clip.owner_window = 0;
}
static u32 clip_put(u32 format, const u8 *data, unsigned n) {
    if (!n || n > FileBytes)
        return 87;
    if (clip_text(format)) {
        unsigned step = format == UnicodeText ? 2 : 1;
        if (n % step || decode(data + n - step, step))
            return 87;
        for (unsigned i = 0; i + step < n; i += step)
            if (!decode(data + i, step))
                return 87;
    } else if (format == ClipLocale) {
        if (n != 4)
            return 87;
        if (decode(data, 4) != 0x411)
            return 50;
    } else if (format - AtomFirst >= AtomSlots || !clip_names[format - AtomFirst].references)
        return 50;
    ClipEntry *item = clip_stored(format);
    if (!item) {
        if (clip.stored == ClipSlots)
            return 8;
        item = clip_data + clip.stored++;
        item->format = format;
        clip_add(format);
    }
    memcpy(item->data, data, n);
    item->length = n;
    clip.changed = 1;
    clip.sequence++;
    return 0;
}
static u32 clip_read(Message *m, u32 format, unsigned capacity) {
    m->a = 0;
    if (clip_index(format) == clip.count)
        return 0;
    ClipEntry *item = clip_stored(format);
    if (!item && format == ClipLocale) {
        if (capacity < 4)
            return 122;
        encode(m->data, 4, 0x411);
        m->n = 4;
        m->a = format;
    } else {
        // Conversion is done by the worker's NLS implementation. Never
        // synthesize arbitrary bytes for unsupported binary formats.
        if (!item && clip_text(format)) {
            item = clip_stored(UnicodeText);
            if (!item)
                item = clip_stored(ClipAnsi);
            if (!item)
                item = clip_stored(ClipOem);
        }
        if (!item)
            return 50;
        if (item->length > capacity) {
            m->a = item->length;
            return 122;
        }
        m->a = item->format;
        m->n = item->length;
        memcpy(m->data, item->data, m->n);
    }
    m->value = 1;
    return 0;
}
static u32 clip_request(unsigned slot, Message *m) {
    unsigned who = slot + 1, n = m->n;
    if (m->op == ClipFormatName)
        return named_atom(m, clip_names, 1);
    m->n = 0;
    m->value = 0;
    if (m->op == ClipOpen) {
        if (m->a > 1 || (m->a && !m->b))
            return 1400;
        if (m->c >= ThreadLimit || m->view > ClipChildSlots || (m->view && !m->a))
            return 87;
        unsigned window = m->a ? m->b : 0;
        // A repeat by the same thread and window succeeds without a
        // second acquisition. One CloseClipboard ends the open epoch.
        if (clip.open && (clip.open != who || clip.window != window || clip.child != m->view ||
                          clip.thread != m->c))
            return 5;
        clip.open = who;
        clip.thread = m->c;
        clip.window = window;
        clip.child = m->view;
    } else if (m->op == ClipSequence) {
        m->value = clip.sequence;
        return 0;
    } else if (m->op == ClipWindows) {
        m->value = m->a ? clip.owner_window : clip.window;
        return 0;
    } else if (m->op == ClipAvailable) {
        m->value = clip_index(m->b) < clip.count;
        return 0;
    } else if (m->op == ClipFormats) {
        if (n)
            return 87;
        m->n = 4 * clip.count;
        for (unsigned i = 0; i < clip.count; i++)
            encode(m->data + 4 * i, 4, clip.formats[i]);
    } else if (m->op == ClipWindowGone) {
        if (clip.open == who && clip.window == m->b)
            clip_close();
        if (clip.owner == who && clip.owner_window == m->b)
            clip.owner = clip.owner_window = 0;
    } else if (clip.open != who)
        return ClipboardNotOpen;
    else if (m->op == ClipNext) {
        unsigned next = m->b ? clip_index(m->b) + 1 : 0;
        m->error = 0;
        m->value = next < clip.count ? clip.formats[next] : 0;
        return 0;
    } else if (m->op == ClipClose)
        clip_close();
    else if (m->op == ClipEmpty) {
        clip.owner = clip.window ? who : 0;
        clip.owner_window = clip.window;
        clip.count = clip.stored = 0;
        clip.changed = 1;
        clip.sequence++;
    } else if (m->op == ClipPut) {
        if (clip.owner != who)
            return 5;
        u32 status = clip_put(m->b, m->data, n);
        if (status)
            return status;
    } else if (m->op == ClipRead)
        return clip_read(m, m->b, n);
    else
        return 87;
    m->value = 1;
    return 0;
}
