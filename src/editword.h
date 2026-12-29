// CTRL+arrows use UTF-16 indices. Copy a temporary, zero-terminated
// string to the guest's own stack for a registered word-break procedure.
// Reject a stale answer if the callback invalidated the control or text.
static int edit_spacing(u16 c) {
    return c == ' ' || c == 9 || c == 10 || c == 13 || c == 0x3000;
}
static int edit_word(GuestWindow *c, unsigned at, int forward, unsigned *dest) {
    EditLine *e = edit_line(c);
    const EditVersion *v = edit_version(e);
    if (at > v->length)
        return error(87);
    if (e->word_proc) {
        u64 hwnd = c->hwnd, proc = e->word_proc;
        unsigned revision = e->revision, n = v->length, bytes = 2 * (n + 1);
        u64 *sp = &reg[arm ? 31 : 4], top = *sp, base = STACK_AT(running);
        if (top < base + bytes + 288 || top > base + stack_bytes(running))
            return error(1001);
        u64 tmp = (top - bytes) & ~15ul;
        memcpy(access_at(tmp, bytes, W), v->value, bytes);
        *sp = tmp;
        unsigned index = call_guest4(proc, tmp, at, n, forward ? 1 : 0);
        *sp = top;
        if (hwnd != c->hwnd || revision != e->revision || proc != e->word_proc)
            return 0;
        if (index > n)
            return error(87);
        at = index;
    } else if (forward) {
        while (at < v->length && !edit_spacing(v->value[at]))
            at = edit_next(v, at);
        while (at < v->length && edit_spacing(v->value[at]))
            at = edit_next(v, at);
    } else {
        while (at && edit_spacing(v->value[at - 1]))
            at = edit_previous(v, at);
        while (at && !edit_spacing(v->value[at - 1]))
            at = edit_previous(v, at);
    }
    *dest = at;
    return 1;
}
