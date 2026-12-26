// Eager CF_UNICODETEXT for one session. A producer gives the broker a
// bounded copy, never a host or guest pointer. Opening and ownership differ.
enum { UnicodeText = 13, ClipboardNotOpen = 1418 };
static struct {
    unsigned open, window, owner, length, sequence;
    u8 data[FileBytes];
} clip = {.sequence = 1};
static void clip_release(unsigned slot) {
    if (clip.open == slot + 1)
        clip.open = clip.window = 0;
    if (clip.owner == slot + 1)
        clip.owner = 0;
}
static u32 clip_request(unsigned slot, Message *m) {
    unsigned who = slot + 1, n = m->n;
    m->n = 0;
    m->value = 0;
    if (m->op == ClipOpen) {
        if (m->a > 1)
            return 1400;
        if (clip.open)
            return 5;
        clip.open = who;
        clip.window = m->a;
    } else if (m->op == ClipSequence) {
        m->value = clip.sequence;
        return 0;
    } else if (m->op == ClipAvailable) {
        m->value = clip.length != 0;
        return 0;
    } else if (m->op == ClipWindowGone) {
        clip_release(slot);
    } else if (clip.open != who)
        return ClipboardNotOpen;
    else if (m->op == ClipClose) {
        clip.open = clip.window = 0;
    } else if (m->op == ClipEmpty) {
        clip.owner = clip.window ? who : 0;
        clip.length = 0;
        clip.sequence++;
    } else if (m->op == ClipPut) {
        if (clip.owner != who)
            return 5;
        if (n < 2 || n > FileBytes || n % 2 || m->data[n - 2] || m->data[n - 1])
            return 87;
        for (unsigned i = 0; i + 2 < n; i += 2)
            if (!m->data[i] && !m->data[i + 1])
                return 87;
        memcpy(clip.data, m->data, n);
        clip.length = n;
        clip.sequence++;
    } else if (m->op == ClipRead) {
        if (!clip.length)
            return 0;
        if (n < clip.length)
            return 122;
        m->n = clip.length;
        memcpy(m->data, clip.data, clip.length);
    } else
        return 87;
    m->value = 1;
    return 0;
}
