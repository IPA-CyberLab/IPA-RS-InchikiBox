// This GUI queue owns at most one top-level window. Keep the logical
// position even while hidden. The broker only receives validated boxes.
typedef struct {
    u64 hwnd;
    int x, y, width, height;
    unsigned hidden, gray;
} QueueCaret;
static QueueCaret queue_caret;
static int publish_caret(QueueCaret next) {
    Message m = {.op = UpdateCaret, .value = window.hwnd};
    if (next.hwnd) {
        long right = (long)next.x + next.width, bottom = (long)next.y + next.height;
        if (right > 0x7fffffff || bottom > 0x7fffffff)
            return error(87);
        m.a = (next.hidden ? 0 : CaretShown) | (next.gray ? CaretGray : 0);
        m.n = CaretBytes;
        encode(m.data, 4, next.x);
        encode(m.data + 4, 4, next.y);
        encode(m.data + 8, 4, right);
        encode(m.data + 12, 4, bottom);
    }
    if (!rpc(&m))
        return 0;
    queue_caret = next;
    return 1;
}
static u32 caret_api(unsigned id, const u64 *a) {
    // The virtual desktop uses the non-blinking accessibility setting.
    // No timer or idle wakeup is needed to keep a steady caret visible.
    if (id == ApiGetCaretBlinkTime)
        return ~0u;
    if (id == ApiCreateCaret) {
        GuestWindow *w = local_window(a[0]);
        if (!w)
            return error(1400);
        if (running != w->owner)
            return error(5);
        if (w != &window || a[1] > 1 || (desktop && !workspace))
            return error(50);
        int width = a[2], height = a[3];
        if (width < 0 || height < 0)
            return error(87);
        if (!width)
            width = system_metric(5, 96);
        if (!height)
            height = system_metric(6, 96);
        return publish_caret((QueueCaret){w->hwnd, 0, 0, width, height, 1, !!a[1]});
    }
    QueueCaret next = queue_caret;
    if (!next.hwnd || next.hwnd != window.hwnd || window.owner != running)
        return 0;
    switch (id) {
    case ApiGetCaretPos: {
        if (!a[0])
            return error(87);
        u8 *point = access_at(a[0], 8, W);
        encode(point, 4, next.x);
        encode(point + 4, 4, next.y);
        return 1;
    }
    case ApiSetCaretPos:
        if (next.x == (int)a[0] && next.y == (int)a[1])
            return 1;
        next.x = a[0];
        next.y = a[1];
        return publish_caret(next);
    case ApiDestroyCaret:
        return publish_caret((QueueCaret){0});
    case ApiShowCaret:
    case ApiHideCaret: {
        if (a[0] && a[0] != next.hwnd)
            return 0;
        if (id == ApiHideCaret) {
            if (next.hidden == ~0u)
                return error(534);
            next.hidden++;
        } else if (next.hidden)
            next.hidden--;
        if (!next.hidden != !queue_caret.hidden)
            return publish_caret(next);
        queue_caret = next;
        return id == ApiHideCaret || !next.hidden;
    }
    default:
        fail("unsupported caret operation", id);
    }
}
