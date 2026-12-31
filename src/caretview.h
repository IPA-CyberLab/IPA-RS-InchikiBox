// Broker-owned coordinates. A caret is composed after copying its owner's
// published pixels and before drawing the next window. It must never be
// captured in a worker's DC, or applied to a decoration or another plane.
typedef struct {
    int left, top, right, bottom;
    unsigned flags;
} CaretBox;
// The GUI-thread query uses child-relative logical coordinates. The
// compositor uses only the projected, ancestor-clipped rectangle.
typedef struct {
    CaretBox logical, drawn;
    u32 child;
} PublishedCaret;
static PublishedCaret published_carets[Clients];
static CaretBox unpack_caret(const u8 *data, unsigned flags) {
    return (CaretBox){(int)decode(data, 4), (int)decode(data + 4, 4), (int)decode(data + 8, 4),
                      (int)decode(data + 12, 4), flags};
}
static void overlay_caret(u8 *line, PopupBox client, int row, int left, int right,
                          const CaretBox *c) {
    int y = row - client.y;
    if (!(c->flags & CaretShown) || y < c->top || y >= c->bottom)
        return;
    // Intersect in client coordinates before adding even a small origin
    // to a guest-supplied signed LONG near either end of its range.
    int start = left - client.x, end = right - client.x;
    if (start < c->left)
        start = c->left;
    if (end > c->right)
        end = c->right;
    for (int x = start; x < end; ++x) {
        if ((c->flags & CaretGray) && ((x ^ y) & 1))
            continue;
        u8 *p = line + 3 * (x + client.x);
        p[0] ^= 255;
        p[1] ^= 255;
        p[2] ^= 255;
    }
}
static unsigned caret_rows(u8 *dirty, PopupBox client, const CaretBox *c) {
    if (!(c->flags & CaretShown) || c->left >= (int)client.w || c->right <= 0)
        return 0;
    unsigned count = 0;
    for (unsigned y = 0; y < client.h; ++y) {
        int row = client.y + (int)y;
        if ((int)y >= c->top && (int)y < c->bottom && row >= 0 && row < Height) {
            dirty[row] = 1;
            ++count;
        }
    }
    return count;
}
static void pack_caret(void *dest, const CaretBox *c) {
    u8 *p = dest;
    encode(p, 4, c->left);
    encode(p + 4, 4, c->top);
    encode(p + 8, 4, c->right);
    encode(p + 12, 4, c->bottom);
}
