// The document uses BMP text with single LF internally. Files use UTF-16LE
// with BOM and CRLF. CF_UNICODETEXT excludes the signature and ends in NUL.
typedef struct {
    W text[MaxChars + 1];
    U count, point, anchor;
} Document;
static Document book, undo;
static int modified, can_undo, was_modified;
static W normalized[MaxChars + 1], transfer[2 * MaxChars + 2];
static U first(void) {
    return minimum(book.point, book.anchor);
}
static U last(void) {
    return maximum(book.point, book.anchor);
}
static void remember(Document *to, const Document *from) {
    to->count = from->count;
    to->point = from->point;
    to->anchor = from->anchor;
    for (U i = 0; i < from->count; i++)
        to->text[i] = from->text[i];
}
static void edit(U a, U b, const W *input, U n) {
    if (n + book.count - (b - a) > MaxChars) {
        status = L"文字数の上限です";
        return;
    }
    remember(&undo, &book);
    was_modified = modified;
    can_undo = modified = 1;
    for (U i = 0; i < n; i++)
        book.text[a + i] = input[i];
    for (U i = b; i < undo.count; i++)
        book.text[a + n + (i - b)] = undo.text[i];
    book.count = a + n + undo.count - b;
    book.point = book.anchor = a + n;
    status = 0;
}
static U decode(const W *text, U size) {
    U n = 0;
    for (U i = 0; i < size; i++) {
        W c = text[i];
        if (c == 13 && i + 1 < size && text[i + 1] == 10)
            continue;
        if ((c < 32 && c != 10) || (c >= 0xd800 && c < 0xe000) || c >= 0xfffe || n == MaxChars)
            return ~0u;
        normalized[n++] = c;
    }
    return n;
}
static U encode(U a, U b, int file) {
    U n = 0;
    if (file)
        transfer[n++] = 0xfeff;
    for (U i = a; i < b; i++) {
        if (book.text[i] == 10)
            transfer[n++] = 13;
        transfer[n++] = book.text[i];
    }
    if (!file)
        transfer[n++] = 0;
    return n;
}
static void clipboard(int copy) {
    status = L"使用中です";
    if (!OpenClipboard(window))
        return;
    if (copy) {
        U n = first() == last() ? encode(0, book.count, 0) : encode(first(), last(), 0);
        H h = GlobalAlloc(0x42, 2 * n);
        W *target = h ? GlobalLock(h) : 0;
        if (target) {
            for (U i = 0; i < n; i++)
                target[i] = transfer[i];
            GlobalUnlock(h);
            if (EmptyClipboard() && SetClipboardData(13, h)) {
                h = 0;
                status = L"コピーしました";
#ifdef SHORTCUTS
                // Never erase the selection if ownership transfer failed.
                if (copy == 2)
                    edit(first(), last(), 0, 0);
#endif
            }
        }
        if (h)
            GlobalFree(h);
    } else {
        H h = GetClipboardData(13);
        const W *data = h ? GlobalLock(h) : 0;
        status = L"貼り付けできません";
        if (data) {
            Word size = GlobalSize(h) / 2;
            U n = 0;
            while (n < size && n < 2 * MaxChars && data[n])
                n++;
            if (n && n < size && !data[n]) {
                U used = decode(data, n);
                if (used <= MaxChars)
                    edit(first(), last(), normalized, used);
            }
            GlobalUnlock(h);
        }
    }
    CHECK(CloseClipboard(), 30);
}
